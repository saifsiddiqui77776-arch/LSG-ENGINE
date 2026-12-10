#pragma once

#if defined(LSG_INPUT_DEVICE_TESTS)
struct FAndroidInput;
struct FPlatformWindow;
struct FGestureEvent;
struct FDeviceEvent;

// Debug-only, read-only instrumentation bridge. Producers run on the game thread;
// JNI returns a locked copy, never a pointer to live engine state.
void ResetDebugInput();
void RecordDebugGesture(const FGestureEvent& Event);
void RecordDebugDevice(const FDeviceEvent& Event);
void PublishDebugInput(const FAndroidInput& Input, const FPlatformWindow& Window, int Fps);
#endif
