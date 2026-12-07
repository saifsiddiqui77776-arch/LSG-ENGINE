#include <gtest/gtest.h>

#include "Containers/Array.h"
#include "TimerManager.h"

TEST(Timer, HandleDefaultsInvalid) {
    FTimerHandle H;
    EXPECT_FALSE(H.IsValid());
    H.Id = 5;
    EXPECT_TRUE(H.IsValid());
    H.Invalidate();
    EXPECT_FALSE(H.IsValid());
    EXPECT_EQ(FTimerHandle(), H);
}

TEST(Timer, OneShotFiresOnceAtItsTime) {
    FTimerManager Manager;
    int32 Count = 0;
    FTimerHandle H = Manager.SetTimerLambda([&Count]() { ++Count; }, 1.0);
    ASSERT_TRUE(H.IsValid());
    EXPECT_TRUE(Manager.IsTimerActive(H));
    Manager.Tick(0.5);
    EXPECT_EQ(Count, 0);
    Manager.Tick(0.4);
    EXPECT_EQ(Count, 0);
    Manager.Tick(0.1);
    EXPECT_EQ(Count, 1);
    Manager.Tick(10.0);
    EXPECT_EQ(Count, 1);
    EXPECT_FALSE(Manager.TimerExists(H));
    EXPECT_EQ(Manager.GetNumTimers(), 0);
}

TEST(Timer, BoundDelegateOverload) {
    FTimerManager Manager;
    int32 Count = 0;
    FTimerDelegate Delegate;
    Delegate.BindLambda([&Count]() { ++Count; });
    Manager.SetTimer(Delegate, 0.5);
    Manager.Tick(0.5);
    EXPECT_EQ(Count, 1);
}

TEST(Timer, LoopFiresEveryPeriod) {
    FTimerManager Manager;
    int32 Count = 0;
    FTimerHandle H = Manager.SetTimerLambda([&Count]() { ++Count; }, 0.25, true);
    for (int32 Step = 1; Step <= 8; ++Step) {
        Manager.Tick(0.25);
        EXPECT_EQ(Count, Step);
    }
    EXPECT_TRUE(Manager.TimerExists(H));
}

TEST(Timer, LoopKeepsRhythmWithUnevenTicks) {
    FTimerManager Manager;
    int32 Count = 0;
    Manager.SetTimerLambda([&Count]() { ++Count; }, 1.0, true);
    // Total 10 seconds in odd slices: exactly 10 calls, no drift.
    const double Slices[] = {0.3, 1.1, 0.9, 2.2, 0.5, 1.6, 0.4, 1.0, 1.0, 1.0};
    double Sum = 0.0;
    for (double Slice : Slices) {
        Manager.Tick(Slice);
        Sum += Slice;
    }
    EXPECT_DOUBLE_EQ(Sum, 10.0);
    EXPECT_EQ(Count, 10);
}

TEST(Timer, LargeDeltaFiresLoopSeveralTimes) {
    FTimerManager Manager;
    int32 Count = 0;
    Manager.SetTimerLambda([&Count]() { ++Count; }, 1.0, true);
    Manager.Tick(3.5);
    EXPECT_EQ(Count, 3);
    Manager.Tick(0.5);
    EXPECT_EQ(Count, 4);
}

TEST(Timer, FirstDelayDiffersFromRate) {
    FTimerManager Manager;
    TArray<double> Times;
    Manager.SetTimerLambda([&Times, &Manager]() { Times.Add(Manager.GetTimeSeconds()); }, 1.0, true, 0.5);
    for (int32 I = 0; I < 5; ++I) {
        Manager.Tick(0.5);
    }
    ASSERT_EQ(Times.Num(), 3);  // 2.5 s of ticks: due at 0.5, then every 1.0 s: 1.5 and 2.5
    EXPECT_DOUBLE_EQ(Times[0], 0.5);
    EXPECT_DOUBLE_EQ(Times[1], 1.5);
    EXPECT_DOUBLE_EQ(Times[2], 2.5);
}

TEST(Timer, ZeroFirstDelayFiresOnNextTick) {
    FTimerManager Manager;
    int32 Count = 0;
    Manager.SetTimerLambda([&Count]() { ++Count; }, 5.0, false, 0.0);
    Manager.Tick(0.0);
    EXPECT_EQ(Count, 1);
}

