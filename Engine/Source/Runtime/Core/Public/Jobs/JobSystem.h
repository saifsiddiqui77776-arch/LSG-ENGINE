#pragma once

#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

#include "Containers/Array.h"
#include "CoreTypes.h"
#include "Jobs/CpuTopology.h"
#include "Templates/SmartPointers.h"

class FJobSystem;

/** Scheduling priority. High and Normal run on performance workers, Low is background work. */
enum class EJobPriority : uint8 { High = 0, Normal = 1, Low = 2 };

using FJobFunction = std::function<void()>;

namespace LSG::Detail {
struct FJobState;
}

/**
 * Handle to a scheduled job. Cheap to copy. A default-constructed handle is "invalid" and counts
 * as already complete, so it can be used as an empty prerequisite.
 *
 * A handle must not be waited on after the FJobSystem that created it was destroyed, unless the
 * job was complete before that (the destructor of FJobSystem finishes all jobs first).
 */
class FJobHandle {
public:
    FJobHandle() = default;

    bool IsValid() const { return State != nullptr; }
    bool IsComplete() const;

    /** Blocks until the job finished. The waiting thread runs other queued jobs meanwhile, so a
     *  job may safely wait for jobs it scheduled itself. */
    void Wait() const;

private:
    friend class FJobSystem;
    explicit FJobHandle(TSharedPtr<LSG::Detail::FJobState> InState) : State(std::move(InState)) {}

    TSharedPtr<LSG::Detail::FJobState> State;
};

struct FJobSystemOptions {
    /** Workers for High/Normal jobs. -1 = number of Performance cores minus one (at least 1). */
    int32 NumPerformanceWorkers = -1;
    /** Workers that only run Low jobs. -1 = number of Efficiency cores (at most 4);
     *  0 = no such workers (then performance workers also take Low jobs). */
    int32 NumEfficiencyWorkers = -1;
    /** Restricts each worker to the cores of its class with sched_setaffinity (Linux/Android).
     *  Failures are ignored. On by default only on Android. */
#if defined(__ANDROID__)
    bool bApplyAffinity = true;
#else
    bool bApplyAffinity = false;
#endif
};

/**
 * Thread pool with priorities, prerequisites and a big.LITTLE aware layout.
 *
 * - Performance workers run High, then Normal jobs. When the pool has no efficiency workers they
 *   also run Low jobs once nothing else is queued.
 * - Efficiency workers (only created when the CPU has slower cores) run Low jobs only.
 * - A job with prerequisites is queued only after all of them completed.
 * - Wait() and WaitForAll() run queued jobs on the waiting thread, so waiting never starves the
 *   pool. With zero workers all jobs run on threads that wait.
 * - Jobs must not throw (the engine builds without exceptions).
 *
 * All member functions are thread-safe. Do not call WaitForAll() from inside a job.
 */
class FJobSystem {
public:
    /** Detects the CPU topology itself unless one is given (tests pass fake ones). */
    explicit FJobSystem(const FJobSystemOptions& Options = FJobSystemOptions(),
                        const FCpuTopology* TopologyOverride = nullptr);
    /** Finishes all scheduled jobs, then stops the workers. */
    ~FJobSystem();

    FJobSystem(const FJobSystem&) = delete;
    FJobSystem& operator=(const FJobSystem&) = delete;

    /** Process-wide pool with default options, created on first use and never destroyed. */
    static FJobSystem& Get();

    FJobHandle Schedule(FJobFunction Job, EJobPriority Priority = EJobPriority::Normal);
    FJobHandle Schedule(FJobFunction Job, const TArray<FJobHandle>& Prerequisites,
                        EJobPriority Priority = EJobPriority::Normal);

    /**
     * Calls Body(Index) for every Index in [0, Count) and returns when all calls are done. The
     * range is split into batches of at least MinBatchSize indices; the calling thread takes part.
     * Body runs concurrently on several threads, so it must only touch its own index's data.
     */
    void ParallelFor(int32 Count, const std::function<void(int32)>& Body, int32 MinBatchSize = 1);

    /** Blocks until every job scheduled so far (and those they schedule) is complete. */
    void WaitForAll();

    int32 GetNumWorkers() const { return NumPerformanceWorkers + NumEfficiencyWorkers; }
    int32 GetNumPerformanceWorkers() const { return NumPerformanceWorkers; }
    int32 GetNumEfficiencyWorkers() const { return NumEfficiencyWorkers; }
    /** Jobs scheduled and not yet complete (queued, waiting for prerequisites, or running). */
    int32 GetNumPendingJobs() const { return Outstanding.load(); }
    /** True when the calling thread is one of this pool's workers. */
    bool IsWorkerThread() const;

private:
    friend class FJobHandle;
    using FStatePtr = TSharedPtr<LSG::Detail::FJobState>;

    void Enqueue(const FStatePtr& State);
    /** Takes the best job allowed for the caller, or returns nullptr. Needs QueueMutex held. */
    FStatePtr PopLocked(bool bAllowHighNormal, bool bAllowLow);
    bool RunOneJob();
    void RunJob(const FStatePtr& State);
    void Complete(const FStatePtr& State);
    void WorkerMain(bool bEfficiency, int32 WorkerIndex, TArray<int32> AffinityCores);
    template <typename Predicate>
    void HelpUntil(Predicate IsDone);
    void NotifyWaiters();

    int32 NumPerformanceWorkers = 0;
    int32 NumEfficiencyWorkers = 0;
    bool bApplyAffinity = false;

    std::mutex QueueMutex;
    std::condition_variable PerformanceCv;
    std::condition_variable EfficiencyCv;
    std::deque<FStatePtr> Queues[3];
    bool bShuttingDown = false;

    std::vector<std::thread> Workers;
    std::atomic<int32> Outstanding{0};

    std::mutex DoneMutex;
    std::condition_variable DoneCv;
    std::atomic<int32> NumWaiters{0};
};
