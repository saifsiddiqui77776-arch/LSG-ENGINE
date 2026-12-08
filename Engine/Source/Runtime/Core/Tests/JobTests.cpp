#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <vector>

#include "Jobs.h"
#include "Stats.h"

namespace {

/** A system with an exact worker layout and no hardware detection (deterministic tests). */
FJobSystemConfig MakeConfig(int32 Foreground, int32 Background) {
    FJobSystemConfig Config;
    Config.NumForegroundWorkers = Foreground;
    Config.NumBackgroundWorkers = Background;
    Config.bDetectTopology = false;
    Config.Topology = FCpuTopology::MakeHomogeneous(8);
    return Config;
}

/** Polls (does not help run jobs) until the predicate is true or the timeout is over. */
template <typename TPredicate>
bool WaitUntilTrue(TPredicate Predicate, double TimeoutSeconds = 10.0) {
    const double Start = FPlatformTime::Seconds();
    while (!Predicate()) {
        if (FPlatformTime::Seconds() - Start > TimeoutSeconds) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

/** Opens a gate when destroyed, so a failing ASSERT cannot leave workers blocked forever. */
struct FGateOpener {
    explicit FGateOpener(std::atomic<bool>& InGate) : Gate(InGate) {}
    ~FGateOpener() { Gate.store(true); }
    std::atomic<bool>& Gate;
};

void BlockUntilOpen(const std::atomic<bool>& Gate) {
    while (!Gate.load()) {
        std::this_thread::sleep_for(std::chrono::microseconds(100));
    }
}

}  // namespace

// ---- CPU topology -----------------------------------------------------------------------

TEST(CpuTopology, HomogeneousClampsToOneCore) {
    const FCpuTopology Topology = FCpuTopology::MakeHomogeneous(0);
    EXPECT_EQ(Topology.NumLogicalCores, 1);
    ASSERT_EQ(Topology.PerformanceCores.Num(), 1);
    EXPECT_EQ(Topology.PerformanceCores[0], 0);
    EXPECT_TRUE(Topology.EfficiencyCores.IsEmpty());
    EXPECT_FALSE(Topology.IsHeterogeneous());
}

TEST(CpuTopology, HomogeneousListsEveryCore) {
    const FCpuTopology Topology = FCpuTopology::MakeHomogeneous(6);
    EXPECT_EQ(Topology.NumLogicalCores, 6);
    ASSERT_EQ(Topology.PerformanceCores.Num(), 6);
    for (int32 Core = 0; Core < 6; ++Core) {
        EXPECT_EQ(Topology.PerformanceCores[Core], Core);
    }
    EXPECT_FALSE(Topology.IsHeterogeneous());
}

TEST(CpuTopology, EqualCapacitiesAreHomogeneous) {
    const FCpuTopology Topology = FCpuTopology::FromCapacities({1024, 1024, 1024, 1024});
    EXPECT_EQ(Topology.NumLogicalCores, 4);
    EXPECT_EQ(Topology.PerformanceCores.Num(), 4);
    EXPECT_TRUE(Topology.EfficiencyCores.IsEmpty());
}

TEST(CpuTopology, DetectsLittleCoresOfThreeClusterChip) {
    // Typical phone: 4 little (1.8 GHz), 3 big (2.42 GHz), 1 prime (2.84 GHz).
    const FCpuTopology Topology = FCpuTopology::FromCapacities(
        {1800000, 1800000, 1800000, 1800000, 2420000, 2420000, 2420000, 2840000});
    EXPECT_TRUE(Topology.IsHeterogeneous());
    ASSERT_EQ(Topology.EfficiencyCores.Num(), 4);
    ASSERT_EQ(Topology.PerformanceCores.Num(), 4);
    EXPECT_EQ(Topology.EfficiencyCores[0], 0);
    EXPECT_EQ(Topology.EfficiencyCores[3], 3);
    EXPECT_EQ(Topology.PerformanceCores[0], 4);
    EXPECT_EQ(Topology.PerformanceCores[3], 7);
}

TEST(CpuTopology, SeventyFivePercentIsTheBoundary) {
    const FCpuTopology AtBoundary = FCpuTopology::FromCapacities({75, 100});
    EXPECT_EQ(AtBoundary.EfficiencyCores.Num(), 1);
    EXPECT_EQ(AtBoundary.PerformanceCores.Num(), 1);

    const FCpuTopology AboveBoundary = FCpuTopology::FromCapacities({76, 100});
    EXPECT_TRUE(AboveBoundary.EfficiencyCores.IsEmpty());
    EXPECT_EQ(AboveBoundary.PerformanceCores.Num(), 2);
}

TEST(CpuTopology, UnknownCapacityCountsAsPerformance) {
    const FCpuTopology Topology = FCpuTopology::FromCapacities({0, 400, 1024, 0});
    EXPECT_EQ(Topology.NumLogicalCores, 4);
    ASSERT_EQ(Topology.EfficiencyCores.Num(), 1);
    EXPECT_EQ(Topology.EfficiencyCores[0], 1);
    EXPECT_EQ(Topology.PerformanceCores.Num(), 3);
}

TEST(CpuTopology, AllUnknownIsHomogeneous) {
    const FCpuTopology Topology = FCpuTopology::FromCapacities({0, 0, 0});
    EXPECT_EQ(Topology.NumLogicalCores, 3);
    EXPECT_EQ(Topology.PerformanceCores.Num(), 3);
    EXPECT_FALSE(Topology.IsHeterogeneous());
}

TEST(CpuTopology, EmptyCapacitiesGiveOneCore) {
    const FCpuTopology Topology = FCpuTopology::FromCapacities(TArray<int64>());
    EXPECT_EQ(Topology.NumLogicalCores, 1);
    EXPECT_EQ(Topology.PerformanceCores.Num(), 1);
}

TEST(CpuTopology, DetectCoversEveryCoreExactlyOnce) {
    const FCpuTopology Topology = FCpuTopology::Detect();
    EXPECT_GE(Topology.NumLogicalCores, 1);
    EXPECT_EQ(Topology.PerformanceCores.Num() + Topology.EfficiencyCores.Num(),
              Topology.NumLogicalCores);
    for (int32 Core = 0; Core < Topology.NumLogicalCores; ++Core) {
        EXPECT_EQ(Topology.PerformanceCores.Contains(Core) + Topology.EfficiencyCores.Contains(Core),
                  1)
            << "core " << Core;
    }
}

// ---- Worker plan -------------------------------------------------------------------------

TEST(JobWorkerPlan, UniformCpuLeavesOneCoreForTheGameThread) {
    const FJobWorkerPlan Plan = FJobSystem::MakeWorkerPlan(FCpuTopology::MakeHomogeneous(8));
    EXPECT_EQ(Plan.NumForeground, 7);
    EXPECT_EQ(Plan.NumBackground, 0);
    EXPECT_EQ(Plan.Total(), 7);
}

TEST(JobWorkerPlan, SmallCpusStillGetOneWorker) {
    EXPECT_EQ(FJobSystem::MakeWorkerPlan(FCpuTopology::MakeHomogeneous(1)).NumForeground, 1);
    EXPECT_EQ(FJobSystem::MakeWorkerPlan(FCpuTopology::MakeHomogeneous(2)).NumForeground, 1);
}

TEST(JobWorkerPlan, BigLittleUsesPerformanceCoresMinusOneAndAllLittleCores) {
    const FCpuTopology Topology =
        FCpuTopology::FromCapacities({400, 400, 400, 400, 1024, 1024, 1024, 1024});
    const FJobWorkerPlan Plan = FJobSystem::MakeWorkerPlan(Topology);
    EXPECT_EQ(Plan.NumForeground, 3);
    EXPECT_EQ(Plan.NumBackground, 4);
}

TEST(JobWorkerPlan, BigLittleWithSinglePerformanceCoreKeepsOneForegroundWorker) {
    const FCpuTopology Topology = FCpuTopology::FromCapacities({400, 400, 400, 1024});
    const FJobWorkerPlan Plan = FJobSystem::MakeWorkerPlan(Topology);
    EXPECT_EQ(Plan.NumForeground, 1);
    EXPECT_EQ(Plan.NumBackground, 3);
}

TEST(JobWorkerPlan, OverridesReplaceAutomaticValues) {
    const FCpuTopology Topology =
        FCpuTopology::FromCapacities({400, 400, 400, 400, 1024, 1024, 1024, 1024});
    const FJobWorkerPlan Plan = FJobSystem::MakeWorkerPlan(Topology, 2, 1);
    EXPECT_EQ(Plan.NumForeground, 2);
    EXPECT_EQ(Plan.NumBackground, 1);

    const FJobWorkerPlan None = FJobSystem::MakeWorkerPlan(Topology, 0, 0);
    EXPECT_EQ(None.Total(), 0);

    const FJobWorkerPlan OnlyForegroundOverridden = FJobSystem::MakeWorkerPlan(Topology, 5, -1);
    EXPECT_EQ(OnlyForegroundOverridden.NumForeground, 5);
    EXPECT_EQ(OnlyForegroundOverridden.NumBackground, 4);
}

TEST(JobWorkerPlan, TotalIsClampedToTheMaximum) {
    const FCpuTopology Topology = FCpuTopology::MakeHomogeneous(8);
    const FJobWorkerPlan Huge = FJobSystem::MakeWorkerPlan(Topology, 1000, 1000);
    EXPECT_EQ(Huge.NumForeground, MaxJobWorkers);
    EXPECT_EQ(Huge.NumBackground, 0);

    const FJobWorkerPlan Split = FJobSystem::MakeWorkerPlan(Topology, 10, 1000);
    EXPECT_EQ(Split.NumForeground, 10);
    EXPECT_EQ(Split.NumBackground, MaxJobWorkers - 10);
}

// ---- Basics ------------------------------------------------------------------------------

TEST(JobSystem, ReportsItsWorkerLayout) {
    FJobSystem Jobs(MakeConfig(2, 1));
    EXPECT_EQ(Jobs.GetNumForegroundWorkers(), 2);
    EXPECT_EQ(Jobs.GetNumBackgroundWorkers(), 1);
    EXPECT_EQ(Jobs.GetNumWorkers(), 3);
    EXPECT_EQ(Jobs.GetTopology().NumLogicalCores, 8);
}

TEST(JobSystem, DefaultHandleIsInvalidAndComplete) {
    const FJobHandle Handle;
    EXPECT_FALSE(Handle.IsValid());
    EXPECT_TRUE(Handle.IsComplete());
    Handle.Wait();  // must return immediately
}

TEST(JobSystem, ScheduledJobRuns) {
    std::atomic<int> Counter{0};
    FJobSystem Jobs(MakeConfig(2, 0));
    FJobHandle Handle = Jobs.Schedule([&Counter]() { Counter.fetch_add(1); });
    EXPECT_TRUE(Handle.IsValid());
    Handle.Wait();
    EXPECT_TRUE(Handle.IsComplete());
    EXPECT_EQ(Counter.load(), 1);
}

TEST(JobSystem, WaitCanBeRepeatedAndHandlesCopied) {
    std::atomic<int> Counter{0};
    FJobSystem Jobs(MakeConfig(1, 0));
    FJobHandle Handle = Jobs.Schedule([&Counter]() { Counter.fetch_add(1); });
    const FJobHandle Copy = Handle;
    Handle.Wait();
    Handle.Wait();
    Copy.Wait();
    Jobs.Wait(Copy);
    EXPECT_EQ(Counter.load(), 1);
    EXPECT_TRUE(Copy.IsComplete());
}

TEST(JobSystem, EmptyFunctionIsAllowed) {
    FJobSystem Jobs(MakeConfig(1, 0));
    FJobHandle Handle = Jobs.Schedule(FJobFunction());
    Handle.Wait();
    EXPECT_TRUE(Handle.IsComplete());
}

TEST(JobSystem, TenThousandJobsAllRun) {
    std::atomic<int> Counter{0};
    FJobSystem Jobs(MakeConfig(3, 1));
    TArray<FJobHandle> Handles;
    for (int32 Index = 0; Index < 10000; ++Index) {
        Handles.Add(Jobs.Schedule([&Counter]() { Counter.fetch_add(1); }));
    }
    Jobs.WaitAll(Handles);
    EXPECT_EQ(Counter.load(), 10000);
    for (const FJobHandle& Handle : Handles) {
        EXPECT_TRUE(Handle.IsComplete());
    }
}

TEST(JobSystem, JobsRunOnWorkerThreadsWithValidIndex) {
    std::atomic<int> WrongThread{0};
    std::atomic<int> BadIndex{0};
    const std::thread::id MainThread = std::this_thread::get_id();
    FJobSystem Jobs(MakeConfig(2, 1));
    EXPECT_EQ(FJobSystem::GetCurrentWorkerIndex(), -1);

    // The test thread only polls, so every job must run on a worker.
    TArray<FJobHandle> Handles;
    for (int32 Index = 0; Index < 200; ++Index) {
        Handles.Add(Jobs.Schedule([&]() {
            if (std::this_thread::get_id() == MainThread) {
                WrongThread.fetch_add(1);
            }
            const int32 WorkerIndex = FJobSystem::GetCurrentWorkerIndex();
            if (WorkerIndex < 0 || WorkerIndex >= 3) {
                BadIndex.fetch_add(1);
            }
        }));
    }
    ASSERT_TRUE(WaitUntilTrue([&]() { return Handles.Last().IsComplete(); }));
    ASSERT_TRUE(WaitUntilTrue([&]() { return Jobs.GetNumOutstandingJobs() == 0; }));
    EXPECT_EQ(WrongThread.load(), 0);
    EXPECT_EQ(BadIndex.load(), 0);
}

TEST(JobSystem, ZeroWorkersRunsJobsInlineOnTheCallingThread) {
    FJobSystem Jobs(MakeConfig(0, 0));
    EXPECT_EQ(Jobs.GetNumWorkers(), 0);
    std::thread::id RanOn;
    bool bRan = false;
    FJobHandle Handle = Jobs.Schedule([&]() {
        bRan = true;
        RanOn = std::this_thread::get_id();
    });
    EXPECT_TRUE(bRan);  // already done when Schedule returns
    EXPECT_TRUE(Handle.IsComplete());
    EXPECT_EQ(RanOn, std::this_thread::get_id());
}

TEST(JobSystem, InlineModeRunsDependenciesInOrder) {
    FJobSystem Jobs(MakeConfig(0, 0));
    std::vector<int> Order;
    FJobHandle First = Jobs.Schedule([&]() { Order.push_back(1); });
    FJobHandle Second = Jobs.ScheduleAfter(First, [&]() { Order.push_back(2); });
    Jobs.ScheduleAfter(Second, [&]() { Order.push_back(3); });
    ASSERT_EQ(Order.size(), size_t{3});
    EXPECT_EQ(Order[0], 1);
    EXPECT_EQ(Order[1], 2);
    EXPECT_EQ(Order[2], 3);
}

// ---- Dependencies ------------------------------------------------------------------------

TEST(JobDependencies, ChainRunsInOrder) {
    std::mutex OrderMutex;
    std::vector<int> Order;
    FJobSystem Jobs(MakeConfig(3, 1));
    FJobHandle Previous;
    for (int Index = 0; Index < 50; ++Index) {
        Previous = Jobs.ScheduleAfter(Previous, [&, Index]() {
            std::lock_guard<std::mutex> Lock(OrderMutex);
            Order.push_back(Index);
        });
    }
    Previous.Wait();
    ASSERT_EQ(Order.size(), size_t{50});
    for (int Index = 0; Index < 50; ++Index) {
        EXPECT_EQ(Order[static_cast<size_t>(Index)], Index);
    }
}

TEST(JobDependencies, DependencyOnCompletedHandleRunsAtOnce) {
    std::atomic<int> Counter{0};
    FJobSystem Jobs(MakeConfig(2, 0));
    FJobHandle First = Jobs.Schedule([&Counter]() { Counter.fetch_add(1); });
    First.Wait();
    FJobHandle Second = Jobs.ScheduleAfter(First, [&Counter]() { Counter.fetch_add(10); });
    Second.Wait();
    EXPECT_EQ(Counter.load(), 11);
}

TEST(JobDependencies, InvalidDependencyIsIgnored) {
    std::atomic<int> Counter{0};
    FJobSystem Jobs(MakeConfig(2, 0));
    FJobHandle Handle = Jobs.ScheduleAfter(FJobHandle(), [&Counter]() { Counter.fetch_add(1); });
    Handle.Wait();
    EXPECT_EQ(Counter.load(), 1);
}

TEST(JobDependencies, DiamondRunsLastJobAfterBothBranches) {
    std::atomic<int> Stage{0};
    std::atomic<int> BranchesDone{0};
    std::atomic<int> SawBothBranches{0};
    FJobSystem Jobs(MakeConfig(3, 0));

    FJobHandle Root = Jobs.Schedule([&]() { Stage.store(1); });
    FJobHandle Left = Jobs.ScheduleAfter(Root, [&]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        BranchesDone.fetch_add(1);
    });
    FJobHandle Right = Jobs.ScheduleAfter(Root, [&]() { BranchesDone.fetch_add(1); });
    TArray<FJobHandle> Both;
    Both.Add(Left);
    Both.Add(Right);
    FJobHandle Last = Jobs.Schedule(
        [&]() { SawBothBranches.store(BranchesDone.load() == 2 && Stage.load() == 1); },
        EJobPriority::Normal, Both);
    Last.Wait();
    EXPECT_EQ(SawBothBranches.load(), 1);
}

TEST(JobDependencies, JobWaitsForEveryDependency) {
    std::atomic<int> Finished{0};
    std::atomic<int> SawAll{0};
    FJobSystem Jobs(MakeConfig(3, 1));
    TArray<FJobHandle> Dependencies;
    for (int32 Index = 0; Index < 8; ++Index) {
        Dependencies.Add(Jobs.Schedule([&Finished, Index]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(1 + Index));
            Finished.fetch_add(1);
        }));
    }
    FJobHandle Last = Jobs.Schedule([&]() { SawAll.store(Finished.load()); }, EJobPriority::Normal,
                                    Dependencies);
    Last.Wait();
    EXPECT_EQ(SawAll.load(), 8);
}

