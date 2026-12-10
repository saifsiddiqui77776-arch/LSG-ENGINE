#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

inline constexpr std::size_t MaxTouchPoints = 16;

enum class ETouchPhase { Down, Move, Up, Cancel };
enum class ETouchTool { Unknown, Finger, Stylus, Eraser };

/** Raw sample. X/Y are surface pixels; pressure is unmodified (may exceed 1).
 * Tilt/orientation are radians, zero when unsupported by the input device. */
struct FTouchPoint {
    int Id = -1;
    float X = 0;
    float Y = 0;
    float Pressure = 0;
    float Tilt = 0;
    float Orientation = 0;
    ETouchTool Tool = ETouchTool::Unknown;
};

/** Complete pointer snapshot, including the lifted pointer for Up.
 * Time is Android monotonic event time in seconds; ChangedId identifies Down/Up.
 * Historical move samples are separate frames. All APIs are game-thread-only. */
struct FTouchFrame {
    ETouchPhase Phase = ETouchPhase::Move;
    int ChangedId = -1;
    double Time = 0;
    std::size_t Count = 0;
    std::array<FTouchPoint, MaxTouchPoints> Points{};
};
