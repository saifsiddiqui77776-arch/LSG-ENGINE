#include <gtest/gtest.h>

#include <chrono>
#include <cstring>
#include <thread>
#include <vector>

#include "Stats.h"

namespace {

DEFINE_STAT_COUNTER(GTestGlobalCounter, "Test.GlobalCounter", "TestStatsGlobal");

int GLoggedLines = 0;

void CountingSink(const FLogCategory&, ELogVerbosity, const char*) {
    ++GLoggedLines;
}

int32 IndexOfName(const TArray<FStatSnapshot>& Items, const char* Name) {
    for (int32 Index = 0; Index < Items.Num(); ++Index) {
        if (std::strcmp(Items[Index].Name, Name) == 0) {
            return Index;
        }
    }
    return INDEX_NONE;
}

}  // namespace

TEST(StatCounter, StartsAtZero) {
    FStatCounter Counter("Test.Zero", "TestStats");
    EXPECT_EQ(Counter.Get(), 0);
    EXPECT_EQ(Counter.GetPeak(), 0);
}

TEST(StatCounter, AddIncrementDecrement) {
    FStatCounter Counter("Test.Arithmetic", "TestStats");
    Counter.Add(10);
    Counter.Increment();
    Counter.Increment();
    Counter.Decrement();
    EXPECT_EQ(Counter.Get(), 11);
    Counter.Add(-11);
    EXPECT_EQ(Counter.Get(), 0);
}

TEST(StatCounter, SetReplacesValue) {
    FStatCounter Counter("Test.Set", "TestStats");
    Counter.Add(5);
    Counter.Set(100);
    EXPECT_EQ(Counter.Get(), 100);
    Counter.Set(-7);
    EXPECT_EQ(Counter.Get(), -7);
}

TEST(StatCounter, PeakTracksHighestValue) {
    FStatCounter Counter("Test.Peak", "TestStats");
    Counter.Add(3);
    Counter.Add(9);
    Counter.Add(-8);
    EXPECT_EQ(Counter.Get(), 4);
    EXPECT_EQ(Counter.GetPeak(), 12);
}

TEST(StatCounter, SetRaisesPeak) {
    FStatCounter Counter("Test.SetPeak", "TestStats");
    Counter.Set(50);
    Counter.Set(10);
    EXPECT_EQ(Counter.GetPeak(), 50);
}

TEST(StatCounter, NegativeValuesDoNotRaisePeakAboveZero) {
    FStatCounter Counter("Test.NegativePeak", "TestStats");
    Counter.Add(-5);
    EXPECT_EQ(Counter.Get(), -5);
    EXPECT_EQ(Counter.GetPeak(), 0);
}

TEST(StatCounter, ResetClearsValueAndPeak) {
    FStatCounter Counter("Test.Reset", "TestStats");
    Counter.Add(40);
    Counter.Reset();
    EXPECT_EQ(Counter.Get(), 0);
    EXPECT_EQ(Counter.GetPeak(), 0);
}

TEST(StatCounter, ResetPeakKeepsValue) {
    FStatCounter Counter("Test.ResetPeak", "TestStats");
    Counter.Add(40);
    Counter.Add(-30);
    Counter.ResetPeak();
    EXPECT_EQ(Counter.Get(), 10);
    EXPECT_EQ(Counter.GetPeak(), 10);
}

TEST(StatCounter, KeepsNameAndGroup) {
    FStatCounter Counter("Test.Names", "TestStats");
    EXPECT_STREQ(Counter.GetName(), "Test.Names");
    EXPECT_STREQ(Counter.GetGroup(), "TestStats");
}

TEST(StatCounter, NullNameAndGroupBecomeNone) {
    FStatCounter Counter(nullptr, nullptr);
    EXPECT_STREQ(Counter.GetName(), "None");
    EXPECT_STREQ(Counter.GetGroup(), "None");
}

TEST(StatRegistry, CounterRegistersOnConstruction) {
    const int32 Before = FStatRegistry::Count();
    {
        FStatCounter Counter("Test.Registered", "TestStats");
        EXPECT_EQ(FStatRegistry::Count(), Before + 1);
        EXPECT_TRUE(FStatRegistry::Find("Test.Registered") == &Counter);
    }
    EXPECT_EQ(FStatRegistry::Count(), Before);
}

TEST(StatRegistry, CounterUnregistersOnDestruction) {
    {
        FStatCounter Counter("Test.Temporary", "TestStats");
        EXPECT_TRUE(FStatRegistry::Find("Test.Temporary") != nullptr);
    }
    EXPECT_TRUE(FStatRegistry::Find("Test.Temporary") == nullptr);
}

TEST(StatRegistry, FindUnknownOrNullReturnsNull) {
    EXPECT_TRUE(FStatRegistry::Find("Test.DoesNotExist") == nullptr);
    EXPECT_TRUE(FStatRegistry::Find(nullptr) == nullptr);
}

TEST(StatRegistry, FindIsCaseSensitive) {
    FStatCounter Counter("Test.CaseSensitive", "TestStats");
    EXPECT_TRUE(FStatRegistry::Find("test.casesensitive") == nullptr);
    EXPECT_TRUE(FStatRegistry::Find("Test.CaseSensitive") == &Counter);
}