TEST(JobDependencies, SameDependencyTwiceStillWorks) {
    std::atomic<int> Counter{0};
    FJobSystem Jobs(MakeConfig(2, 0));
    FJobHandle First = Jobs.Schedule([&Counter]() { Counter.fetch_add(1); });
    TArray<FJobHandle> Twice;
    Twice.Add(First);
    Twice.Add(First);
    FJobHandle Second =
        Jobs.Schedule([&Counter]() { Counter.fetch_add(10); }, EJobPriority::Normal, Twice);
    Second.Wait();
    EXPECT_EQ(Counter.load(), 11);
}

TEST(JobDependencies, CombineCompletesAfterAllHandles) {
    std::atomic<int> Finished{0};
    FJobSystem Jobs(MakeConfig(3, 0));
    TArray<FJobHandle> Handles;
    for (int32 Index = 0; Index < 6; ++Index) {
        Handles.Add(Jobs.Schedule([&Finished]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            Finished.fetch_add(1);
        }));
    }
    FJobHandle Combined = Jobs.Combine(Handles);
    Combined.Wait();
    EXPECT_EQ(Finished.load(), 6);
    for (const FJobHandle& Handle : Handles) {
        EXPECT_TRUE(Handle.IsComplete());
    }
}

TEST(JobDependencies, CombineOfNothingCompletes) {
    FJobSystem Jobs(MakeConfig(1, 0));
    FJobHandle Combined = Jobs.Combine(TArray<FJobHandle>());
    Combined.Wait();
    EXPECT_TRUE(Combined.IsComplete());
}

