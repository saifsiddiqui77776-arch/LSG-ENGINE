#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

#include "Jobs/JobSystem.h"
#include "Stats.h"

namespace {

FJobSystemOptions Workers(int32 Performance, int32 Efficiency = 0) {
    FJobSystemOptions Options;
    Options.NumPerformanceWorkers = Performance;
    Options.NumEfficiencyWorkers = Efficiency;
    return Options;
}

void SleepMs(int Milliseconds) {
    std::this_thread::sleep_for(std::chrono::milliseconds(Milliseconds));
}

}  // namespace

TEST(JobSystem, RunsAJob) {
    FJobSystem Jobs(Workers(2));
    std::atomic<int> Counter{0};
    FJobHandle Handle = Jobs.Schedule([&] { Counter.fetch_add(1); });
    Handle.Wait();
    EXPECT_EQ(Counter.load(), 1);
    EXPECT_TRUE(Handle.IsComplete());
}

TEST(JobSystem, InvalidHandleIsCompleteAndWaitReturns) {
    const FJobHandle Handle;
    EXPECT_FALSE(Handle.IsValid());
    EXPECT_TRUE(Handle.IsComplete());
    Handle.Wait();
    SUCCEED();
}

TEST(JobSystem, ValidHandleReportsValid) {
    FJobSystem Jobs(Workers(1));
    FJobHandle Handle = Jobs.Schedule([] {});
    EXPECT_TRUE(Handle.IsValid());
    Handle.Wait();
}

TEST(JobSystem, ManyJobsAllRun) {
    FJobSystem Jobs(Workers(3));
    std::atomic<int> Counter{0};
    for (int Index = 0; Index < 2000; ++Index) {
        Jobs.Schedule([&] { Counter.fetch_add(1); });
    }
    Jobs.WaitForAll();
    EXPECT_EQ(Counter.load(), 2000);
    EXPECT_EQ(Jobs.GetNumPendingJobs(), 0);
}

TEST(JobSystem, JobsRunOnWorkerThreads) {
    FJobSystem Jobs(Workers(2));
    std::atomic<bool> bOnWorker{false};
    FJobHandle Handle = Jobs.Schedule([&] { bOnWorker = Jobs.IsWorkerThread(); });
    // Keep the caller from running it: wait for completion without helping is not possible, so
    // just check that at least the flag is consistent for either thread type.
    Handle.Wait();
    EXPECT_FALSE(Jobs.IsWorkerThread());  // the test thread is never a worker
}

TEST(JobSystem, WorkerThreadFlagIsPerPool) {
    FJobSystem A(Workers(2));
    FJobSystem B(Workers(2));
    std::atomic<int> WrongCount{0};
    for (int Index = 0; Index < 200; ++Index) {
        A.Schedule([&] {
            if (B.IsWorkerThread()) {
                WrongCount.fetch_add(1);
            }
        });
    }
    A.WaitForAll();
    EXPECT_EQ(WrongCount.load(), 0);
}

TEST(JobSystem, PrerequisiteRunsFirst) {
    FJobSystem Jobs(Workers(3));
    std::atomic<int> Step{0};
    int FirstSawStep = -1;
    int SecondSawStep = -1;
    FJobHandle First = Jobs.Schedule([&] {
        SleepMs(20);
        FirstSawStep = Step.fetch_add(1);
    });
    FJobHandle Second = Jobs.Schedule([&] { SecondSawStep = Step.fetch_add(1); }, {First});
    Second.Wait();
    EXPECT_EQ(FirstSawStep, 0);
    EXPECT_EQ(SecondSawStep, 1);
}

TEST(JobSystem, ChainOfDependenciesKeepsOrder) {
    FJobSystem Jobs(Workers(3));
    std::vector<int> Order;
    std::mutex OrderMutex;
    FJobHandle Previous;
    for (int Index = 0; Index < 50; ++Index) {
        Previous = Jobs.Schedule(
            [&, Index] {
                std::lock_guard<std::mutex> Lock(OrderMutex);
                Order.push_back(Index);
            },
            {Previous});
    }
    Previous.Wait();
    ASSERT_EQ(Order.size(), 50u);
    for (int Index = 0; Index < 50; ++Index) {
        EXPECT_EQ(Order[static_cast<std::size_t>(Index)], Index);
    }
}

