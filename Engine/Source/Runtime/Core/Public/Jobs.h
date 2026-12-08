#pragma once

#include <functional>
#include <memory>

#include "Containers/Array.h"
#include "CoreTypes.h"
#include "Templates/SmartPointers.h"

class FJobSystem;

namespace LSG::Detail {
struct FJobState;
}  // namespace LSG::Detail

/** A unit of work. Must be copyable (it is stored in a std::function). */
using FJobFunction = std::function<void()>;
/** Loop body of ParallelFor: called once per index. */
using FParallelForBody = std::function<void(int32 Index)>;
/** Loop body of ParallelForRange: called once per chunk, covers [Begin, End). */
using FParallelForRangeBody = std::function<void(int32 Begin, int32 End)>;

/**
 * Who may run a job.
 *  - High:   latency critical work. Runs on foreground workers (big cores) only. Background
 *            workers take High jobs only when the system has no foreground workers at all.
 *  - Normal: any worker. Foreground workers prefer it over Low, background workers only run it
 *            when no Low job is waiting.
 *  - Low:    background work (streaming, compression). Background workers (little cores) prefer
 *            it; foreground workers run it only when nothing else is waiting.
 * A thread that waits for a job (FJobHandle::Wait) helps with jobs of any priority, High first.
 */
enum class EJobPriority : uint8 { High, Normal, Low };

/** Upper limit for foreground plus background workers of one FJobSystem. */
constexpr int32 MaxJobWorkers = 64;

/**
 * Which CPU cores are fast ("performance", big) and which are slow ("efficiency", little).
 * Core numbers are the Linux/Android CPU indices (cpu0, cpu1, ...).
 */
struct FCpuTopology {
    int32 NumLogicalCores = 1;
    TArray<int32> PerformanceCores;
    TArray<int32> EfficiencyCores;

    /** True when at least one performance and one efficiency core exist. */
    bool IsHeterogeneous() const { return !PerformanceCores.IsEmpty() && !EfficiencyCores.IsEmpty(); }

    /** NumCores identical performance cores (at least 1). */
    static FCpuTopology MakeHomogeneous(int32 NumCores);

    /**
     * Classifies cores by a per-core capacity number (index = core number): the Linux
     * cpu_capacity value or the maximum frequency, any unit. A core is an efficiency core when
     * its capacity is at most 75 % of the highest known capacity. Entries <= 0 mean "unknown"
     * and are treated as performance cores. An empty array gives one performance core.
     */
    static FCpuTopology FromCapacities(const TArray<int64>& Capacities);

    /** Reads the real topology from /sys on Linux/Android; homogeneous when unreadable. */
    static FCpuTopology Detect();
};

/** How many worker threads of each kind a job system starts. */
struct FJobWorkerPlan {
    int32 NumForeground = 0;
    int32 NumBackground = 0;
    int32 Total() const { return NumForeground + NumBackground; }
};

struct FJobSystemConfig {
    /** Foreground (big core) workers; -1 = choose automatically, 0 = none. */
    int32 NumForegroundWorkers = -1;
    /** Background (little core) workers; -1 = choose automatically, 0 = none. */
    int32 NumBackgroundWorkers = -1;
    /** true: read the topology from the device. false: use Topology below (tests). */
    bool bDetectTopology = true;
    FCpuTopology Topology;
    /** Pin foreground workers to performance cores and background workers to efficiency
     *  cores. Only done on Linux/Android with a heterogeneous topology; failures are ignored. */
    bool bPinToCores = false;
};

/**
 * Handle of a scheduled job. Copyable and cheap. A default constructed handle is invalid and
 * counts as complete. The FJobSystem that created a handle must outlive the handle while the
 * job is still incomplete (the system destructor finishes all jobs, so this only matters when
 * you keep a handle past the system's destruction: then only call IsComplete()).
 */
class FJobHandle {
public:
    FJobHandle() = default;

    bool IsValid() const { return State != nullptr; }

    /** true when the job has finished (or the handle is invalid). Lock free. */
    bool IsComplete() const;

    /** Blocks until the job has finished. While waiting, the calling thread runs other queued
     *  jobs, so waiting inside a job cannot deadlock the worker pool. */
    void Wait() const;

private:
    friend class FJobSystem;
    FJobHandle(FJobSystem* InOwner, TSharedPtr<LSG::Detail::FJobState> InState)
        : Owner(InOwner), State(std::move(InState)) {}

    FJobSystem* Owner = nullptr;
    TSharedPtr<LSG::Detail::FJobState> State;
};