TEST(JobDependencies, DependencyFromAnotherSystemIsWaitedFor) {
    std::atomic<int> Stage{0};
    std::atomic<int> Seen{-1};
    FJobSystem First(MakeConfig(1, 0));
    FJobSystem Second(MakeConfig(1, 0));
    FJobHandle Slow = First.Schedule([&Stage]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        Stage.store(1);
    });
    FJobHandle Dependent = Second.ScheduleAfter(Slow, [&]() { Seen.store(Stage.load()); });
    Dependent.Wait();
    EXPECT_EQ(Seen.load(), 1);
}

// ---- Waiting inside jobs, idle, shutdown --------------------------------------------------

TEST(JobSystem, WaitingInsideAJobDoesNotDeadlockASingleWorker) {
    std::atomic<int> Counter{0};
    FJobSystem Jobs(MakeConfig(1, 0));
    FJobHandle Outer = Jobs.Schedule([&]() {
        FJobHandle Child = Jobs.Schedule([&Counter]() { Counter.fetch_add(1); });
        Child.Wait();
        Counter.fetch_add(10);
    });
    Outer.Wait();
    EXPECT_EQ(Counter.load(), 11);
}

namespace {

void NestedRecursion(FJobSystem& Jobs, int Depth, std::atomic<int>& Reached) {
    Reached.fetch_add(1);
    if (Depth == 0) {
        return;
    }
    FJobHandle Child = Jobs.Schedule([&Jobs, Depth, &Reached]() {
        NestedRecursion(Jobs, Depth - 1, Reached);
    });
    Child.Wait();
}

}  // namespace