TEST(Timer, InvalidArgumentsGiveInvalidHandle) {
    FTimerManager Manager;
    EXPECT_FALSE(Manager.SetTimer(FTimerDelegate(), 1.0).IsValid());          // unbound
    EXPECT_FALSE(Manager.SetTimerLambda([]() {}, 0.0).IsValid());             // zero rate
    EXPECT_FALSE(Manager.SetTimerLambda([]() {}, -1.0).IsValid());            // negative rate
    EXPECT_EQ(Manager.GetNumTimers(), 0);
}

TEST(Timer, FiresInOrderOfDueTimeThenCreation) {
    FTimerManager Manager;
    TArray<int32> Order;
    Manager.SetTimerLambda([&Order]() { Order.Add(3); }, 3.0);
    Manager.SetTimerLambda([&Order]() { Order.Add(1); }, 1.0);
    Manager.SetTimerLambda([&Order]() { Order.Add(21); }, 2.0);
    Manager.SetTimerLambda([&Order]() { Order.Add(22); }, 2.0);  // same time, created later
    Manager.Tick(10.0);
    ASSERT_EQ(Order.Num(), 4);
    EXPECT_EQ(Order[0], 1);
    EXPECT_EQ(Order[1], 21);
    EXPECT_EQ(Order[2], 22);
    EXPECT_EQ(Order[3], 3);
}

TEST(Timer, LoopsInterleaveByDueTime) {
    FTimerManager Manager;
    TArray<int32> Order;
    Manager.SetTimerLambda([&Order]() { Order.Add(2); }, 2.0, true);
    Manager.SetTimerLambda([&Order]() { Order.Add(3); }, 3.0, true);
    Manager.Tick(6.0);  // due: 2, 3, 4, 6, 6
    ASSERT_EQ(Order.Num(), 5);
    EXPECT_EQ(Order[0], 2);
    EXPECT_EQ(Order[1], 3);
    EXPECT_EQ(Order[2], 2);
    EXPECT_EQ(Order[3], 2);  // the 2 s timer is due at 6.0 and was created first
    EXPECT_EQ(Order[4], 3);
}

TEST(Timer, ClearBeforeItFires) {
    FTimerManager Manager;
    int32 Count = 0;
    FTimerHandle H = Manager.SetTimerLambda([&Count]() { ++Count; }, 1.0);
    Manager.ClearTimer(H);
    EXPECT_FALSE(H.IsValid());
    Manager.Tick(5.0);
    EXPECT_EQ(Count, 0);
}

TEST(Timer, ClearWithInvalidOrFinishedHandleIsSafe) {
    FTimerManager Manager;
    FTimerHandle Invalid;
    Manager.ClearTimer(Invalid);
    int32 Count = 0;
    FTimerHandle H = Manager.SetTimerLambda([&Count]() { ++Count; }, 1.0);
    Manager.Tick(1.0);
    Manager.ClearTimer(H);  // already finished
    EXPECT_EQ(Count, 1);
}

TEST(Timer, ClearAll) {
    FTimerManager Manager;
    int32 Count = 0;
    Manager.SetTimerLambda([&Count]() { ++Count; }, 1.0);
    Manager.SetTimerLambda([&Count]() { ++Count; }, 1.0, true);
    EXPECT_EQ(Manager.GetNumTimers(), 2);
    Manager.ClearAllTimers();
    EXPECT_EQ(Manager.GetNumTimers(), 0);
    Manager.Tick(5.0);
    EXPECT_EQ(Count, 0);
}

TEST(Timer, LoopCanClearItselfFromItsCallback) {
    FTimerManager Manager;
    int32 Count = 0;
    FTimerHandle H;
    H = Manager.SetTimerLambda(
        [&]() {
            if (++Count == 3) {
                Manager.ClearTimer(H);
            }
        },
        1.0, true);
    Manager.Tick(10.0);
    EXPECT_EQ(Count, 3);
    EXPECT_FALSE(Manager.TimerExists(H));
}

TEST(Timer, CallbackCanClearAnotherTimer) {
    FTimerManager Manager;
    int32 SecondCount = 0;
    FTimerHandle Second = Manager.SetTimerLambda([&SecondCount]() { ++SecondCount; }, 2.0);
    Manager.SetTimerLambda([&Manager, &Second]() { Manager.ClearTimer(Second); }, 1.0);
    Manager.Tick(5.0);
    EXPECT_EQ(SecondCount, 0);
}

TEST(Timer, CallbackCanAddTimers) {
    FTimerManager Manager;
    int32 Inner = 0;
    Manager.SetTimerLambda(
        [&]() { Manager.SetTimerLambda([&Inner]() { ++Inner; }, 1.0); }, 1.0);
    Manager.Tick(1.0);
    EXPECT_EQ(Inner, 0);
    EXPECT_EQ(Manager.GetNumTimers(), 1);
    Manager.Tick(1.0);
    EXPECT_EQ(Inner, 1);
}