TEST(StatRegistry, GlobalCounterIsRegistered) {
    EXPECT_TRUE(FStatRegistry::Find("Test.GlobalCounter") == &GTestGlobalCounter);
    EXPECT_STREQ(GTestGlobalCounter.GetGroup(), "TestStatsGlobal");
}

TEST(StatRegistry, SnapshotContainsCurrentValues) {
    FStatCounter Counter("Test.SnapshotValue", "TestStats");
    Counter.Add(7);
    Counter.Add(-2);
    const TArray<FStatSnapshot> Items = FStatRegistry::Snapshot();
    const int32 Index = IndexOfName(Items, "Test.SnapshotValue");
    ASSERT_NE(Index, INDEX_NONE);
    EXPECT_EQ(Items[Index].Value, 5);
    EXPECT_EQ(Items[Index].Peak, 7);
    EXPECT_STREQ(Items[Index].Group, "TestStats");
}

TEST(StatRegistry, SnapshotIsSortedByGroupThenName) {
    FStatCounter Zed("Test.SortZed", "TestSortB");
    FStatCounter Beta("Test.SortBeta", "TestSortA");
    FStatCounter Alpha("Test.SortAlpha", "TestSortA");
    const TArray<FStatSnapshot> Items = FStatRegistry::Snapshot();
    const int32 IndexAlpha = IndexOfName(Items, "Test.SortAlpha");
    const int32 IndexBeta = IndexOfName(Items, "Test.SortBeta");
    const int32 IndexZed = IndexOfName(Items, "Test.SortZed");
    ASSERT_NE(IndexAlpha, INDEX_NONE);
    ASSERT_NE(IndexBeta, INDEX_NONE);
    ASSERT_NE(IndexZed, INDEX_NONE);
    EXPECT_LT(IndexAlpha, IndexBeta);
    EXPECT_LT(IndexBeta, IndexZed);
}

TEST(StatRegistry, ResetAllByGroupLeavesOtherGroupsAlone) {
    FStatCounter InGroup("Test.ResetIn", "TestResetGroup");
    FStatCounter OutOfGroup("Test.ResetOut", "TestOtherGroup");
    InGroup.Add(5);
    OutOfGroup.Add(6);
    FStatRegistry::ResetAll("TestResetGroup");
    EXPECT_EQ(InGroup.Get(), 0);
    EXPECT_EQ(OutOfGroup.Get(), 6);
}

TEST(StatRegistry, LogWritesOneLinePerCounter) {
    FStatCounter Counter("Test.Logged", "TestStats");
    const int32 Total = FStatRegistry::Count();
    const FLogSink Previous = SetLogSink(&CountingSink);
    GLoggedLines = 0;
    FStatRegistry::Log();
    SetLogSink(Previous);
    EXPECT_EQ(GLoggedLines, Total);
}

TEST(StatCounter, ConcurrentAddsAreNotLost) {
    FStatCounter Counter("Test.Concurrent", "TestStats");
    constexpr int ThreadCount = 8;
    constexpr int AddsPerThread = 10000;
    std::vector<std::thread> Threads;
    for (int Index = 0; Index < ThreadCount; ++Index) {
        Threads.emplace_back([&Counter] {
            for (int Step = 0; Step < AddsPerThread; ++Step) {
                Counter.Increment();
            }
        });
    }
    for (std::thread& Thread : Threads) {
        Thread.join();
    }
    EXPECT_EQ(Counter.Get(), static_cast<int64>(ThreadCount) * AddsPerThread);
    EXPECT_EQ(Counter.GetPeak(), Counter.Get());
}

TEST(StatRegistry, ConcurrentRegistrationIsSafe) {
    const int32 Before = FStatRegistry::Count();
    constexpr int ThreadCount = 8;
    std::vector<std::thread> Threads;
    for (int Index = 0; Index < ThreadCount; ++Index) {
        Threads.emplace_back([] {
            for (int Step = 0; Step < 200; ++Step) {
                FStatCounter Counter("Test.ThreadLocal", "TestStats");
                Counter.Increment();
            }
        });
    }
    for (std::thread& Thread : Threads) {
        Thread.join();
    }
    EXPECT_EQ(FStatRegistry::Count(), Before);
}

TEST(ScopedStatTimer, AddsElapsedMicroseconds) {
    FStatCounter Counter("Test.Timer", "TestStats");
    {
        FScopedStatTimer Timer(Counter);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    EXPECT_GE(Counter.Get(), 15000);
    EXPECT_LT(Counter.Get(), 5000000);
}

TEST(ScopedStatTimer, MacroTimesTheScope) {
    FStatCounter Counter("Test.TimerMacro", "TestStats");
    {
        SCOPE_STAT_TIMER(Counter);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    EXPECT_GE(Counter.Get(), 5000);
}

TEST(ScopedStatTimer, TwoScopesAccumulate) {
    FStatCounter Counter("Test.TimerTwice", "TestStats");
    for (int Index = 0; Index < 2; ++Index) {
        SCOPE_STAT_TIMER(Counter);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    EXPECT_GE(Counter.Get(), 15000);
}
