#pragma once

#include "TouchInput.h"

enum class EGestureType {
    Tap,
    DoubleTap,
    LongPress,
    Drag,
    Pinch,
    Rotate,
    TwoFingerSwipe,
    ThreeFingerSwipe
};
enum class EGesturePhase { Begin, Update, End, Cancel };

struct FGestureEvent {
    EGestureType Type = EGestureType::Tap;
    EGesturePhase Phase = EGesturePhase::End;
    int Fingers = 1;
    float X = 0;
    float Y = 0;
    float DeltaX = 0;
    float DeltaY = 0;
    float Scale = 1;
    float Rotation = 0;
    double Time = 0;
};

/** Threshold distances are dp and times seconds. Configurable by the caller. */
struct FGestureSettings {
    float Slop = 12;
    float DoubleTapSlop = 32;
    float PinchSlop = 12;
    float RotateSlop = 0.12f;
    float SwipeDistance = 40;
    float SwipeCoherence = 0.8f;
    double TapSeconds = 0.25;
    double DoubleTapSeconds = 0.3;
    double LongPressSeconds = 0.5;
};

/** Bounded event buffer: one frame produces at most 8 events. Consume after each
 * Process/Tick/Cancel call. No allocation; recognizer consumes dp coordinates. */
struct FGestureEvents {
    std::array<FGestureEvent, 8> Items{};
    std::size_t Count = 0;
};

class FGestureRecognizer {
   public:
    explicit FGestureRecognizer(FGestureSettings Settings = {}) : Config(Settings) {}
    const FGestureEvents& Process(const FTouchFrame& Frame);
    const FGestureEvents& Tick(double Time);
    const FGestureEvents& Cancel(double Time);
    static const char* Name(EGestureType Type);
    static const char* PhaseName(EGesturePhase Phase);

   private:
    FGestureSettings Config;
    FGestureEvents Events;
    FTouchFrame Current;
    FTouchFrame Anchor;
    std::array<bool, 8> Active{};
    double LastTime = 0;
    double LastTapTime = -1;
    float LastTapX = 0;
    float LastTapY = 0;
    bool bMultiTouch = false;
    bool bMoved = false;
    bool bLongPressed = false;

    void Emit(EGestureType Type, EGesturePhase Phase, double Time, float X, float Y, float Dx = 0,
              float Dy = 0, float Scale = 1, float Rotation = 0);
    void Finish(EGesturePhase Phase, double Time);
    void Recognize(double Time);
};