TEST(JobSystem, DeeplyNestedWaitsFinishWithOneWorker) {
    std::atomic<int> Reached{0};
    FJobSystem Jobs(MakeConfig(1, 0));
    FJobHandle Root = Jobs.Schedule([&]() { NestedRecursion(Jobs, 40, Reached); });
    Root.Wait();
    EXPECT_EQ(Reached.load(), 41);
}

TEST(JobSystem, WaitForIdleWaitsForAllJobs) {
    std::atomic<int> Counter{0};
    FJobSystem Jobs(MakeConfig(2, 1));
    for (int32 Index = 0; Index < 30; ++Index) {
        Jobs.Schedule([&Counter]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            Counter.fetch_add(1);
        });
    }
    Jobs.WaitForIdle();
    EXPECT_EQ(Counter.load(), 30);
    EXPECT_EQ(Jobs.GetNumOutstandingJobs(), 0);
}

TEST(JobSystem, WaitForIdleWithNothingScheduledReturns) {
    FJobSystem Jobs(MakeConfig(2, 0));
    Jobs.WaitForIdle();
    EXPECT_EQ(Jobs.GetNumOutstandingJobs(), 0);
}

TEST(JobSystem, ShutdownFinishesJobsThenRunsInline) {
    std::atomic<int> Counter{0};
    FJobSystem Jobs(MakeConfig(2, 1));
    for (int32 Index = 0; Index < 100; ++Index) {
        Jobs.Schedule([&Counter]() {
            std::this_thread::sleep_for(std::chrono::microseconds(200));
            Counter.fetch_add(1);
        });
    }
    Jobs.Shutdown();
    EXPECT_EQ(Counter.load(), 100);
    EXPECT_EQ(Jobs.GetNumWorkers(), 0);

    // Afterwards the system is in inline mode.
    std::thread::id RanOn;
    FJobHandle Handle = Jobs.Schedule([&]() { RanOn = std::this_thread::get_id(); });
    EXPECT_TRUE(Handle.IsComplete());
    EXPECT_EQ(RanOn, std::this_thread::get_id());

    Jobs.Shutdown();  // second call is harmless
}

