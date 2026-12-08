#include "Jobs/JobSystem.h"

#include <algorithm>
#include <chrono>
#include <cstdio>

#include "Assert.h"
#include "Logging.h"
#include "Stats.h"

#if defined(__linux__) || defined(__ANDROID__)
#include <pthread.h>
#include <sched.h>
#endif

namespace LSG::Detail {

struct FJobState {
    FJobFunction Function;
    EJobPriority Priority = EJobPriority::Normal;
    FJobSystem* System = nullptr;
    std::atomic<int32> PendingDependencies{0};
    std::atomic<bool> bComplete{false};
    std::mutex DependentsMutex;
    std::vector<TSharedPtr<FJobState>> Dependents;
};

}  // namespace LSG::Detail

namespace {

using LSG::Detail::FJobState;

DEFINE_STAT_COUNTER(GStatJobsScheduled, "Jobs.Scheduled", "Jobs");
DEFINE_STAT_COUNTER(GStatJobsCompleted, "Jobs.Completed", "Jobs");
DEFINE_STAT_COUNTER(GStatJobsPending, "Jobs.Pending", "Jobs");

thread_local const FJobSystem* GCurrentWorkerPool = nullptr;

bool ApplyThreadAffinity(const TArray<int32>& Cores) {
#if defined(__linux__) || defined(__ANDROID__)
    if (Cores.IsEmpty()) {
        return false;
    }
    cpu_set_t Set;
    CPU_ZERO(&Set);
    for (const int32 Core : Cores) {
        if (Core >= 0 && Core < CPU_SETSIZE) {
            CPU_SET(Core, &Set);
        }
    }
    return sched_setaffinity(0, sizeof(Set), &Set) == 0;
#else
    (void)Cores;
    return false;
#endif
}

void NameCurrentThread(const char* Name) {
#if defined(__linux__) || defined(__ANDROID__)
    pthread_setname_np(pthread_self(), Name);
#else
    (void)Name;
#endif
}

}  // namespace

bool FJobHandle::IsComplete() const {
    return State == nullptr || State->bComplete.load(std::memory_order_acquire);
}

void FJobHandle::Wait() const {
    if (State == nullptr) {
        return;
    }
    State->System->HelpUntil([this] { return State->bComplete.load(std::memory_order_acquire); });
}

FJobSystem::FJobSystem(const FJobSystemOptions& Options, const FCpuTopology* TopologyOverride) {
    const FCpuTopology Topology = TopologyOverride != nullptr ? *TopologyOverride : FCpuTopology::Detect();
    bApplyAffinity = Options.bApplyAffinity;

    const int32 PerformanceCores = std::max(1, Topology.NumPerformanceCores());
    const int32 EfficiencyCores = Topology.NumEfficiencyCores();

    NumPerformanceWorkers =
        Options.NumPerformanceWorkers >= 0 ? Options.NumPerformanceWorkers : std::max(1, PerformanceCores - 1);
    NumEfficiencyWorkers = Options.NumEfficiencyWorkers >= 0 ? Options.NumEfficiencyWorkers
                                                             : std::min(EfficiencyCores, 4);

    const TArray<int32> PerformanceIndices = Topology.GetCoreIndices(ECoreClass::Performance);
    const TArray<int32> EfficiencyIndices = Topology.GetCoreIndices(ECoreClass::Efficiency);

    Workers.reserve(static_cast<std::size_t>(NumPerformanceWorkers + NumEfficiencyWorkers));
    for (int32 Index = 0; Index < NumPerformanceWorkers; ++Index) {
        Workers.emplace_back([this, Index, PerformanceIndices] { WorkerMain(false, Index, PerformanceIndices); });
    }
    for (int32 Index = 0; Index < NumEfficiencyWorkers; ++Index) {
        Workers.emplace_back([this, Index, EfficiencyIndices] { WorkerMain(true, Index, EfficiencyIndices); });
    }
}

FJobSystem::~FJobSystem() {
    WaitForAll();
    {
        std::lock_guard<std::mutex> Lock(QueueMutex);
        bShuttingDown = true;
    }
    PerformanceCv.notify_all();
    EfficiencyCv.notify_all();
    for (std::thread& Worker : Workers) {
        Worker.join();
    }
}

FJobSystem& FJobSystem::Get() {
    static FJobSystem* Instance = new FJobSystem();
    return *Instance;
}

bool FJobSystem::IsWorkerThread() const {
    return GCurrentWorkerPool == this;
}

FJobHandle FJobSystem::Schedule(FJobFunction Job, EJobPriority Priority) {
    return Schedule(std::move(Job), TArray<FJobHandle>(), Priority);
}

FJobHandle FJobSystem::Schedule(FJobFunction Job, const TArray<FJobHandle>& Prerequisites, EJobPriority Priority) {
    check(Job != nullptr);
    FStatePtr State = MakeShared<FJobState>();
    State->Function = std::move(Job);
    State->Priority = Priority;
    State->System = this;
    // One extra count held by this function until every prerequisite is registered, so the job
    // cannot be queued twice or before the loop below has finished.
    State->PendingDependencies.store(Prerequisites.Num() + 1, std::memory_order_relaxed);

    Outstanding.fetch_add(1);
    GStatJobsScheduled.Increment();
    GStatJobsPending.Increment();

    for (const FJobHandle& Prerequisite : Prerequisites) {
        FJobState* Pre = Prerequisite.State.get();
        if (Pre == nullptr) {
            State->PendingDependencies.fetch_sub(1);
            continue;
        }
        std::lock_guard<std::mutex> Lock(Pre->DependentsMutex);
        if (Pre->bComplete.load(std::memory_order_acquire)) {
            State->PendingDependencies.fetch_sub(1);
        } else {
            Pre->Dependents.push_back(State);
        }
    }

    if (State->PendingDependencies.fetch_sub(1) == 1) {
        Enqueue(State);
    }
    return FJobHandle(State);
}