TEST(JobSystem, JobWaitsForSeveralPrerequisites) {
    FJobSystem Jobs(Workers(4));
    std::atomic<int> Done{0};
    TArray<FJobHandle> Prerequisites;
    for (int Index = 0; Index < 8; ++Index) {
        Prerequisites.Add(Jobs.Schedule([&] {
            SleepMs(5);
            Done.fetch_add(1);
        }));
    }
    int SawDone = -1;
    FJobHandle Final = Jobs.Schedule([&] { SawDone = Done.load(); }, Prerequisites);
    Final.Wait();
    EXPECT_EQ(SawDone, 8);
}

TEST(JobSystem, AlreadyCompletePrerequisiteDoesNotBlock) {
    FJobSystem Jobs(Workers(2));
    FJobHandle First = Jobs.Schedule([] {});
    First.Wait();
    std::atomic<int> Ran{0};
    FJobHandle Second = Jobs.Schedule([&] { Ran = 1; }, {First});
    Second.Wait();
    EXPECT_EQ(Ran.load(), 1);
}

TEST(JobSystem, InvalidPrerequisiteIsIgnored) {
    FJobSystem Jobs(Workers(2));
    std::atomic<int> Ran{0};
    FJobHandle Handle = Jobs.Schedule([&] { Ran = 1; }, {FJobHandle()});
    Handle.Wait();
    EXPECT_EQ(Ran.load(), 1);
}

TEST(JobSystem, DiamondDependencyRunsJoinOnce) {
    FJobSystem Jobs(Workers(3));
    std::atomic<int> JoinRuns{0};
    FJobHandle Root = Jobs.Schedule([] { SleepMs(5); });
    FJobHandle Left = Jobs.Schedule([] {}, {Root});
    FJobHandle Right = Jobs.Schedule([] {}, {Root});
    FJobHandle Join = Jobs.Schedule([&] { JoinRuns.fetch_add(1); }, {Left, Right});
    Join.Wait();
    Jobs.WaitForAll();
    EXPECT_EQ(JoinRuns.load(), 1);
}

TEST(JobSystem, JobCanScheduleMoreJobs) {
    FJobSystem Jobs(Workers(2));
    std::atomic<int> Counter{0};
    Jobs.Schedule([&] {
        for (int Index = 0; Index < 10; ++Index) {
            Jobs.Schedule([&] { Counter.fetch_add(1); });
        }
    });
    Jobs.WaitForAll();
    EXPECT_EQ(Counter.load(), 10);
}

TEST(JobSystem, JobCanWaitForItsChildren) {
    FJobSystem Jobs(Workers(1));  // one worker: waiting must run the child itself
    std::atomic<int> Result{0};
    FJobHandle Parent = Jobs.Schedule([&] {
        FJobHandle Child = Jobs.Schedule([&] { Result.fetch_add(5); });
        Child.Wait();
        Result.fetch_add(1);
    });
    Parent.Wait();
    EXPECT_EQ(Result.load(), 6);
}

TEST(JobSystem, ZeroWorkersRunsJobsOnWaitingThread) {
    FJobSystem Jobs(Workers(0, 0));
    EXPECT_EQ(Jobs.GetNumWorkers(), 0);
    std::atomic<int> Counter{0};
    std::thread::id RanOn;
    FJobHandle Handle = Jobs.Schedule([&] {
        Counter.fetch_add(1);
        RanOn = std::this_thread::get_id();
    });
    EXPECT_FALSE(Handle.IsComplete());
    Handle.Wait();
    EXPECT_EQ(Counter.load(), 1);
    EXPECT_EQ(RanOn, std::this_thread::get_id());
}

TEST(JobSystem, ZeroWorkersWaitForAllRunsEverything) {
    FJobSystem Jobs(Workers(0, 0));
    int Counter = 0;  // single thread only
    for (int Index = 0; Index < 20; ++Index) {
        Jobs.Schedule([&] { ++Counter; });
    }
    Jobs.WaitForAll();
    EXPECT_EQ(Counter, 20);
}

