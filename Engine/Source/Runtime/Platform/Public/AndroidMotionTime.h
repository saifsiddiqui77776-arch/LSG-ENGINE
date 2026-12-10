#pragma once

#include <cstdint>

/** GameActivity 3.0.5 ABI: Java processMotionEvent passes getEventTime() in
 * milliseconds unchanged to native. historicalEventTimesNanos is separately
 * converted by GameActivityEvents.cpp. Both refer to Android uptime.
 * Keep these conversions explicit; the two fields have different units. */
struct FAndroidMotionTime {
    static double CurrentSeconds(std::int64_t EventTimeMillis) {
        return static_cast<double>(EventTimeMillis) * 1e-3;
    }
    static double HistoricalSeconds(std::int64_t HistoricalTimeNanos) {
        return static_cast<double>(HistoricalTimeNanos) * 1e-9;
    }
};
