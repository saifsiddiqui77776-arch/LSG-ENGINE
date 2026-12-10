#pragma once

#include <game-activity/native_app_glue/android_native_app_glue.h>

#include <array>
#include <cstdint>

#include "DeviceInput.h"
#include "GestureRecognizer.h"
#include "InputDebugOverlay.h"
#include "PlatformWindow.h"

/** Android adapter and temporary debug state; all methods run on game thread. */
struct FAndroidInput {
    FAndroidInput();
    FInputMapper Mapping;
    std::uint64_t PlatformEventCount = 0;
    int EditorBottom = 0;
    std::array<std::array<char, 160>, 4> DeviceHistory{};
    int MemoryLevel = 0;
    int ThermalLevel = -1;
    void ProcessDevice(const FDeviceEvent& Event);
    FGestureRecognizer Gestures;
    FTouchFrame Raw;
    FTouchFrame ActiveTouches;
    std::uint64_t RawCount = 0;
    std::uint64_t GestureCount = 0;
    std::uint64_t PacketCount = 0;
    std::uint64_t StaleCount = 0;
    double LastCancelTime = 0;
    std::array<std::array<char, 120>, 8> History{};

    static double Now();
    static void EnableAxes();
    void Process(const GameActivityMotionEvent& Event, const FPlatformWindow& Window);
    void Tick();
    void Cancel(double Time = Now());
    void Record(const FGestureEvents& Events);
    void Draw(const FPlatformWindow& Window, int Fps, FInputDebugOverlay& Overlay) const;
};
