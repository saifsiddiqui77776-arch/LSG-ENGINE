#pragma once

#include "CoreTypes.h"
#include "Math/MathUtils.h"
#include "Math/Simd.h"
#include "Math/Vector.h"
#include "Templates/TypeHash.h"

/**
 * 4D vector (homogeneous coordinates, RGBA-like data). Add, Sub, scalar multiply and Dot
 * use NEON on arm64 and plain C++ elsewhere; both paths give the same results (within
 * normal float rounding).
 */
struct FVector4 {
    float X = 0.0f;
    float Y = 0.0f;
    float Z = 0.0f;
    float W = 0.0f;

    constexpr FVector4() = default;
    constexpr FVector4(float InX, float InY, float InZ, float InW)
        : X(InX), Y(InY), Z(InZ), W(InW) {}
    constexpr explicit FVector4(const FVector& V, float InW = 1.0f)
        : X(V.X), Y(V.Y), Z(V.Z), W(InW) {}

    FVector ToVector3() const { return FVector(X, Y, Z); }

    FVector4 operator+(const FVector4& V) const {
#if LSG_MATH_NEON
        FVector4 R;
        vst1q_f32(&R.X, vaddq_f32(vld1q_f32(&X), vld1q_f32(&V.X)));
        return R;
#else
        return {X + V.X, Y + V.Y, Z + V.Z, W + V.W};
#endif
    }

    FVector4 operator-(const FVector4& V) const {
#if LSG_MATH_NEON
        FVector4 R;
        vst1q_f32(&R.X, vsubq_f32(vld1q_f32(&X), vld1q_f32(&V.X)));
        return R;
#else
        return {X - V.X, Y - V.Y, Z - V.Z, W - V.W};
#endif
    }

    FVector4 operator*(float Scale) const {
#if LSG_MATH_NEON
        FVector4 R;
        vst1q_f32(&R.X, vmulq_n_f32(vld1q_f32(&X), Scale));
        return R;
#else
        return {X * Scale, Y * Scale, Z * Scale, W * Scale};
#endif
    }

    friend FVector4 operator*(float Scale, const FVector4& V) { return V * Scale; }

    friend constexpr bool operator==(const FVector4& A, const FVector4& B) {
        return A.X == B.X && A.Y == B.Y && A.Z == B.Z && A.W == B.W;
    }
    friend constexpr bool operator!=(const FVector4& A, const FVector4& B) { return !(A == B); }

    /** 4-component dot product. */
    float Dot(const FVector4& V) const {
#if LSG_MATH_NEON
        return vaddvq_f32(vmulq_f32(vld1q_f32(&X), vld1q_f32(&V.X)));
#else
        return X * V.X + Y * V.Y + Z * V.Z + W * V.W;
#endif
    }

    bool Equals(const FVector4& V, float Tolerance = FMath::KINDA_SMALL_NUMBER) const {
        return FMath::Abs(X - V.X) <= Tolerance && FMath::Abs(Y - V.Y) <= Tolerance &&
               FMath::Abs(Z - V.Z) <= Tolerance && FMath::Abs(W - V.W) <= Tolerance;
    }
};

static_assert(sizeof(FVector4) == 4 * sizeof(float), "FVector4 must be tightly packed for SIMD");

inline uint32 GetTypeHash(const FVector4& V) {
    return HashCombine(HashCombine(GetTypeHash(V.X), GetTypeHash(V.Y)),
                       HashCombine(GetTypeHash(V.Z), GetTypeHash(V.W)));
}