TEST(JobSystem, DestructorFinishesQueuedJobs) {
    std::atomic<int> Counter{0};
    {
        FJobSystem Jobs(MakeConfig(2, 0));
        for (int32 Index = 0; Index < 100; ++Index) {
            Jobs.Schedule([&Counter]() {
                std::this_thread::sleep_for(std::chrono::microseconds(100));
                Counter.fetch_add(1);
            });
        }
    }
    EXPECT_EQ(Counter.load(), 100);
}

TEST(JobSystem, SchedulingFromManyThreadsAtOnce) {
    std::atomic<int> Counter{0};
    FJobSystem Jobs(MakeConfig(3, 1));
    constexpr int NumThreads = 4;
    constexpr int PerThread = 2000;
    std::vector<std::thread> Threads;
    for (int ThreadIndex = 0; ThreadIndex < NumThreads; ++ThreadIndex) {
        Threads.emplace_back([&]() {
            TArray<FJobHandle> Handles;
            for (int Index = 0; Index < PerThread; ++Index) {
                Handles.Add(Jobs.Schedule([&Counter]() { Counter.fetch_add(1); }));
            }
            Jobs.WaitAll(Handles);
        });
    }
    for (std::thread& Thread : Threads) {
        Thread.join();
    }
    EXPECT_EQ(Counter.load(), NumThreads * PerThread);
}

TEST(JobSystem, StatsCountScheduledAndExecutedJobs) {
    FStatCounter* Scheduled = FStatRegistry::Find("Jobs.Scheduled");
    FStatCounter* Executed = FStatRegistry::Find("Jobs.Executed");
    ASSERT_TRUE(Scheduled != nullptr);
    ASSERT_TRUE(Executed != nullptr);
    const int64 ScheduledBefore = Scheduled->Get();
    const int64 ExecutedBefore = Executed->Get();
    {
        FJobSystem Jobs(MakeConfig(2, 0));
        TArray<FJobHandle> Handles;
        for (int32 Index = 0; Index < 100; ++Index) {
            Handles.Add(Jobs.Schedule([]() {}));
        }
        Jobs.WaitAll(Handles);
    }
    EXPECT_EQ(Scheduled->Get() - ScheduledBefore, 100);
    EXPECT_EQ(Executed->Get() - ExecutedBefore, 100);
}

// ---- Priorities and big.LITTLE ------------------------------------------------------------

