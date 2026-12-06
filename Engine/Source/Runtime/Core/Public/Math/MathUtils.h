#pragma once

#include <cmath>

#include "CoreTypes.h"

/**
 * Scalar math helpers (Unreal-style FMath). Units: centimeters, angles in radians
 * unless the name says Degrees.
 */
struct FMath {
    static constexpr float PI = 3.14159265358979323846f;
    static constexpr float TWO_PI = 6.28318530717958647692f;
    static constexpr float HALF_PI = 1.57079632679489661923f;
    static constexpr float SMALL_NUMBER = 1.0e-8f;
    static constexpr float KINDA_SMALL_NUMBER = 1.0e-4f;

    template <typename T>
    static constexpr T Abs(T Value) {
        return Value < T(0) ? -Value : Value;
    }

    template <typename T>
    static constexpr T Min(T A, T B) {
        return B < A ? B : A;
    }

    template <typename T>
    static constexpr T Max(T A, T B) {
        return A < B ? B : A;
    }

    template <typename T>
    static constexpr T Clamp(T Value, T MinValue, T MaxValue) {
        return Value < MinValue ? MinValue : (MaxValue < Value ? MaxValue : Value);
    }

    template <typename T>
    static constexpr T Square(T Value) {
        return Value * Value;
    }

    /** -1, 0 or +1. */
    template <typename T>
    static constexpr T Sign(T Value) {
        return Value > T(0) ? T(1) : (Value < T(0) ? T(-1) : T(0));
    }

    static constexpr float Lerp(float A, float B, float Alpha) { return A + Alpha * (B - A); }

    static constexpr float DegreesToRadians(float Degrees) { return Degrees * (PI / 180.0f); }
    static constexpr float RadiansToDegrees(float Radians) { return Radians * (180.0f / PI); }

    static constexpr bool IsNearlyEqual(float A, float B, float Tolerance = KINDA_SMALL_NUMBER) {
        return Abs(A - B) <= Tolerance;
    }

    static constexpr bool IsNearlyZero(float Value, float Tolerance = KINDA_SMALL_NUMBER) {
        return Abs(Value) <= Tolerance;
    }

    /** Maps Value from [InMin, InMax] to [OutMin, OutMax], clamped to the output range. */
    static constexpr float GetMappedRangeClamped(float InMin, float InMax, float OutMin,
                                                 float OutMax, float Value) {
        const float Range = InMax - InMin;
        const float Alpha = Range == 0.0f ? 0.0f : Clamp((Value - InMin) / Range, 0.0f, 1.0f);
        return Lerp(OutMin, OutMax, Alpha);
    }

    static float Sqrt(float Value) { return std::sqrt(Value); }
    /** 1 / sqrt(Value). */
    static float InvSqrt(float Value) { return 1.0f / std::sqrt(Value); }
    static float Pow(float Base, float Exponent) { return std::pow(Base, Exponent); }
    static float Fmod(float X, float Y) { return std::fmod(X, Y); }

    static float Sin(float Value) { return std::sin(Value); }
    static float Cos(float Value) { return std::cos(Value); }
    static float Tan(float Value) { return std::tan(Value); }
    static float Asin(float Value) { return std::asin(Clamp(Value, -1.0f, 1.0f)); }
    static float Acos(float Value) { return std::acos(Clamp(Value, -1.0f, 1.0f)); }
    static float Atan2(float Y, float X) { return std::atan2(Y, X); }

    static float Floor(float Value) { return std::floor(Value); }
    static float Ceil(float Value) { return std::ceil(Value); }
    static int32 FloorToInt(float Value) { return static_cast<int32>(std::floor(Value)); }
    static int32 CeilToInt(float Value) { return static_cast<int32>(std::ceil(Value)); }
    /** Rounds half away from zero. */
    static int32 RoundToInt(float Value) { return static_cast<int32>(std::lround(Value)); }
    /** Fractional part in [0, 1), e.g. Frac(-0.25) = 0.75. */
    static float Frac(float Value) { return Value - std::floor(Value); }

    static bool IsNaN(float Value) { return std::isnan(Value); }
    static bool IsFinite(float Value) { return std::isfinite(Value); }
};
