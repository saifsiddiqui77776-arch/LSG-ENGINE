#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif

#include "Jobs.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <initializer_list>
#include <mutex>
#include <thread>
#include <vector>

#include "Assert.h"
#include "Logging.h"
#include "Stats.h"

#if defined(__linux__) || defined(__ANDROID__)
#include <pthread.h>
#include <sched.h>
#endif

namespace {

DEFINE_STAT_COUNTER(GStatJobsScheduled, "Jobs.Scheduled", "Jobs");
DEFINE_STAT_COUNTER(GStatJobsExecuted, "Jobs.Executed", "Jobs");
DEFINE_STAT_COUNTER(GStatJobsRunByWaiters, "Jobs.RunByWaiters", "Jobs");

thread_local FJobSystem* GCurrentOwner = nullptr;
thread_local int32 GCurrentWorkerIndex = -1;

/** Reads the first integer of a text file (sysfs). Returns 0 when missing or unreadable. */
[[maybe_unused]] int64 ReadInt64FromFile(const char* Path) {
    std::FILE* File = std::fopen(Path, "r");
    if (File == nullptr) {
        return 0;
    }
    long long Value = 0;
    const int Matched = std::fscanf(File, "%lld", &Value);
    std::fclose(File);
    return Matched == 1 ? static_cast<int64>(Value) : 0;
}

/** Best effort: failures (container limits, SELinux) are ignored on purpose. */
void PinCurrentThreadToCores(const TArray<int32>& Cores) {
#if defined(__linux__) || defined(__ANDROID__)
    if (Cores.IsEmpty()) {
        return;
    }
    cpu_set_t Set;
    CPU_ZERO(&Set);
    int32 NumAdded = 0;
    for (const int32 Core : Cores) {
        if (Core >= 0 && Core < CPU_SETSIZE) {
            CPU_SET(Core, &Set);
            ++NumAdded;
        }
    }
    if (NumAdded > 0) {
        (void)sched_setaffinity(0, sizeof(Set), &Set);
    }
#else
    (void)Cores;
#endif
}

void NameCurrentThread(const char* Name) {
#if defined(__GLIBC__) || (defined(__ANDROID__) && __ANDROID_API__ >= 26)
    (void)pthread_setname_np(pthread_self(), Name);
#else
    (void)Name;
#endif
}

/** Shared by the calling thread and the helper jobs of one ParallelForRange call. */
struct FParallelForState {
    std::atomic<int32> NextChunk{0};
    std::atomic<int32> Remaining{0};
    int32 Count = 0;
    int32 ChunkSize = 1;
    int32 NumChunks = 0;
    /** Only dereferenced after claiming a chunk, which is only possible while the caller is
     *  still inside ParallelForRange (it returns after every chunk has finished). */
    const FParallelForRangeBody* Body = nullptr;
};

void DrainChunks(FParallelForState& State) {
    for (;;) {
        const int32 Chunk = State.NextChunk.fetch_add(1, std::memory_order_relaxed);
        if (Chunk >= State.NumChunks) {
            return;
        }
        const int32 Begin = Chunk * State.ChunkSize;
        const int32 End = std::min(State.Count, Begin + State.ChunkSize);
        (*State.Body)(Begin, End);
        State.Remaining.fetch_sub(1, std::memory_order_acq_rel);
    }
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// FCpuTopology
// ---------------------------------------------------------------------------------------------

FCpuTopology FCpuTopology::MakeHomogeneous(int32 NumCores) {
    FCpuTopology Result;
    Result.NumLogicalCores = std::max(1, NumCores);
    for (int32 Core = 0; Core < Result.NumLogicalCores; ++Core) {
        Result.PerformanceCores.Add(Core);
    }
    return Result;
}

FCpuTopology FCpuTopology::FromCapacities(const TArray<int64>& Capacities) {
    if (Capacities.IsEmpty()) {
        return MakeHomogeneous(1);
    }
    int64 Highest = 0;
    for (const int64 Capacity : Capacities) {
        Highest = std::max(Highest, Capacity);
    }

    FCpuTopology Result;
    Result.NumLogicalCores = Capacities.Num();
    for (int32 Core = 0; Core < Capacities.Num(); ++Core) {
        const int64 Capacity = Capacities[Core];
        const bool bEfficiency = Capacity > 0 && Capacity * 100 <= Highest * 75;
        if (bEfficiency) {
            Result.EfficiencyCores.Add(Core);
        } else {
            Result.PerformanceCores.Add(Core);
        }
    }
    return Result;
}

FCpuTopology FCpuTopology::Detect() {
    const int32 NumCores =
        std::clamp(static_cast<int32>(std::thread::hardware_concurrency()), 1, 256);
#if defined(__linux__) || defined(__ANDROID__)
    TArray<int64> Capacities;
    TArray<int64> Frequencies;
    bool bHaveCapacity = false;
    bool bHaveFrequency = false;
    for (int32 Core = 0; Core < NumCores; ++Core) {
        char Path[160];
        std::snprintf(Path, sizeof(Path), "/sys/devices/system/cpu/cpu%d/cpu_capacity", Core);
        const int64 Capacity = ReadInt64FromFile(Path);
        std::snprintf(Path, sizeof(Path),
                      "/sys/devices/system/cpu/cpu%d/cpufreq/cpuinfo_max_freq", Core);
        const int64 Frequency = ReadInt64FromFile(Path);
        Capacities.Add(Capacity);
        Frequencies.Add(Frequency);
        bHaveCapacity = bHaveCapacity || Capacity > 0;
        bHaveFrequency = bHaveFrequency || Frequency > 0;
    }
    // Use one source for all cores: capacity values and frequencies are not comparable.
    if (bHaveCapacity) {
        return FromCapacities(Capacities);
    }
    if (bHaveFrequency) {
        return FromCapacities(Frequencies);
    }
#endif
    return MakeHomogeneous(NumCores);
}

// ---------------------------------------------------------------------------------------------
// Job state and handle
// ---------------------------------------------------------------------------------------------

namespace LSG::Detail {

/** Everything except bDone is guarded by the owning FJobSystem's mutex. */
struct FJobState {
    FJobFunction Function;
    EJobPriority Priority = EJobPriority::Normal;
    int32 UnmetDependencies = 0;
    std::vector<TSharedPtr<FJobState>> Dependents;
    /** Written while holding the system mutex, readable without it. */
    std::atomic<bool> bDone{false};
};

}  // namespace LSG::Detail

using FJobStatePtr = TSharedPtr<LSG::Detail::FJobState>;

bool FJobHandle::IsComplete() const {
    return State == nullptr || State->bDone.load(std::memory_order_acquire);
}

void FJobHandle::Wait() const {
    if (!IsComplete()) {
        Owner->Wait(*this);
    }
}

// ---------------------------------------------------------------------------------------------
// FJobSystem::FImpl
// ---------------------------------------------------------------------------------------------

struct FJobSystem::FImpl {
    enum class EWorkerKind : uint8 { Foreground, Background };

    FJobSystem* Owner = nullptr;
    FJobWorkerPlan Plan;
    FCpuTopology Topology;
    bool bPinToCores = false;

    std::mutex Mutex;
    std::condition_variable WakeUp;
    /** One FIFO per priority, indexed by EJobPriority. All guarded by Mutex. */
    std::deque<FJobStatePtr> Queues[3];
    int32 Outstanding = 0;
    int32 NumSleeping = 0;
    bool bStopping = false;
    std::vector<std::thread> Threads;

    void NotifyLocked() {
        if (NumSleeping > 0) {
            WakeUp.notify_all();
        }
    }

    void PushLocked(FJobStatePtr Job) {
        const int32 QueueIndex = static_cast<int32>(Job->Priority);
        Queues[QueueIndex].push_back(std::move(Job));
    }

    FJobStatePtr PopFromQueueLocked(EJobPriority Priority) {
        std::deque<FJobStatePtr>& Queue = Queues[static_cast<int32>(Priority)];
        if (Queue.empty()) {
            return nullptr;
        }
        FJobStatePtr Job = std::move(Queue.front());
        Queue.pop_front();
        return Job;
    }

    /** Foreground workers and waiting threads: High, Normal, Low. */
    FJobStatePtr PopForForegroundLocked() {
        for (const EJobPriority Priority :
             {EJobPriority::High, EJobPriority::Normal, EJobPriority::Low}) {
            if (FJobStatePtr Job = PopFromQueueLocked(Priority)) {
                return Job;
            }
        }
        return nullptr;
    }

    /** Background workers: Low, Normal, and High only when no foreground worker exists. */
    FJobStatePtr PopForBackgroundLocked() {
        for (const EJobPriority Priority : {EJobPriority::Low, EJobPriority::Normal}) {
            if (FJobStatePtr Job = PopFromQueueLocked(Priority)) {
                return Job;
            }
        }
        if (Plan.NumForeground == 0) {
            return PopFromQueueLocked(EJobPriority::High);
        }
        return nullptr;
    }

    /**
     * Lock must be held on entry and is held again on return. The job function runs without
     * the lock, so it may schedule and wait.
     */
    void RunAndCompleteLocked(FJobStatePtr Job, std::unique_lock<std::mutex>& Lock,
                              bool bRunByWaiter) {
        Lock.unlock();
        if (Job->Function) {
            Job->Function();
        }
        // Destroy captured objects outside the lock (their destructors may use the system).
        Job->Function = nullptr;
        GStatJobsExecuted.Increment();
        if (bRunByWaiter) {
            GStatJobsRunByWaiters.Increment();
        }
        Lock.lock();

        Job->bDone.store(true, std::memory_order_release);
        --Outstanding;
        for (FJobStatePtr& Dependent : Job->Dependents) {
            check(Dependent->UnmetDependencies > 0);
            if (--Dependent->UnmetDependencies == 0) {
                PushLocked(std::move(Dependent));
            }
        }
        Job->Dependents.clear();
        NotifyLocked();
    }

    /** Runs queued jobs on the calling thread and sleeps when there are none, until IsDone()
     *  (evaluated with the lock held) is true. */
    template <typename TPredicate>
    void WaitUntil(TPredicate IsDone) {
        std::unique_lock<std::mutex> Lock(Mutex);
        while (!IsDone()) {
            if (FJobStatePtr Job = PopForForegroundLocked()) {
                RunAndCompleteLocked(std::move(Job), Lock, true);
                continue;
            }
            ++NumSleeping;
            WakeUp.wait(Lock);
            --NumSleeping;
        }
    }

    void WorkerMain(EWorkerKind Kind, int32 Index) {
        GCurrentOwner = Owner;
        GCurrentWorkerIndex = Index;

        char Name[16];
        std::snprintf(Name, sizeof(Name), "LSGJob-%c%d",
                      Kind == EWorkerKind::Foreground ? 'F' : 'B', Index % 100);
        NameCurrentThread(Name);
        if (bPinToCores && Topology.IsHeterogeneous()) {
            PinCurrentThreadToCores(Kind == EWorkerKind::Foreground ? Topology.PerformanceCores
                                                                    : Topology.EfficiencyCores);
        }

        std::unique_lock<std::mutex> Lock(Mutex);
        for (;;) {
            FJobStatePtr Job = Kind == EWorkerKind::Foreground ? PopForForegroundLocked()
                                                               : PopForBackgroundLocked();
            if (Job) {
                RunAndCompleteLocked(std::move(Job), Lock, false);
                continue;
            }
            if (bStopping) {
                break;
            }
            ++NumSleeping;
            WakeUp.wait(Lock);
            --NumSleeping;
        }
    }

    FJobStatePtr ScheduleInternal(FJobFunction Function, EJobPriority Priority,
                                  const FJobHandle* Dependencies, int32 NumDependencies) {
        FJobStatePtr Job = MakeShared<LSG::Detail::FJobState>();
        Job->Function = std::move(Function);
        Job->Priority = Priority;
        GStatJobsScheduled.Increment();

        if (Plan.Total() == 0) {
            // Inline mode: everything scheduled earlier has already run.
            for (int32 Index = 0; Index < NumDependencies; ++Index) {
                ensure(Dependencies[Index].IsComplete());
            }
            if (Job->Function) {
                Job->Function();
            }
            Job->Function = nullptr;
            GStatJobsExecuted.Increment();
            Job->bDone.store(true, std::memory_order_release);
            return Job;
        }

        // A dependency owned by another system is guarded by that system's mutex, so wait for
        // it here instead of registering with it.
        for (int32 Index = 0; Index < NumDependencies; ++Index) {
            if (Dependencies[Index].Owner != nullptr && Dependencies[Index].Owner != Owner) {
                Dependencies[Index].Wait();
            }
        }

        std::unique_lock<std::mutex> Lock(Mutex);
        ++Outstanding;
        for (int32 Index = 0; Index < NumDependencies; ++Index) {
            const FJobHandle& Dependency = Dependencies[Index];
            if (Dependency.State != nullptr && Dependency.Owner == Owner &&
                !Dependency.State->bDone.load(std::memory_order_acquire)) {
                Dependency.State->Dependents.push_back(Job);
                ++Job->UnmetDependencies;
            }
        }
        if (Job->UnmetDependencies == 0) {
            PushLocked(Job);
            NotifyLocked();
        }
        return Job;
    }
};

// ---------------------------------------------------------------------------------------------
// FJobSystem
// ---------------------------------------------------------------------------------------------

FJobWorkerPlan FJobSystem::MakeWorkerPlan(const FCpuTopology& Topology, int32 ForegroundOverride,
                                          int32 BackgroundOverride) {
    int32 Foreground = 1;
    int32 Background = 0;
    if (Topology.IsHeterogeneous()) {
        Foreground = std::max(1, Topology.PerformanceCores.Num() - 1);
        Background = Topology.EfficiencyCores.Num();
    } else {
        Foreground = std::max(1, Topology.NumLogicalCores - 1);
    }
    if (ForegroundOverride >= 0) {
        Foreground = ForegroundOverride;
    }
    if (BackgroundOverride >= 0) {
        Background = BackgroundOverride;
    }

    FJobWorkerPlan Plan;
    Plan.NumForeground = std::min(Foreground, MaxJobWorkers);
    Plan.NumBackground = std::min(Background, MaxJobWorkers - Plan.NumForeground);
    return Plan;
}

FJobSystem::FJobSystem(const FJobSystemConfig& Config) : Impl(MakeUnique<FImpl>()) {
    Impl->Owner = this;
    Impl->Topology = Config.bDetectTopology ? FCpuTopology::Detect() : Config.Topology;
    if (Impl->Topology.NumLogicalCores < 1) {
        Impl->Topology = FCpuTopology::MakeHomogeneous(1);
    }
    Impl->Plan = MakeWorkerPlan(Impl->Topology, Config.NumForegroundWorkers,
                                Config.NumBackgroundWorkers);
    Impl->bPinToCores = Config.bPinToCores;

    LOG(LogCore, Log, "JobSystem: %d foreground + %d background workers (%d logical cores, %s)",
        Impl->Plan.NumForeground, Impl->Plan.NumBackground, Impl->Topology.NumLogicalCores,
        Impl->Topology.IsHeterogeneous() ? "big.LITTLE" : "uniform");

    Impl->Threads.reserve(static_cast<size_t>(Impl->Plan.Total()));
    for (int32 Index = 0; Index < Impl->Plan.NumForeground; ++Index) {
        Impl->Threads.emplace_back(&FImpl::WorkerMain, Impl.get(), FImpl::EWorkerKind::Foreground,
                                   Index);
    }
    for (int32 Index = 0; Index < Impl->Plan.NumBackground; ++Index) {
        Impl->Threads.emplace_back(&FImpl::WorkerMain, Impl.get(), FImpl::EWorkerKind::Background,
                                   Impl->Plan.NumForeground + Index);
    }
}

FJobSystem::~FJobSystem() {
    Shutdown();
}

FJobHandle FJobSystem::Schedule(FJobFunction Function, EJobPriority Priority) {
    return FJobHandle(this, Impl->ScheduleInternal(std::move(Function), Priority, nullptr, 0));
}

FJobHandle FJobSystem::Schedule(FJobFunction Function, EJobPriority Priority,
                                const TArray<FJobHandle>& Dependencies) {
    return FJobHandle(this, Impl->ScheduleInternal(std::move(Function), Priority,
                                                   Dependencies.GetData(), Dependencies.Num()));
}

FJobHandle FJobSystem::ScheduleAfter(const FJobHandle& Dependency, FJobFunction Function,
                                     EJobPriority Priority) {
    return FJobHandle(this, Impl->ScheduleInternal(std::move(Function), Priority, &Dependency, 1));
}

FJobHandle FJobSystem::Combine(const TArray<FJobHandle>& Handles, EJobPriority Priority) {
    return Schedule(FJobFunction(), Priority, Handles);
}

void FJobSystem::Wait(const FJobHandle& Handle) {
    if (Handle.IsComplete()) {
        return;
    }
    if (Handle.Owner != this) {
        Handle.Owner->Wait(Handle);
        return;
    }
    const LSG::Detail::FJobState* State = Handle.State.get();
    Impl->WaitUntil([State]() { return State->bDone.load(std::memory_order_acquire); });
}

void FJobSystem::WaitAll(const TArray<FJobHandle>& Handles) {
    for (const FJobHandle& Handle : Handles) {
        Wait(Handle);
    }
}

void FJobSystem::WaitForIdle() {
    if (!ensure(GCurrentOwner != this)) {
        return;  // would wait for the calling job itself
    }
    FImpl* Data = Impl.get();
    Impl->WaitUntil([Data]() { return Data->Outstanding == 0; });
}

void FJobSystem::ParallelFor(int32 Count, const FParallelForBody& Body, int32 MinBatchSize,
                             EJobPriority Priority) {
    ParallelForRange(
        Count,
        [&Body](int32 Begin, int32 End) {
            for (int32 Index = Begin; Index < End; ++Index) {
                Body(Index);
            }
        },
        MinBatchSize, Priority);
}

void FJobSystem::ParallelForRange(int32 Count, const FParallelForRangeBody& Body,
                                  int32 MinBatchSize, EJobPriority Priority) {
    if (Count <= 0) {
        return;
    }
    MinBatchSize = std::max(1, MinBatchSize);
    const int32 NumWorkers = Impl->Plan.Total();
    if (NumWorkers == 0 || Count <= MinBatchSize) {
        Body(0, Count);
        return;
    }

    // About four chunks per participating thread balances fast and slow cores.
    const int32 Participants = NumWorkers + 1;
    const int32 TargetChunks = Participants * 4;
    const int32 ChunkSize = std::max(MinBatchSize, (Count + TargetChunks - 1) / TargetChunks);
    const int32 NumChunks = (Count + ChunkSize - 1) / ChunkSize;
    if (NumChunks <= 1) {
        Body(0, Count);
        return;
    }

    TSharedPtr<FParallelForState> State = MakeShared<FParallelForState>();
    State->Remaining.store(NumChunks, std::memory_order_relaxed);
    State->Count = Count;
    State->ChunkSize = ChunkSize;
    State->NumChunks = NumChunks;
    State->Body = &Body;

    const int32 NumHelpers = std::min(NumChunks - 1, NumWorkers);
    for (int32 Helper = 0; Helper < NumHelpers; ++Helper) {
        (void)Impl->ScheduleInternal([State]() { DrainChunks(*State); }, Priority, nullptr, 0);
    }

    DrainChunks(*State);

    // Other threads may still be inside their last chunk. Waiting does not need the helper
    // jobs themselves: late helpers find no chunk left and never touch Body.
    if (State->Remaining.load(std::memory_order_acquire) != 0) {
        const FParallelForState* Shared = State.get();
        Impl->WaitUntil(
            [Shared]() { return Shared->Remaining.load(std::memory_order_acquire) == 0; });
    }
}

void FJobSystem::Shutdown() {
    if (Impl->Threads.empty()) {
        Impl->Plan = FJobWorkerPlan();
        return;
    }
    WaitForIdle();
    {
        std::lock_guard<std::mutex> Lock(Impl->Mutex);
        Impl->bStopping = true;
        Impl->WakeUp.notify_all();
    }
    for (std::thread& Thread : Impl->Threads) {
        Thread.join();
    }
    Impl->Threads.clear();
    Impl->Plan = FJobWorkerPlan();
}

int32 FJobSystem::GetNumWorkers() const {
    return Impl->Plan.Total();
}

int32 FJobSystem::GetNumForegroundWorkers() const {
    return Impl->Plan.NumForeground;
}

int32 FJobSystem::GetNumBackgroundWorkers() const {
    return Impl->Plan.NumBackground;
}

const FCpuTopology& FJobSystem::GetTopology() const {
    return Impl->Topology;
}

int32 FJobSystem::GetNumOutstandingJobs() const {
    std::lock_guard<std::mutex> Lock(Impl->Mutex);
    return Impl->Outstanding;
}

int32 FJobSystem::GetCurrentWorkerIndex() {
    return GCurrentWorkerIndex;
}

FJobSystem& GetGlobalJobSystem() {
    static FJobSystem Instance;
    return Instance;
}