TEST(Timer, TimerWithDueTimeAlreadyReachedRunsInSameTick) {
    FTimerManager Manager;
    int32 Inner = 0;
    Manager.SetTimerLambda(
        [&]() { Manager.SetTimerLambda([&Inner]() { ++Inner; }, 1.0, false, 0.0); }, 1.0);
    Manager.Tick(1.0);
    EXPECT_EQ(Inner, 1);
}

TEST(Timer, PauseAndUnPause) {
    FTimerManager Manager;
    int32 Count = 0;
    FTimerHandle H = Manager.SetTimerLambda([&Count]() { ++Count; }, 2.0);
    Manager.Tick(1.0);
    Manager.PauseTimer(H);
    EXPECT_TRUE(Manager.IsTimerPaused(H));
    EXPECT_FALSE(Manager.IsTimerActive(H));
    EXPECT_TRUE(Manager.TimerExists(H));
    EXPECT_DOUBLE_EQ(Manager.GetTimerRemaining(H), 1.0);
    Manager.Tick(100.0);
    EXPECT_EQ(Count, 0);
    EXPECT_DOUBLE_EQ(Manager.GetTimerRemaining(H), 1.0);
    Manager.UnPauseTimer(H);
    EXPECT_TRUE(Manager.IsTimerActive(H));
    Manager.Tick(0.9);
    EXPECT_EQ(Count, 0);
    Manager.Tick(0.1);
    EXPECT_EQ(Count, 1);
}

TEST(Timer, PausingTwiceKeepsTheSameRemainder) {
    FTimerManager Manager;
    FTimerHandle H = Manager.SetTimerLambda([]() {}, 4.0);
    Manager.Tick(1.0);
    Manager.PauseTimer(H);
    Manager.Tick(2.0);
    Manager.PauseTimer(H);
    EXPECT_DOUBLE_EQ(Manager.GetTimerRemaining(H), 3.0);
}

TEST(Timer, RemainingAndRate) {
    FTimerManager Manager;
    FTimerHandle H = Manager.SetTimerLambda([]() {}, 3.0, true);
    EXPECT_DOUBLE_EQ(Manager.GetTimerRate(H), 3.0);
    EXPECT_DOUBLE_EQ(Manager.GetTimerRemaining(H), 3.0);
    Manager.Tick(1.0);
    EXPECT_DOUBLE_EQ(Manager.GetTimerRemaining(H), 2.0);
    Manager.Tick(2.0);  // fires and restarts
    EXPECT_DOUBLE_EQ(Manager.GetTimerRemaining(H), 3.0);
    EXPECT_DOUBLE_EQ(Manager.GetTimerRemaining(FTimerHandle()), -1.0);
    EXPECT_DOUBLE_EQ(Manager.GetTimerRate(FTimerHandle()), -1.0);
}

TEST(Timer, TimeAccumulatesAndIgnoresNegativeDelta) {
    FTimerManager Manager;
    EXPECT_DOUBLE_EQ(Manager.GetTimeSeconds(), 0.0);
    Manager.Tick(1.5);
    Manager.Tick(-3.0);
    Manager.Tick(0.5);
    EXPECT_DOUBLE_EQ(Manager.GetTimeSeconds(), 2.0);
}

TEST(Timer, HugeDeltaWithTinyRateCannotFreeze) {
    FTimerManager Manager;
    int32 Count = 0;
    Manager.SetTimerLambda([&Count]() { ++Count; }, 0.000001, true);
    Manager.Tick(1.0);  // would be a million calls
    EXPECT_EQ(Count, FTimerManager::MaxFiresPerTick);
    Manager.Tick(0.0);  // the backlog continues next tick, still capped
    EXPECT_EQ(Count, 2 * FTimerManager::MaxFiresPerTick);
}

TEST(Timer, ManyTimersAllFire) {
    FTimerManager Manager;
    int32 Count = 0;
    for (int32 I = 1; I <= 200; ++I) {
        Manager.SetTimerLambda([&Count]() { ++Count; }, 0.01 * I);
    }
    EXPECT_EQ(Manager.GetNumTimers(), 200);
    Manager.Tick(2.5);
    EXPECT_EQ(Count, 200);
    EXPECT_EQ(Manager.GetNumTimers(), 0);
}
