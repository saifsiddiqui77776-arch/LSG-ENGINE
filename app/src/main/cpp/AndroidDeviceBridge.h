#pragma once

#include <android/looper.h>

#include <vector>

#include "DeviceInput.h"

/** Bounded UI-thread to game-thread queue. Overflow invalidates held input. */
struct FAndroidDeviceBatch {
    std::vector<FDeviceEvent> Events;
    bool bOverflow = false;
};
FAndroidDeviceBatch DrainAndroidDeviceEvents();
/** Retains the looper while callbacks can wake the paused native loop. */
void SetAndroidDeviceLooper(ALooper* Looper);