TEST(JobPriority, SingleWorkerRunsHighThenNormalThenLow) {
    std::atomic<bool> Gate{false};
    std::atomic<bool> Started{false};
    std::mutex OrderMutex;
    std::vector<int> Order;
    FJobSystem Jobs(MakeConfig(1, 0));
    FGateOpener Opener(Gate);

    Jobs.Schedule(
        [&]() {
            Started.store(true);
            BlockUntilOpen(Gate);
        },
        EJobPriority::High);
    ASSERT_TRUE(WaitUntilTrue([&]() { return Started.load(); }));

    auto Record = [&](int Label) {
        return [&OrderMutex, &Order, Label]() {
            std::lock_guard<std::mutex> Lock(OrderMutex);
            Order.push_back(Label);
        };
    };
    FJobHandle Low = Jobs.Schedule(Record(2), EJobPriority::Low);
    Jobs.Schedule(Record(1), EJobPriority::Normal);
    Jobs.Schedule(Record(0), EJobPriority::High);

    Gate.store(true);
    ASSERT_TRUE(WaitUntilTrue([&]() { return Low.IsComplete(); }));
    ASSERT_TRUE(WaitUntilTrue([&]() { return Jobs.GetNumOutstandingJobs() == 0; }));
    ASSERT_EQ(Order.size(), size_t{3});
    EXPECT_EQ(Order[0], 0);
    EXPECT_EQ(Order[1], 1);
    EXPECT_EQ(Order[2], 2);
}

TEST(JobPriority, JobsOfEqualPriorityRunInSchedulingOrder) {
    std::atomic<bool> Gate{false};
    std::atomic<bool> Started{false};
    std::vector<int> Order;
    FJobSystem Jobs(MakeConfig(1, 0));
    FGateOpener Opener(Gate);

    Jobs.Schedule(
        [&]() {
            Started.store(true);
            BlockUntilOpen(Gate);
        },
        EJobPriority::High);
    ASSERT_TRUE(WaitUntilTrue([&]() { return Started.load(); }));

    FJobHandle Last;
    for (int Index = 0; Index < 20; ++Index) {
        Last = Jobs.Schedule([&Order, Index]() { Order.push_back(Index); });
    }
    Gate.store(true);
    ASSERT_TRUE(WaitUntilTrue([&]() { return Last.IsComplete(); }));
    ASSERT_EQ(Order.size(), size_t{20});
    for (int Index = 0; Index < 20; ++Index) {
        EXPECT_EQ(Order[static_cast<size_t>(Index)], Index);
    }
}

TEST(JobPriority, BackgroundWorkerTakesLowJobsWhileForegroundIsBusy) {
    std::atomic<bool> Gate{false};
    std::atomic<bool> Started{false};
    std::atomic<int> RanOnWorker{-2};
    FJobSystem Jobs(MakeConfig(1, 1));
    FGateOpener Opener(Gate);

    Jobs.Schedule(
        [&]() {
            Started.store(true);
            BlockUntilOpen(Gate);
        },
        EJobPriority::High);
    ASSERT_TRUE(WaitUntilTrue([&]() { return Started.load(); }));

    FJobHandle Low = Jobs.Schedule([&]() { RanOnWorker.store(FJobSystem::GetCurrentWorkerIndex()); },
                                   EJobPriority::Low);
    // The foreground worker is blocked, so only the background worker (index 1) can finish it.
    ASSERT_TRUE(WaitUntilTrue([&]() { return Low.IsComplete(); }));
    EXPECT_EQ(RanOnWorker.load(), 1);
}

TEST(JobPriority, BackgroundWorkerHelpsWithNormalJobs) {
    std::atomic<bool> Gate{false};
    std::atomic<bool> Started{false};
    std::atomic<int> RanOnWorker{-2};
    FJobSystem Jobs(MakeConfig(1, 1));
    FGateOpener Opener(Gate);

    Jobs.Schedule(
        [&]() {
            Started.store(true);
            BlockUntilOpen(Gate);
        },
        EJobPriority::High);
    ASSERT_TRUE(WaitUntilTrue([&]() { return Started.load(); }));

    FJobHandle Normal = Jobs.Schedule(
        [&]() { RanOnWorker.store(FJobSystem::GetCurrentWorkerIndex()); }, EJobPriority::Normal);
    ASSERT_TRUE(WaitUntilTrue([&]() { return Normal.IsComplete(); }));
    EXPECT_EQ(RanOnWorker.load(), 1);
}

TEST(JobPriority, HighJobsNeverRunOnBackgroundWorkersWhileForegroundExists) {
    std::atomic<bool> Gate{false};
    std::atomic<bool> Started{false};
    FJobSystem Jobs(MakeConfig(1, 1));
    FGateOpener Opener(Gate);

    Jobs.Schedule(
        [&]() {
            Started.store(true);
            BlockUntilOpen(Gate);
        },
        EJobPriority::High);
    ASSERT_TRUE(WaitUntilTrue([&]() { return Started.load(); }));

    std::atomic<int> RanOnWorker{-2};
    FJobHandle High = Jobs.Schedule(
        [&]() { RanOnWorker.store(FJobSystem::GetCurrentWorkerIndex()); }, EJobPriority::High);
    // Give the idle background worker plenty of time to (wrongly) take the job.
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    EXPECT_FALSE(High.IsComplete());

    Gate.store(true);
    ASSERT_TRUE(WaitUntilTrue([&]() { return High.IsComplete(); }));
    EXPECT_EQ(RanOnWorker.load(), 0);
}

