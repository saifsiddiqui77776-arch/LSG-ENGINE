#include <gtest/gtest.h>

#include <cmath>
#include <limits>

#include "AndroidMotionTime.h"
#include "GestureRecognizer.h"
#include "PlatformWindow.h"

namespace {
FTouchFrame Frame(ETouchPhase Phase, double Time, std::initializer_list<FTouchPoint> Points,
                  int ChangedId = 1) {
    FTouchFrame F;
    F.Phase = Phase;
    F.Time = Time;
    F.ChangedId = ChangedId;
    F.Count = Points.size();
    std::copy(Points.begin(), Points.end(), F.Points.begin());
    return F;
}
const FGestureEvent* Find(const FGestureEvents& Events, EGestureType Type, EGesturePhase Phase) {
    for (std::size_t I = 0; I < Events.Count; ++I)
        if (Events.Items[I].Type == Type && Events.Items[I].Phase == Phase) return &Events.Items[I];
    return nullptr;
}
void StartPair(FGestureRecognizer& G) {
    G.Process(Frame(ETouchPhase::Down, 1, {{1, 0, 0}}));
    G.Process(Frame(ETouchPhase::Down, 1.01, {{1, 0, 0}, {7, 100, 0}}, 7));
}
}  // namespace

TEST(PlatformWindowTests, MetricsClampInsetsAndUseDp) {
    FPlatformWindow W;
    W.SetMetrics(1200, 600, 3, {30, -1, 3000, 20});
    EXPECT_FLOAT_EQ(W.PixelsToDp(120), 40);
    EXPECT_EQ(W.SafeArea.Top, 0);
    EXPECT_EQ(W.SafeArea.Right, 1170);
    EXPECT_EQ(W.SafeArea.Bottom, 20);
    W.SetMetrics(-1, -1, std::numeric_limits<float>::quiet_NaN(), {});
    EXPECT_EQ(W.Width, 0);
    EXPECT_FLOAT_EQ(W.Density, 1);
}
TEST(PlatformWindowTests, SurfaceGenerationAndLifecycle) {
    FPlatformWindow W;
    int BorrowedWindow = 0;
    W.Attach(&BorrowedWindow);
    W.SetMetrics(800, 600, 1, {});
    EXPECT_FALSE(W.CanRender());
    W.bFocused = W.bResumed = true;
    EXPECT_TRUE(W.CanRender());
    W.Detach();
    EXPECT_FALSE(W.CanRender());
    EXPECT_EQ(W.NativeHandle, nullptr);
    W.Attach(&BorrowedWindow);
    EXPECT_EQ(W.SurfaceGeneration, 2u);
}
TEST(GestureTests, TapAndDoubleTapAreImmediateAndTripleStartsAnotherTap) {
    FGestureRecognizer G;
    G.Process(Frame(ETouchPhase::Down, 1, {{1, 30, 30}}));
    EXPECT_NE(Find(G.Process(Frame(ETouchPhase::Up, 1.1, {{1, 30, 30}})), EGestureType::Tap,
                   EGesturePhase::End),
              nullptr);
    G.Process(Frame(ETouchPhase::Down, 1.2, {{4, 31, 30}}, 4));
    EXPECT_NE(Find(G.Process(Frame(ETouchPhase::Up, 1.3, {{4, 31, 30}}, 4)),
                   EGestureType::DoubleTap, EGesturePhase::End),
              nullptr);
    G.Process(Frame(ETouchPhase::Down, 1.4, {{1, 30, 30}}));
    EXPECT_NE(Find(G.Process(Frame(ETouchPhase::Up, 1.5, {{1, 30, 30}})), EGestureType::Tap,
                   EGesturePhase::End),
              nullptr);
}
TEST(GestureTests, DistantOrLateTapDoesNotDoubleTap) {
    for (bool bDistant : {false, true}) {
        FGestureRecognizer G;
        G.Process(Frame(ETouchPhase::Down, 1, {{1, 0, 0}}));
        G.Process(Frame(ETouchPhase::Up, 1.1, {{1, 0, 0}}));
        const double T = bDistant ? 1.2 : 2;
        const float X = bDistant ? 100 : 0;
        G.Process(Frame(ETouchPhase::Down, T, {{1, X, 0}}));
        EXPECT_NE(Find(G.Process(Frame(ETouchPhase::Up, T + 0.1, {{1, X, 0}})), EGestureType::Tap,
                       EGesturePhase::End),
                  nullptr);
    }
}
TEST(GestureTests, LongPressWithoutMoveFiresOnceAndEndsWithoutTap) {
    FGestureRecognizer G;
    G.Process(Frame(ETouchPhase::Down, 1, {{1, 0, 0}}));
    EXPECT_EQ(G.Tick(1.49).Count, 0u);
    EXPECT_NE(Find(G.Tick(1.51), EGestureType::LongPress, EGesturePhase::Begin), nullptr);
    EXPECT_EQ(G.Tick(1.7).Count, 0u);
    const auto& E = G.Process(Frame(ETouchPhase::Up, 1.8, {{1, 0, 0}}));
    EXPECT_NE(Find(E, EGestureType::LongPress, EGesturePhase::End), nullptr);
    EXPECT_EQ(Find(E, EGestureType::Tap, EGesturePhase::End), nullptr);
}
TEST(GestureTests, TickDoesNotRejectQueuedEarlierInputTimestamp) {
    FGestureRecognizer G;
    G.Process(Frame(ETouchPhase::Down, 1, {{1, 0, 0}}));
    G.Tick(1.2);
    EXPECT_NE(Find(G.Process(Frame(ETouchPhase::Up, 1.19, {{1, 0, 0}})), EGestureType::Tap,
                   EGesturePhase::End),
              nullptr);
}
TEST(GestureTests, DragUsesSlopAndCumulativeDisplacement) {
    FGestureRecognizer G;
    G.Process(Frame(ETouchPhase::Down, 1, {{1, 0, 0}}));
    EXPECT_EQ(G.Process(Frame(ETouchPhase::Move, 1.1, {{1, 5, 5}})).Count, 0u);
    const auto* Begin = Find(G.Process(Frame(ETouchPhase::Move, 1.2, {{1, 20, 0}})),
                             EGestureType::Drag, EGesturePhase::Begin);
    ASSERT_NE(Begin, nullptr);
    EXPECT_FLOAT_EQ(Begin->DeltaX, 20);
    EXPECT_NE(Find(G.Process(Frame(ETouchPhase::Move, 1.3, {{1, 40, 0}})), EGestureType::Drag,
                   EGesturePhase::Update),
              nullptr);
    const auto& End = G.Process(Frame(ETouchPhase::Up, 1.4, {{1, 40, 0}}));
    EXPECT_NE(Find(End, EGestureType::Drag, EGesturePhase::End), nullptr);
    EXPECT_EQ(Find(End, EGestureType::Tap, EGesturePhase::End), nullptr);
}
TEST(GestureTests, MovingOutAndBackNeverBecomesTapOrHold) {
    FGestureRecognizer G;
    G.Process(Frame(ETouchPhase::Down, 1, {{1, 0, 0}}));
    G.Process(Frame(ETouchPhase::Move, 1.1, {{1, 20, 0}}));
    G.Process(Frame(ETouchPhase::Move, 1.2, {{1, 0, 0}}));
    EXPECT_EQ(Find(G.Tick(2), EGestureType::LongPress, EGesturePhase::Begin), nullptr);
    EXPECT_EQ(Find(G.Process(Frame(ETouchPhase::Up, 2.1, {{1, 0, 0}})), EGestureType::Tap,
                   EGesturePhase::End),
              nullptr);
}
TEST(GestureTests, PinchPreservesIdentityAcrossPointerReordering) {
    FGestureRecognizer G;
    StartPair(G);
    const auto* E = Find(G.Process(Frame(ETouchPhase::Move, 1.1, {{7, 150, 0}, {1, 0, 0}})),
                         EGestureType::Pinch, EGesturePhase::Begin);
    ASSERT_NE(E, nullptr);
    EXPECT_FLOAT_EQ(E->Scale, 1.5f);
    EXPECT_NE(Find(G.Process(Frame(ETouchPhase::Up, 1.2, {{1, 0, 0}, {7, 150, 0}}, 7)),
                   EGestureType::Pinch, EGesturePhase::End),
              nullptr);
}
TEST(GestureTests, RotateReportsRadiansAndNormalizesAcrossPi) {
    FGestureRecognizer G;
    StartPair(G);
    const auto* E = Find(G.Process(Frame(ETouchPhase::Move, 1.1, {{1, 0, 0}, {7, 0, 100}})),
                         EGestureType::Rotate, EGesturePhase::Begin);
    ASSERT_NE(E, nullptr);
    EXPECT_NEAR(E->Rotation, 1.5707963f, 0.0001f);
    FGestureRecognizer H;
    H.Process(Frame(ETouchPhase::Down, 1, {{1, 0, 0}}));
    H.Process(Frame(ETouchPhase::Down, 1.01, {{1, 0, 0}, {7, -100, 1}}, 7));
    const auto& Small = H.Process(Frame(ETouchPhase::Move, 1.1, {{1, 0, 0}, {7, -100, -1}}));
    EXPECT_EQ(Find(Small, EGestureType::Rotate, EGesturePhase::Begin), nullptr);
}
TEST(GestureTests, PinchAndRotateCanOccurTogether) {
    FGestureRecognizer G;
    StartPair(G);
    const auto& E = G.Process(Frame(ETouchPhase::Move, 1.1, {{1, 0, 0}, {7, 0, 150}}));
    EXPECT_NE(Find(E, EGestureType::Pinch, EGesturePhase::Begin), nullptr);
    EXPECT_NE(Find(E, EGestureType::Rotate, EGesturePhase::Begin), nullptr);
}
TEST(GestureTests, CoincidentPointersDoNotProduceInfiniteScale) {
    FGestureRecognizer G;
    G.Process(Frame(ETouchPhase::Down, 1, {{1, 0, 0}}));
    G.Process(Frame(ETouchPhase::Down, 1.01, {{1, 0, 0}, {7, 0, 0}}, 7));
    const auto& E = G.Process(Frame(ETouchPhase::Move, 1.1, {{1, 0, 0}, {7, 10, 0}}));
    EXPECT_EQ(Find(E, EGestureType::Pinch, EGesturePhase::Begin), nullptr);
}
TEST(GestureTests, TwoAndThreeFingerSwipeRequireCoherentMotion) {
    for (int Count : {2, 3}) {
        FGestureRecognizer G;
        StartPair(G);
        auto Move = Frame(ETouchPhase::Move, 1.2, {{1, 50, 5}, {7, 150, 5}});
        if (Count == 3) {
            G.Process(Frame(ETouchPhase::Down, 1.02, {{1, 0, 0}, {7, 100, 0}, {9, 200, 0}}, 9));
            Move.Points[2] = {9, 250, 5};
            Move.Count = 3;
        }
        const auto Type =
            Count == 2 ? EGestureType::TwoFingerSwipe : EGestureType::ThreeFingerSwipe;
        const auto* E = Find(G.Process(Move), Type, EGesturePhase::Begin);
        ASSERT_NE(E, nullptr);
        EXPECT_EQ(E->Fingers, Count);
        EXPECT_FLOAT_EQ(E->DeltaX, 50);
    }
}
TEST(GestureTests, OppositeOrStationaryFingersAreNotSwipe) {
    for (float SecondX : {100.0f, 50.0f}) {
        FGestureRecognizer G;
        StartPair(G);
        EXPECT_EQ(Find(G.Process(Frame(ETouchPhase::Move, 1.2, {{1, 100, 0}, {7, SecondX, 0}})),
                       EGestureType::TwoFingerSwipe, EGesturePhase::Begin),
                  nullptr);
    }
}
TEST(GestureTests, MultiTouchReleaseDoesNotGenerateSingleFingerGestures) {
    FGestureRecognizer G;
    StartPair(G);
    G.Process(Frame(ETouchPhase::Up, 1.1, {{1, 0, 0}, {7, 100, 0}}, 7));
    EXPECT_EQ(G.Process(Frame(ETouchPhase::Move, 1.2, {{1, 100, 0}})).Count, 0u);
    EXPECT_EQ(G.Tick(2).Count, 0u);
    EXPECT_EQ(G.Process(Frame(ETouchPhase::Up, 2.1, {{1, 100, 0}})).Count, 0u);
    G.Process(Frame(ETouchPhase::Down, 3, {{1, 0, 0}}));
    EXPECT_NE(Find(G.Process(Frame(ETouchPhase::Up, 3.1, {{1, 0, 0}})), EGestureType::Tap,
                   EGesturePhase::End),
              nullptr);
}
TEST(GestureTests, AddingFingerEndsDragAndCancelEndsAllActiveGestures) {
    FGestureRecognizer G;
    G.Process(Frame(ETouchPhase::Down, 1, {{1, 0, 0}}));
    G.Process(Frame(ETouchPhase::Move, 1.1, {{1, 20, 0}}));
    EXPECT_NE(Find(G.Process(Frame(ETouchPhase::Down, 1.2, {{1, 20, 0}, {7, 100, 0}}, 7)),
                   EGestureType::Drag, EGesturePhase::End),
              nullptr);
    G.Process(Frame(ETouchPhase::Move, 1.3, {{1, 20, 0}, {7, 20, 160}}));
    const auto& E = G.Cancel(1.4);
    EXPECT_NE(Find(E, EGestureType::Pinch, EGesturePhase::Cancel), nullptr);
    EXPECT_NE(Find(E, EGestureType::Rotate, EGesturePhase::Cancel), nullptr);
    EXPECT_EQ(G.Tick(10).Count, 0u);
    EXPECT_EQ(G.Cancel(11).Count, 0u);
}
TEST(GestureTests, CancelClearsDoubleTapHistory) {
    FGestureRecognizer G;
    G.Process(Frame(ETouchPhase::Down, 1, {{1, 0, 0}}));
    G.Process(Frame(ETouchPhase::Up, 1.1, {{1, 0, 0}}));
    G.Cancel(1.15);
    G.Process(Frame(ETouchPhase::Down, 1.2, {{1, 0, 0}}));
    EXPECT_NE(Find(G.Process(Frame(ETouchPhase::Up, 1.3, {{1, 0, 0}})), EGestureType::Tap,
                   EGesturePhase::End),
              nullptr);
}
TEST(GestureTests, InvalidSnapshotsCancelAndStaleTimestampsAreIgnored) {
    FGestureRecognizer G;
    G.Process(Frame(ETouchPhase::Down, 1, {{1, 0, 0}}));
    EXPECT_EQ(G.Process(Frame(ETouchPhase::Move, 0.5, {{1, 100, 0}})).Count, 0u);
    G.Process(Frame(ETouchPhase::Move, 1.1, {{1, 50, 0}}));
    EXPECT_NE(Find(G.Process(Frame(ETouchPhase::Move, 1.2, {{1, 0, 0}, {1, 10, 0}})),
                   EGestureType::Drag, EGesturePhase::Cancel),
              nullptr);
    G.Process(Frame(ETouchPhase::Down, 2, {{1, 0, 0}}));
    G.Process(Frame(ETouchPhase::Move, 2.1, {{1, 50, 0}}));
    EXPECT_NE(Find(G.Process(Frame(ETouchPhase::Move, 2.2,
                                   {{1, std::numeric_limits<float>::infinity(), 0}})),
                   EGestureType::Drag, EGesturePhase::Cancel),
              nullptr);
    auto Oversize = Frame(ETouchPhase::Move, 3, {{1, 0, 0}});
    Oversize.Count = MaxTouchPoints + 1;
    EXPECT_EQ(G.Process(Oversize).Count, 0u);
}
TEST(GestureTests, MissingDownCannotCreateTap) {
    FGestureRecognizer G;
    EXPECT_EQ(G.Process(Frame(ETouchPhase::Move, 1, {{1, 0, 0}})).Count, 0u);
    EXPECT_EQ(G.Process(Frame(ETouchPhase::Up, 1.1, {{1, 0, 0}})).Count, 0u);
}
TEST(GestureTests, CustomSettingsAndDensityGiveEquivalentResults) {
    for (float Density : {1.0f, 2.0f, 3.5f}) {
        FPlatformWindow W;
        W.SetMetrics(2000, 1000, Density, {});
        FGestureSettings Settings;
        Settings.Slop = 20;
        FGestureRecognizer G(Settings);
        G.Process(Frame(ETouchPhase::Down, 1, {{1, 0, 0}}));
        EXPECT_EQ(
            G.Process(Frame(ETouchPhase::Move, 1.1, {{1, W.PixelsToDp(19 * Density), 0}})).Count,
            0u);
        EXPECT_NE(
            Find(G.Process(Frame(ETouchPhase::Move, 1.2, {{1, W.PixelsToDp(21 * Density), 0}})),
                 EGestureType::Drag, EGesturePhase::Begin),
            nullptr);
    }
}
TEST(GestureTests, SixteenPointersRemainBoundedAndDoNotGenerateGestures) {
    FGestureRecognizer G;
    FTouchFrame F;
    F.Phase = ETouchPhase::Down;
    for (std::size_t I = 0; I < MaxTouchPoints; ++I) {
        F.Count = I + 1;
        F.Time = 1 + static_cast<double>(I) * 0.01;
        F.ChangedId = static_cast<int>(I);
        F.Points[I] = {static_cast<int>(I), static_cast<float>(I) * 20, 0};
        EXPECT_EQ(G.Process(F).Count, 0u);
    }
    EXPECT_EQ(G.Cancel(2).Count, 0u);
}

