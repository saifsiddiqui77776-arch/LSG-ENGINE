#pragma once

#include <vector>

#include "DeviceInput.h"

/** Bounded UI-thread to game-thread queue. Overflow invalidates held input. */
struct FAndroidDeviceBatch {
    std::vector<FDeviceEvent> Events;
    bool bOverflow = false;
};
FAndroidDeviceBatch DrainAndroidDeviceEvents();