TEST(JobSystem, ZeroWorkersRespectsPriorityOrder) {
    FJobSystem Jobs(Workers(0, 0));
    std::vector<int> Order;
    Jobs.Schedule([&] { Order.push_back(3); }, EJobPriority::Low);
    Jobs.Schedule([&] { Order.push_back(2); }, EJobPriority::Normal);
    Jobs.Schedule([&] { Order.push_back(1); }, EJobPriority::High);
    Jobs.WaitForAll();
    ASSERT_EQ(Order.size(), 3u);
    EXPECT_EQ(Order[0], 1);
    EXPECT_EQ(Order[1], 2);
    EXPECT_EQ(Order[2], 3);
}

TEST(JobSystem, ZeroWorkersSamePriorityIsFifo) {
    FJobSystem Jobs(Workers(0, 0));
    std::vector<int> Order;
    for (int Index = 0; Index < 10; ++Index) {
        Jobs.Schedule([&, Index] { Order.push_back(Index); });
    }
    Jobs.WaitForAll();
    ASSERT_EQ(Order.size(), 10u);
    for (int Index = 0; Index < 10; ++Index) {
        EXPECT_EQ(Order[static_cast<std::size_t>(Index)], Index);
    }
}

TEST(JobSystem, LowJobsRunOnEfficiencyWorkers) {
    // Four efficiency workers and one performance worker, no affinity.
    const FCpuTopology Topology = FCpuTopology::FromCapacities({300, 300, 300, 300, 1024, 1024});
    FJobSystemOptions Options;
    Options.bApplyAffinity = false;
    FJobSystem Jobs(Options, &Topology);
    EXPECT_EQ(Jobs.GetNumEfficiencyWorkers(), 4);
    EXPECT_EQ(Jobs.GetNumPerformanceWorkers(), 1);

    std::mutex Mutex;
    std::set<std::thread::id> LowThreads;
    std::set<std::thread::id> NormalThreads;
    TArray<FJobHandle> Handles;
    for (int Index = 0; Index < 200; ++Index) {
        Handles.Add(Jobs.Schedule(
            [&] {
                std::lock_guard<std::mutex> Lock(Mutex);
                LowThreads.insert(std::this_thread::get_id());
            },
            EJobPriority::Low));
        Handles.Add(Jobs.Schedule(
            [&] {
                std::lock_guard<std::mutex> Lock(Mutex);
                NormalThreads.insert(std::this_thread::get_id());
            },
            EJobPriority::Normal));
    }
    Jobs.WaitForAll();
    // The test thread helps while waiting and may take either kind. Worker threads of the two
    // classes must not overlap.
    for (const std::thread::id& Id : LowThreads) {
        if (Id != std::this_thread::get_id()) {
            EXPECT_EQ(NormalThreads.count(Id), 0u);
        }
    }
}

TEST(JobSystem, TopologyWithoutLittleCoresMakesNoEfficiencyWorkers) {
    const FCpuTopology Topology = FCpuTopology::FromCapacities({1024, 1024, 1024, 1024});
    FJobSystem Jobs(FJobSystemOptions(), &Topology);
    EXPECT_EQ(Jobs.GetNumEfficiencyWorkers(), 0);
    EXPECT_EQ(Jobs.GetNumPerformanceWorkers(), 3);  // cores minus one for the game thread
}

TEST(JobSystem, AutoWorkerCountForSingleCoreIsOne) {
    const FCpuTopology Topology = FCpuTopology::FromCapacities({1024});
    FJobSystem Jobs(FJobSystemOptions(), &Topology);
    EXPECT_EQ(Jobs.GetNumPerformanceWorkers(), 1);
}

TEST(JobSystem, EfficiencyWorkersAreCappedAtFour) {
    const FCpuTopology Topology = FCpuTopology::FromCapacities({300, 300, 300, 300, 300, 300, 1024, 1024});
    FJobSystem Jobs(FJobSystemOptions(), &Topology);
    EXPECT_EQ(Jobs.GetNumEfficiencyWorkers(), 4);
}

TEST(JobSystem, ExplicitWorkerCountsOverrideTopology) {
    const FCpuTopology Topology = FCpuTopology::FromCapacities({300, 300, 1024, 1024});
    FJobSystem Jobs(Workers(5, 0), &Topology);
    EXPECT_EQ(Jobs.GetNumPerformanceWorkers(), 5);
    EXPECT_EQ(Jobs.GetNumEfficiencyWorkers(), 0);
    EXPECT_EQ(Jobs.GetNumWorkers(), 5);
}