void FJobSystem::Enqueue(const FStatePtr& State) {
    {
        std::lock_guard<std::mutex> Lock(QueueMutex);
        Queues[static_cast<int32>(State->Priority)].push_back(State);
    }
    if (State->Priority == EJobPriority::Low && NumEfficiencyWorkers > 0) {
        EfficiencyCv.notify_one();
    } else {
        PerformanceCv.notify_one();
    }
}

FJobSystem::FStatePtr FJobSystem::PopLocked(bool bAllowHighNormal, bool bAllowLow) {
    if (bAllowHighNormal) {
        for (int32 Level = 0; Level < 2; ++Level) {
            if (!Queues[Level].empty()) {
                FStatePtr State = std::move(Queues[Level].front());
                Queues[Level].pop_front();
                return State;
            }
        }
    }
    if (bAllowLow && !Queues[2].empty()) {
        FStatePtr State = std::move(Queues[2].front());
        Queues[2].pop_front();
        return State;
    }
    return nullptr;
}

bool FJobSystem::RunOneJob() {
    FStatePtr State;
    {
        std::lock_guard<std::mutex> Lock(QueueMutex);
        State = PopLocked(true, true);
    }
    if (State == nullptr) {
        return false;
    }
    RunJob(State);
    return true;
}

void FJobSystem::RunJob(const FStatePtr& State) {
    State->Function();
    State->Function = nullptr;  // release captured resources before dependents run
    Complete(State);
}

void FJobSystem::Complete(const FStatePtr& State) {
    State->bComplete.store(true, std::memory_order_release);
    std::vector<FStatePtr> Ready;
    {
        std::lock_guard<std::mutex> Lock(State->DependentsMutex);
        Ready.swap(State->Dependents);
    }
    for (const FStatePtr& Dependent : Ready) {
        if (Dependent->PendingDependencies.fetch_sub(1) == 1) {
            Enqueue(Dependent);
        }
    }
    GStatJobsCompleted.Increment();
    GStatJobsPending.Decrement();
    Outstanding.fetch_sub(1);
    NotifyWaiters();
}

void FJobSystem::NotifyWaiters() {
    if (NumWaiters.load() > 0) {
        { std::lock_guard<std::mutex> Lock(DoneMutex); }
        DoneCv.notify_all();
    }
}

template <typename Predicate>
void FJobSystem::HelpUntil(Predicate IsDone) {
    NumWaiters.fetch_add(1);
    while (!IsDone()) {
        if (RunOneJob()) {
            continue;
        }
        std::unique_lock<std::mutex> Lock(DoneMutex);
        DoneCv.wait_for(Lock, std::chrono::milliseconds(1), IsDone);
    }
    NumWaiters.fetch_sub(1);
}

void FJobSystem::WaitForAll() {
    HelpUntil([this] { return Outstanding.load() == 0; });
}

void FJobSystem::WorkerMain(bool bEfficiency, int32 WorkerIndex, TArray<int32> AffinityCores) {
    GCurrentWorkerPool = this;
    char Name[16];
    std::snprintf(Name, sizeof(Name), bEfficiency ? "LSGJobEff%d" : "LSGJobPerf%d", WorkerIndex);
    NameCurrentThread(Name);
    if (bApplyAffinity && !ApplyThreadAffinity(AffinityCores)) {
        LOG(LogCore, Verbose, "Job worker %s: could not set CPU affinity", Name);
    }

    const bool bAllowHighNormal = !bEfficiency;
    const bool bAllowLow = bEfficiency || NumEfficiencyWorkers == 0;
    std::condition_variable& Cv = bEfficiency ? EfficiencyCv : PerformanceCv;

    for (;;) {
        FStatePtr State;
        {
            std::unique_lock<std::mutex> Lock(QueueMutex);
            for (;;) {
                State = PopLocked(bAllowHighNormal, bAllowLow);
                if (State != nullptr || bShuttingDown) {
                    break;
                }
                Cv.wait(Lock);
            }
        }
        if (State == nullptr) {
            return;  // shutting down and nothing left for this worker
        }
        RunJob(State);
    }
}

void FJobSystem::ParallelFor(int32 Count, const std::function<void(int32)>& Body, int32 MinBatchSize) {
    if (Count <= 0) {
        return;
    }
    const int32 BatchMin = std::max(1, MinBatchSize);
    const int32 MaxBatches = (Count + BatchMin - 1) / BatchMin;
    const int32 Threads = NumPerformanceWorkers + 1;
    const int32 NumBatches = std::min(MaxBatches, Threads * 4);
    if (NumBatches <= 1 || NumPerformanceWorkers == 0) {
        for (int32 Index = 0; Index < Count; ++Index) {
            Body(Index);
        }
        return;
    }
    const int32 BatchSize = (Count + NumBatches - 1) / NumBatches;
    std::atomic<int32> NextBatch{0};
    const auto Work = [&]() {
        for (;;) {
            const int32 Batch = NextBatch.fetch_add(1);
            if (Batch >= NumBatches) {
                return;
            }
            const int32 Begin = Batch * BatchSize;
            const int32 End = std::min(Count, Begin + BatchSize);
            for (int32 Index = Begin; Index < End; ++Index) {
                Body(Index);
            }
        }
    };
    const int32 Helpers = std::min(NumBatches - 1, NumPerformanceWorkers);
    TArray<FJobHandle> Handles;
    for (int32 Index = 0; Index < Helpers; ++Index) {
        Handles.Add(Schedule(Work, EJobPriority::Normal));
    }
    Work();
    for (const FJobHandle& Handle : Handles) {
        Handle.Wait();
    }
}