TEST(JobPriority, BackgroundWorkersRunHighJobsWhenNoForegroundWorkerExists) {
    std::atomic<int> RanOnWorker{-2};
    FJobSystem Jobs(MakeConfig(0, 1));
    FJobHandle High = Jobs.Schedule(
        [&]() { RanOnWorker.store(FJobSystem::GetCurrentWorkerIndex()); }, EJobPriority::High);
    ASSERT_TRUE(WaitUntilTrue([&]() { return High.IsComplete(); }));
    EXPECT_EQ(RanOnWorker.load(), 0);
}

TEST(JobPriority, WaitingThreadHelpsWithHighPriorityFirst) {
    std::atomic<bool> Gate{false};
    std::atomic<bool> Started{false};
    std::vector<int> Order;
    std::mutex OrderMutex;
    FJobSystem Jobs(MakeConfig(1, 0));
    FGateOpener Opener(Gate);

    Jobs.Schedule(
        [&]() {
            Started.store(true);
            BlockUntilOpen(Gate);
        },
        EJobPriority::High);
    ASSERT_TRUE(WaitUntilTrue([&]() { return Started.load(); }));

    // The only worker is blocked, so the waiting test thread must run these itself.
    FJobHandle Low = Jobs.Schedule(
        [&]() {
            std::lock_guard<std::mutex> Lock(OrderMutex);
            Order.push_back(2);
        },
        EJobPriority::Low);
    FJobHandle High = Jobs.Schedule(
        [&]() {
            std::lock_guard<std::mutex> Lock(OrderMutex);
            Order.push_back(0);
        },
        EJobPriority::High);
    Low.Wait();
    EXPECT_TRUE(High.IsComplete());
    ASSERT_EQ(Order.size(), size_t{2});
    EXPECT_EQ(Order[0], 0);
    EXPECT_EQ(Order[1], 2);
}

TEST(JobSystem, PinningToCoresIsBestEffortAndJobsStillRun) {
    FJobSystemConfig Config = MakeConfig(1, 1);
    Config.Topology = FCpuTopology::FromCapacities({400, 400, 1024, 1024});
    Config.bPinToCores = true;
    std::atomic<int> Counter{0};
    FJobSystem Jobs(Config);
    TArray<FJobHandle> Handles;
    for (int32 Index = 0; Index < 100; ++Index) {
        Handles.Add(Jobs.Schedule([&Counter]() { Counter.fetch_add(1); },
                                  Index % 2 == 0 ? EJobPriority::High : EJobPriority::Low));
    }
    Jobs.WaitAll(Handles);
    EXPECT_EQ(Counter.load(), 100);
}

// ---- ParallelFor -------------------------------------------------------------------------

TEST(ParallelFor, VisitsEveryIndexExactlyOnce) {
    FJobSystem Jobs(MakeConfig(3, 1));
    std::vector<int> Visits(100000, 0);
    Jobs.ParallelFor(static_cast<int32>(Visits.size()),
                     [&Visits](int32 Index) { Visits[static_cast<size_t>(Index)] += 1; });
    int64 Total = 0;
    for (const int Visit : Visits) {
        EXPECT_EQ(Visit, 1);
        Total += Visit;
    }
    EXPECT_EQ(Total, 100000);
}

TEST(ParallelFor, SumMatchesSerialResult) {
    FJobSystem Jobs(MakeConfig(2, 0));
    std::atomic<int64> Sum{0};
    Jobs.ParallelFor(
        5000, [&Sum](int32 Index) { Sum.fetch_add(Index); }, 16);
    EXPECT_EQ(Sum.load(), int64{4999} * 5000 / 2);
}

TEST(ParallelFor, ZeroOrNegativeCountDoesNothing) {
    FJobSystem Jobs(MakeConfig(2, 0));
    std::atomic<int> Calls{0};
    Jobs.ParallelFor(0, [&Calls](int32) { Calls.fetch_add(1); });
    Jobs.ParallelFor(-5, [&Calls](int32) { Calls.fetch_add(1); });
    EXPECT_EQ(Calls.load(), 0);
}

TEST(ParallelFor, CountOneRunsOnTheCallingThread) {
    FJobSystem Jobs(MakeConfig(2, 0));
    std::thread::id RanOn;
    int Calls = 0;
    Jobs.ParallelFor(1, [&](int32 Index) {
        EXPECT_EQ(Index, 0);
        RanOn = std::this_thread::get_id();
        ++Calls;
    });
    EXPECT_EQ(Calls, 1);
    EXPECT_EQ(RanOn, std::this_thread::get_id());
}

TEST(ParallelFor, MinBatchLargerThanCountRunsSeriallyOnTheCaller) {
    FJobSystem Jobs(MakeConfig(3, 0));
    std::vector<std::thread::id> Threads;
    Jobs.ParallelForRange(
        100,
        [&Threads](int32 Begin, int32 End) {
            EXPECT_EQ(Begin, 0);
            EXPECT_EQ(End, 100);
            Threads.push_back(std::this_thread::get_id());
        },
        100);
    ASSERT_EQ(Threads.size(), size_t{1});
    EXPECT_EQ(Threads[0], std::this_thread::get_id());
}