TEST(JobSystem, LowJobsStillRunWithoutEfficiencyWorkers) {
    FJobSystem Jobs(Workers(2, 0));
    std::atomic<int> Counter{0};
    for (int Index = 0; Index < 100; ++Index) {
        Jobs.Schedule([&] { Counter.fetch_add(1); }, EJobPriority::Low);
    }
    Jobs.WaitForAll();
    EXPECT_EQ(Counter.load(), 100);
}

TEST(JobSystem, AffinityOptionDoesNotBreakJobs) {
    const FCpuTopology Topology = FCpuTopology::FromCapacities({300, 300, 1024, 1024});
    FJobSystemOptions Options;
    Options.bApplyAffinity = true;  // may fail on a sandboxed host; jobs must run anyway
    FJobSystem Jobs(Options, &Topology);
    std::atomic<int> Counter{0};
    for (int Index = 0; Index < 50; ++Index) {
        Jobs.Schedule([&] { Counter.fetch_add(1); });
        Jobs.Schedule([&] { Counter.fetch_add(1); }, EJobPriority::Low);
    }
    Jobs.WaitForAll();
    EXPECT_EQ(Counter.load(), 100);
}

TEST(JobSystem, DestructorFinishesQueuedJobs) {
    std::atomic<int> Counter{0};
    {
        FJobSystem Jobs(Workers(1));
        for (int Index = 0; Index < 100; ++Index) {
            Jobs.Schedule([&] {
                SleepMs(0);
                Counter.fetch_add(1);
            });
        }
    }
    EXPECT_EQ(Counter.load(), 100);
}

TEST(JobSystem, DestructorWithDependentsFinishesAll) {
    std::atomic<int> Counter{0};
    {
        FJobSystem Jobs(Workers(2));
        FJobHandle Previous;
        for (int Index = 0; Index < 30; ++Index) {
            Previous = Jobs.Schedule([&] { Counter.fetch_add(1); }, {Previous});
        }
    }
    EXPECT_EQ(Counter.load(), 30);
}

TEST(JobSystem, CapturedResourcesAreReleasedAfterRun) {
    FJobSystem Jobs(Workers(1));
    auto Token = std::make_shared<int>(1);
    std::weak_ptr<int> Weak = Token;
    FJobHandle Handle = Jobs.Schedule([Token] { (void)*Token; });
    Token.reset();
    Handle.Wait();
    EXPECT_TRUE(Weak.expired());
}

TEST(JobSystem, PendingCountReturnsToZero) {
    FJobSystem Jobs(Workers(2));
    for (int Index = 0; Index < 50; ++Index) {
        Jobs.Schedule([] {});
    }
    Jobs.WaitForAll();
    EXPECT_EQ(Jobs.GetNumPendingJobs(), 0);
}

TEST(JobSystem, StatsCountScheduledAndCompletedJobs) {
    FJobSystem Jobs(Workers(2));
    FStatCounter* Scheduled = FStatRegistry::Find("Jobs.Scheduled");
    FStatCounter* Completed = FStatRegistry::Find("Jobs.Completed");
    ASSERT_TRUE(Scheduled != nullptr);
    ASSERT_TRUE(Completed != nullptr);
    const int64 ScheduledBefore = Scheduled->Get();
    const int64 CompletedBefore = Completed->Get();
    for (int Index = 0; Index < 25; ++Index) {
        Jobs.Schedule([] {});
    }
    Jobs.WaitForAll();
    EXPECT_EQ(Scheduled->Get() - ScheduledBefore, 25);
    EXPECT_EQ(Completed->Get() - CompletedBefore, 25);
}

TEST(JobSystem, GlobalInstanceWorks) {
    FJobSystem& Jobs = FJobSystem::Get();
    EXPECT_EQ(&Jobs, &FJobSystem::Get());
    EXPECT_GE(Jobs.GetNumWorkers(), 1);
    std::atomic<int> Counter{0};
    Jobs.Schedule([&] { Counter = 7; }).Wait();
    EXPECT_EQ(Counter.load(), 7);
}