/**
 * Worker thread pool with priorities, job dependencies and ParallelFor, aware of big.LITTLE
 * CPUs.
 *
 * Threads: foreground workers (default: performance cores minus one for the game thread) and
 * background workers (default: one per efficiency core, none on homogeneous CPUs). Job
 * functions run outside every internal lock and may schedule and wait for other jobs.
 *
 * Inline mode: with zero workers (or after Shutdown) Schedule runs the job immediately on the
 * calling thread. Everything stays deterministic and single threaded.
 *
 * Thread safety: Schedule, Combine, Wait, WaitAll, WaitForIdle and ParallelFor may be called
 * from any thread (including worker threads, except WaitForIdle). Shutdown and the destructor
 * must not run at the same time as calls from other threads. Exceptions are not supported
 * (the engine builds with -fno-exceptions).
 */
class FJobSystem {
public:
    explicit FJobSystem(const FJobSystemConfig& Config = FJobSystemConfig());
    /** Finishes all outstanding jobs (see Shutdown), then stops the workers. */
    ~FJobSystem();

    FJobSystem(const FJobSystem&) = delete;
    FJobSystem& operator=(const FJobSystem&) = delete;

    /**
     * Worker counts for a topology. Automatic values: homogeneous CPU = cores - 1 foreground
     * (at least 1) and no background workers; big.LITTLE = performance cores - 1 foreground
     * (at least 1) and one background worker per efficiency core. Override values >= 0 replace
     * the automatic value. The result is clamped so that the total is at most MaxJobWorkers.
     */
    static FJobWorkerPlan MakeWorkerPlan(const FCpuTopology& Topology,
                                         int32 ForegroundOverride = -1,
                                         int32 BackgroundOverride = -1);

    /** Queues Function. Runs on a worker thread (or inline in inline mode). */
    FJobHandle Schedule(FJobFunction Function, EJobPriority Priority = EJobPriority::Normal);

    /** Like above, but the job starts only after every handle in Dependencies is complete.
     *  Invalid and already complete handles are ignored. A dependency created by another
     *  FJobSystem is waited for right here before the job is queued. */
    FJobHandle Schedule(FJobFunction Function, EJobPriority Priority,
                        const TArray<FJobHandle>& Dependencies);

    /** Shortcut for a single dependency. */
    FJobHandle ScheduleAfter(const FJobHandle& Dependency, FJobFunction Function,
                             EJobPriority Priority = EJobPriority::Normal);

    /** Handle that completes when all Handles are complete (queues an empty job). */
    FJobHandle Combine(const TArray<FJobHandle>& Handles,
                       EJobPriority Priority = EJobPriority::Normal);

    /** Same as Handle.Wait(). */
    void Wait(const FJobHandle& Handle);
    void WaitAll(const TArray<FJobHandle>& Handles);

    /** Blocks until no job is queued, waiting or running. Must not be called from a job. */
    void WaitForIdle();

    /**
     * Calls Body(Index) for every Index in [0, Count) using the workers and the calling
     * thread, and returns when all calls are done. Indices are handed out in chunks of at
     * least MinBatchSize. Runs serially on the calling thread when Count <= MinBatchSize or
     * in inline mode. Body must be safe to call concurrently for different indices.
     */
    void ParallelFor(int32 Count, const FParallelForBody& Body, int32 MinBatchSize = 1,
                     EJobPriority Priority = EJobPriority::Normal);

    /** Like ParallelFor, but calls Body(Begin, End) once per chunk (cheaper for tiny bodies). */
    void ParallelForRange(int32 Count, const FParallelForRangeBody& Body, int32 MinBatchSize = 1,
                          EJobPriority Priority = EJobPriority::Normal);

    /** Waits for all outstanding jobs, then joins the workers. Afterwards the system is in
     *  inline mode. Safe to call more than once. */
    void Shutdown();

    int32 GetNumWorkers() const;
    int32 GetNumForegroundWorkers() const;
    int32 GetNumBackgroundWorkers() const;
    const FCpuTopology& GetTopology() const;

    /** Jobs scheduled but not yet complete. */
    int32 GetNumOutstandingJobs() const;

    /** Index of the calling worker thread (foreground workers first, then background
     *  workers), or -1 when called from a thread that is not a job worker. */
    static int32 GetCurrentWorkerIndex();

private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};

/** Process-wide job system with default settings, created on first use. */
FJobSystem& GetGlobalJobSystem();