TEST(AndroidMotionTimeTests, CurrentMillisecondsSurviveLifecycleCutoffAndProduceTap) {
    // Realistic uptime: old 1e-9 conversion made this 0.1 s instead of 100000 s,
    // so every live event was rejected after a monotonic-clock cancellation.
    FGestureRecognizer G;
    G.Cancel(100000.0);
    const double Down = FAndroidMotionTime::CurrentSeconds(100000010);
    const double Up = FAndroidMotionTime::CurrentSeconds(100000110);
    EXPECT_NEAR(Down, 100000.010, 1e-8);
    EXPECT_GT(Down, 100000.0);
    G.Process(Frame(ETouchPhase::Down, Down, {{1, 30, 40}}));
    EXPECT_NE(Find(G.Process(Frame(ETouchPhase::Up, Up, {{1, 30, 40}})), EGestureType::Tap,
                   EGesturePhase::End),
              nullptr);
}
TEST(AndroidMotionTimeTests, HistoricalNanosecondsAndCurrentMillisecondsShareTimeline) {
    FGestureRecognizer G;
    const double Down = FAndroidMotionTime::CurrentSeconds(100000000);
    const double Historical = FAndroidMotionTime::HistoricalSeconds(100000100000000);
    const double Current = FAndroidMotionTime::CurrentSeconds(100000200);
    EXPECT_NEAR(Historical - Down, 0.1, 1e-8);
    EXPECT_NEAR(Current - Historical, 0.1, 1e-8);
    G.Process(Frame(ETouchPhase::Down, Down, {{1, 0, 0}}));
    EXPECT_NE(Find(G.Process(Frame(ETouchPhase::Move, Historical, {{1, 30, 0}})),
                   EGestureType::Drag, EGesturePhase::Begin),
              nullptr);
    EXPECT_NE(Find(G.Process(Frame(ETouchPhase::Move, Current, {{1, 60, 0}})), EGestureType::Drag,
                   EGesturePhase::Update),
              nullptr);
}
TEST(AndroidMotionTimeTests, ConvertedEventsDriveLongPressAndRejectPreCancelPackets) {
    FGestureRecognizer G;
    G.Cancel(100000.0);
    EXPECT_EQ(G.Process(Frame(ETouchPhase::Down, FAndroidMotionTime::CurrentSeconds(99999990),
                              {{1, 0, 0}}))
                  .Count,
              0u);
    EXPECT_EQ(G.Tick(100001).Count, 0u);
    G.Process(Frame(ETouchPhase::Down, FAndroidMotionTime::CurrentSeconds(100001000), {{1, 0, 0}}));
    EXPECT_EQ(G.Tick(100001.49).Count, 0u);
    EXPECT_NE(Find(G.Tick(100001.51), EGestureType::LongPress, EGesturePhase::Begin), nullptr);
}