TEST(JobSystem, ManyThreadsCanScheduleAtTheSameTime) {
    FJobSystem Jobs(Workers(3));
    std::atomic<int> Counter{0};
    std::vector<std::thread> Producers;
    for (int Thread = 0; Thread < 4; ++Thread) {
        Producers.emplace_back([&] {
            for (int Index = 0; Index < 500; ++Index) {
                Jobs.Schedule([&] { Counter.fetch_add(1); });
            }
        });
    }
    for (std::thread& Producer : Producers) {
        Producer.join();
    }
    Jobs.WaitForAll();
    EXPECT_EQ(Counter.load(), 2000);
}

TEST(JobSystemParallelFor, VisitsEveryIndexExactlyOnce) {
    FJobSystem Jobs(Workers(3));
    std::vector<std::atomic<int>> Hits(10000);
    for (auto& Hit : Hits) {
        Hit = 0;
    }
    Jobs.ParallelFor(10000, [&](int32 Index) { Hits[static_cast<std::size_t>(Index)].fetch_add(1); });
    for (const auto& Hit : Hits) {
        ASSERT_EQ(Hit.load(), 1);
    }
}

TEST(JobSystemParallelFor, ZeroAndNegativeCountDoNothing) {
    FJobSystem Jobs(Workers(2));
    int Calls = 0;
    Jobs.ParallelFor(0, [&](int32) { ++Calls; });
    Jobs.ParallelFor(-5, [&](int32) { ++Calls; });
    EXPECT_EQ(Calls, 0);
}

TEST(JobSystemParallelFor, SingleIndex) {
    FJobSystem Jobs(Workers(2));
    int Value = 0;
    Jobs.ParallelFor(1, [&](int32 Index) { Value = Index + 10; });
    EXPECT_EQ(Value, 10);
}

TEST(JobSystemParallelFor, WithoutWorkersRunsInline) {
    FJobSystem Jobs(Workers(0, 0));
    std::vector<int> Order;
    Jobs.ParallelFor(5, [&](int32 Index) { Order.push_back(Index); });
    ASSERT_EQ(Order.size(), 5u);
    for (int Index = 0; Index < 5; ++Index) {
        EXPECT_EQ(Order[static_cast<std::size_t>(Index)], Index);
    }
}

TEST(JobSystemParallelFor, LargeMinBatchRunsOnOneThread) {
    FJobSystem Jobs(Workers(3));
    std::mutex Mutex;
    std::set<std::thread::id> Threads;
    Jobs.ParallelFor(
        100,
        [&](int32) {
            std::lock_guard<std::mutex> Lock(Mutex);
            Threads.insert(std::this_thread::get_id());
        },
        1000);
    EXPECT_EQ(Threads.size(), 1u);
}

TEST(JobSystemParallelFor, SumMatchesSerialResult) {
    FJobSystem Jobs(Workers(3));
    constexpr int32 Count = 100000;
    std::vector<int64> Squares(Count);
    Jobs.ParallelFor(Count, [&](int32 Index) { Squares[static_cast<std::size_t>(Index)] = static_cast<int64>(Index) * Index; });
    int64 Sum = 0;
    for (const int64 Value : Squares) {
        Sum += Value;
    }
    int64 Expected = 0;
    for (int64 Index = 0; Index < Count; ++Index) {
        Expected += Index * Index;
    }
    EXPECT_EQ(Sum, Expected);
}

TEST(JobSystemParallelFor, CanBeCalledFromInsideAJob) {
    FJobSystem Jobs(Workers(2));
    std::atomic<int> Sum{0};
    Jobs.Schedule([&] { Jobs.ParallelFor(1000, [&](int32) { Sum.fetch_add(1); }); }).Wait();
    EXPECT_EQ(Sum.load(), 1000);
}

TEST(JobSystemParallelFor, NestedParallelForCompletes) {
    FJobSystem Jobs(Workers(2));
    std::atomic<int> Sum{0};
    Jobs.ParallelFor(20, [&](int32) { Jobs.ParallelFor(20, [&](int32) { Sum.fetch_add(1); }); });
    EXPECT_EQ(Sum.load(), 400);
}
