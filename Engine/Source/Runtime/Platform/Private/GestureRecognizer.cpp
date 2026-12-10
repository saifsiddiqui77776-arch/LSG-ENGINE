#include "GestureRecognizer.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
float Distance(float X, float Y) { return std::hypot(X, Y); }
const FTouchPoint* Find(const FTouchFrame& Frame, int Id) {
    for (std::size_t I = 0; I < Frame.Count; ++I)
        if (Frame.Points[I].Id == Id) return &Frame.Points[I];
    return nullptr;
}
FTouchPoint Center(const FTouchFrame& Frame) {
    FTouchPoint Result;
    for (std::size_t I = 0; I < Frame.Count; ++I) {
        Result.X += Frame.Points[I].X;
        Result.Y += Frame.Points[I].Y;
    }
    if (Frame.Count > 0) {
        Result.X /= static_cast<float>(Frame.Count);
        Result.Y /= static_cast<float>(Frame.Count);
    }
    return Result;
}
}  // namespace

const char* FGestureRecognizer::Name(EGestureType Type) {
    constexpr const char* Names[] = {"TAP",   "DOUBLE TAP", "LONG PRESS",     "DRAG",
                                     "PINCH", "ROTATE",     "2 FINGER SWIPE", "3 FINGER SWIPE"};
    return Names[static_cast<std::size_t>(Type)];
}
const char* FGestureRecognizer::PhaseName(EGesturePhase Phase) {
    constexpr const char* Names[] = {"BEGIN", "UPDATE", "END", "CANCEL"};
    return Names[static_cast<std::size_t>(Phase)];
}
void FGestureRecognizer::Emit(EGestureType Type, EGesturePhase Phase, double Time, float X, float Y,
                              float Dx, float Dy, float Scale, float Rotation) {
    if (Events.Count < Events.Items.size()) {
        Events.Items[Events.Count++] = {
            Type, Phase, static_cast<int>(Current.Count), X, Y, Dx, Dy, Scale, Rotation, Time};
    }
}
void FGestureRecognizer::Finish(EGesturePhase Phase, double Time) {
    const auto C = Center(Current);
    for (std::size_t I = 0; I < Active.size(); ++I) {
        if (Active[I]) Emit(static_cast<EGestureType>(I), Phase, Time, C.X, C.Y);
        Active[I] = false;
    }
}
const FGestureEvents& FGestureRecognizer::Cancel(double Time) {
    Events.Count = 0;
    Finish(EGesturePhase::Cancel, Time);
    Current = {};
    Anchor = {};
    bMultiTouch = bMoved = bLongPressed = false;
    LastTapTime = -1;
    LastTime = std::max(LastTime, Time);
    return Events;
}
void FGestureRecognizer::Recognize(double Time) {
    if (Current.Count == 0 || Current.Count != Anchor.Count) return;
    const auto C = Center(Current);
    const auto A = Center(Anchor);
    const float Dx = C.X - A.X;
    const float Dy = C.Y - A.Y;
    auto Continuous = [&](EGestureType Type, bool bThreshold, float Scale = 1.0f,
                          float Rotation = 0.0f) {
        auto& bActive = Active[static_cast<std::size_t>(Type)];
        if (!bActive && !bThreshold) return;
        const auto Phase = bActive ? EGesturePhase::Update : EGesturePhase::Begin;
        bActive = true;
        Emit(Type, Phase, Time, C.X, C.Y, Dx, Dy, Scale, Rotation);
    };
    if (Current.Count == 1) {
        if (Distance(Dx, Dy) > Config.Slop) bMoved = true;
        if (!bMultiTouch) Continuous(EGestureType::Drag, bMoved);
        if (!bMultiTouch && !bMoved && !bLongPressed &&
            Time - Anchor.Time >= Config.LongPressSeconds) {
            bLongPressed = true;
            Active[static_cast<std::size_t>(EGestureType::LongPress)] = true;
            Emit(EGestureType::LongPress, EGesturePhase::Begin, Time, C.X, C.Y);
        }
        return;
    }
    if (Current.Count == 2) {
        const auto& P = Current.Points[0];
        const auto& Q = Current.Points[1];
        const auto* Ap = Find(Anchor, P.Id);
        const auto* Aq = Find(Anchor, Q.Id);
        if (Ap == nullptr || Aq == nullptr) return;
        const float OldDistance = Distance(Aq->X - Ap->X, Aq->Y - Ap->Y);
        const float NewDistance = Distance(Q.X - P.X, Q.Y - P.Y);
        // Coincident pointers cannot define a stable scale or angle.
        if (OldDistance > 0.001f && NewDistance > 0.001f) {
            const float Angle = std::remainder(
                std::atan2(Q.Y - P.Y, Q.X - P.X) - std::atan2(Aq->Y - Ap->Y, Aq->X - Ap->X),
                2.0f * std::numbers::pi_v<float>);
            Continuous(EGestureType::Pinch, std::abs(NewDistance - OldDistance) >= Config.PinchSlop,
                       NewDistance / OldDistance);
            Continuous(EGestureType::Rotate, std::abs(Angle) >= Config.RotateSlop, 1, Angle);
        }
    }
    if (Current.Count == 2 || Current.Count == 3) {
        const float Travel = Distance(Dx, Dy);
        bool bCoherent = Travel >= Config.SwipeDistance;
        for (std::size_t I = 0; I < Current.Count && bCoherent; ++I) {
            const auto& P = Current.Points[I];
            const auto* Ap = Find(Anchor, P.Id);
            if (Ap == nullptr) {
                bCoherent = false;
                break;
            }
            const float Px = P.X - Ap->X;
            const float Py = P.Y - Ap->Y;
            const float Length = Distance(Px, Py);
            bCoherent = Length >= Config.SwipeDistance &&
                        (Px * Dx + Py * Dy) >= Config.SwipeCoherence * Length * Travel;
        }
        Continuous(
            Current.Count == 2 ? EGestureType::TwoFingerSwipe : EGestureType::ThreeFingerSwipe,
            bCoherent);
    }
}
const FGestureEvents& FGestureRecognizer::Tick(double Time) {
    Events.Count = 0;
    if (std::isfinite(Time) && Time >= LastTime) {
        // Tick only advances the hold timer; continuous gestures need new samples.
        if (Current.Count == 1 && !bMultiTouch && !bMoved && !bLongPressed) Recognize(Time);
    }
    return Events;
}
const FGestureEvents& FGestureRecognizer::Process(const FTouchFrame& Frame) {
    Events.Count = 0;
    if (!std::isfinite(Frame.Time) || Frame.Time < LastTime) return Events;
    if (Frame.Phase == ETouchPhase::Cancel) return Cancel(Frame.Time);
    if (Frame.Count == 0 || Frame.Count > MaxTouchPoints) return Cancel(Frame.Time);
    for (std::size_t I = 0; I < Frame.Count; ++I) {
        if (!std::isfinite(Frame.Points[I].X) || !std::isfinite(Frame.Points[I].Y))
            return Cancel(Frame.Time);
        for (std::size_t J = 0; J < I; ++J)
            if (Frame.Points[I].Id == Frame.Points[J].Id) return Cancel(Frame.Time);
    }
    LastTime = Frame.Time;
    if ((Frame.Phase == ETouchPhase::Down || Frame.Phase == ETouchPhase::Up) &&
        Find(Frame, Frame.ChangedId) == nullptr)
        return Cancel(Frame.Time);

    bool bSame = Frame.Count == Current.Count;
    for (std::size_t I = 0; I < Frame.Count && bSame; ++I)
        bSame = Find(Current, Frame.Points[I].Id) != nullptr;
    if (!bSame) {
        // A valid new cohort starts with a Down; a missing Down means lost input.
        if (Frame.Phase != ETouchPhase::Down) return Cancel(Frame.Time);
        Finish(EGesturePhase::End, Frame.Time);
        if (Current.Count == 0) bMultiTouch = bMoved = bLongPressed = false;
        Current = Anchor = Frame;
        if (Frame.Count > 1) {
            bMultiTouch = true;
            LastTapTime = -1;
        }
    } else {
        Current = Frame;
        Recognize(Frame.Time);
    }
    if (Frame.Phase == ETouchPhase::Up) {
        if (Current.Count == 1 && !bMultiTouch && !bMoved && !bLongPressed &&
            Frame.Time - Anchor.Time <= Config.TapSeconds) {
            const auto& P = Current.Points[0];
            const bool bDouble = LastTapTime >= 0 &&
                                 Frame.Time - LastTapTime <= Config.DoubleTapSeconds &&
                                 Distance(P.X - LastTapX, P.Y - LastTapY) <= Config.DoubleTapSlop;
            Emit(bDouble ? EGestureType::DoubleTap : EGestureType::Tap, EGesturePhase::End,
                 Frame.Time, P.X, P.Y);
            LastTapTime = bDouble ? -1 : Frame.Time;
            LastTapX = P.X;
            LastTapY = P.Y;
        } else
            LastTapTime = -1;
        Finish(EGesturePhase::End, Frame.Time);
        FTouchFrame Remaining = Frame;
        Remaining.Count = 0;
        for (std::size_t I = 0; I < Frame.Count; ++I)
            if (Frame.Points[I].Id != Frame.ChangedId)
                Remaining.Points[Remaining.Count++] = Frame.Points[I];
        Current = Anchor = Remaining;
    }
    return Events;
}