TEST(ParallelFor, RangesAreDisjointAndCoverEverything) {
    FJobSystem Jobs(MakeConfig(3, 1));
    constexpr int32 Count = 12345;
    std::vector<int> Visits(Count, 0);
    std::atomic<int64> Covered{0};
    Jobs.ParallelForRange(Count, [&](int32 Begin, int32 End) {
        EXPECT_LT(Begin, End);
        EXPECT_LE(End, Count);
        for (int32 Index = Begin; Index < End; ++Index) {
            Visits[static_cast<size_t>(Index)] += 1;
        }
        Covered.fetch_add(End - Begin);
    });
    EXPECT_EQ(Covered.load(), Count);
    for (const int Visit : Visits) {
        ASSERT_EQ(Visit, 1);
    }
}

TEST(ParallelFor, ChunksRespectMinBatchSize) {
    FJobSystem Jobs(MakeConfig(3, 0));
    constexpr int32 Count = 1000;
    constexpr int32 MinBatch = 64;
    std::mutex Mutex;
    std::vector<std::pair<int32, int32>> Ranges;
    Jobs.ParallelForRange(
        Count,
        [&](int32 Begin, int32 End) {
            std::lock_guard<std::mutex> Lock(Mutex);
            Ranges.emplace_back(Begin, End);
        },
        MinBatch);
    ASSERT_FALSE(Ranges.empty());
    for (const auto& Range : Ranges) {
        if (Range.second != Count) {
            EXPECT_GE(Range.second - Range.first, MinBatch);
        }
    }
}

TEST(ParallelFor, ZeroWorkersCallsBodyOnceForTheWholeRange) {
    FJobSystem Jobs(MakeConfig(0, 0));
    int Calls = 0;
    Jobs.ParallelForRange(1000, [&Calls](int32 Begin, int32 End) {
        EXPECT_EQ(Begin, 0);
        EXPECT_EQ(End, 1000);
        ++Calls;
    });
    EXPECT_EQ(Calls, 1);
}

TEST(ParallelFor, NestedParallelForCompletes) {
    FJobSystem Jobs(MakeConfig(2, 0));
    std::atomic<int64> Sum{0};
    Jobs.ParallelFor(16, [&](int32 Outer) {
        Jobs.ParallelFor(100, [&](int32 Inner) { Sum.fetch_add(Outer * 100 + Inner); });
    });
    EXPECT_EQ(Sum.load(), int64{1599} * 1600 / 2);
}

TEST(ParallelFor, CanRunInsideAJobOnASingleWorker) {
    FJobSystem Jobs(MakeConfig(1, 0));
    std::atomic<int64> Sum{0};
    FJobHandle Handle = Jobs.Schedule([&]() {
        Jobs.ParallelFor(1000, [&Sum](int32 Index) { Sum.fetch_add(Index); });
    });
    Handle.Wait();
    EXPECT_EQ(Sum.load(), int64{999} * 1000 / 2);
}

TEST(ParallelFor, ManyCallsInARowStayCorrect) {
    FJobSystem Jobs(MakeConfig(3, 1));
    for (int Round = 0; Round < 200; ++Round) {
        std::atomic<int> Calls{0};
        Jobs.ParallelFor(257, [&Calls](int32) { Calls.fetch_add(1); }, 4);
        ASSERT_EQ(Calls.load(), 257) << "round " << Round;
    }
}

TEST(ParallelFor, ConcurrentCallsFromDifferentThreads) {
    FJobSystem Jobs(MakeConfig(3, 0));
    std::atomic<int64> Total{0};
    std::vector<std::thread> Threads;
    for (int ThreadIndex = 0; ThreadIndex < 4; ++ThreadIndex) {
        Threads.emplace_back([&]() {
            for (int Round = 0; Round < 50; ++Round) {
                Jobs.ParallelFor(500, [&Total](int32) { Total.fetch_add(1); });
            }
        });
    }
    for (std::thread& Thread : Threads) {
        Thread.join();
    }
    EXPECT_EQ(Total.load(), int64{4} * 50 * 500);
}

// ---- Global system -----------------------------------------------------------------------

TEST(GlobalJobSystem, IsASingletonWithAtLeastOneWorker) {
    FJobSystem& First = GetGlobalJobSystem();
    FJobSystem& Second = GetGlobalJobSystem();
    EXPECT_EQ(&First, &Second);
    EXPECT_GE(First.GetNumWorkers(), 1);
    EXPECT_LE(First.GetNumWorkers(), MaxJobWorkers);
}

TEST(GlobalJobSystem, RunsJobsAndParallelFor) {
    FJobSystem& Jobs = GetGlobalJobSystem();
    std::atomic<int> Counter{0};
    Jobs.Schedule([&Counter]() { Counter.fetch_add(1); }).Wait();
    EXPECT_EQ(Counter.load(), 1);

    std::atomic<int64> Sum{0};
    Jobs.ParallelFor(10000, [&Sum](int32 Index) { Sum.fetch_add(Index); }, 32);
    EXPECT_EQ(Sum.load(), int64{9999} * 10000 / 2);
}
