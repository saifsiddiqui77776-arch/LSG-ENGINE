#pragma once

#include "Containers/LString.h"
#include "CoreTypes.h"
#include "Math/MathUtils.h"
#include "Templates/TypeHash.h"

/** 2D vector of floats (UI, UVs, screen positions). */
struct FVector2D {
    float X = 0.0f;
    float Y = 0.0f;

    constexpr FVector2D() = default;
    constexpr explicit FVector2D(float InScalar) : X(InScalar), Y(InScalar) {}
    constexpr FVector2D(float InX, float InY) : X(InX), Y(InY) {}

    constexpr FVector2D operator+(const FVector2D& V) const { return {X + V.X, Y + V.Y}; }
    constexpr FVector2D operator-(const FVector2D& V) const { return {X - V.X, Y - V.Y}; }
    constexpr FVector2D operator*(const FVector2D& V) const { return {X * V.X, Y * V.Y}; }
    constexpr FVector2D operator*(float Scale) const { return {X * Scale, Y * Scale}; }
    constexpr FVector2D operator/(float Scale) const {
        const float Inv = 1.0f / Scale;
        return {X * Inv, Y * Inv};
    }
    constexpr FVector2D operator-() const { return {-X, -Y}; }

    FVector2D& operator+=(const FVector2D& V) {
        X += V.X;
        Y += V.Y;
        return *this;
    }
    FVector2D& operator-=(const FVector2D& V) {
        X -= V.X;
        Y -= V.Y;
        return *this;
    }
    FVector2D& operator*=(float Scale) {
        X *= Scale;
        Y *= Scale;
        return *this;
    }

    friend constexpr FVector2D operator*(float Scale, const FVector2D& V) { return V * Scale; }
    friend constexpr bool operator==(const FVector2D& A, const FVector2D& B) {
        return A.X == B.X && A.Y == B.Y;
    }
    friend constexpr bool operator!=(const FVector2D& A, const FVector2D& B) { return !(A == B); }

    static constexpr float DotProduct(const FVector2D& A, const FVector2D& B) {
        return A.X * B.X + A.Y * B.Y;
    }
    /** Z component of the 3D cross product (positive when B is counter-clockwise of A). */
    static constexpr float CrossProduct(const FVector2D& A, const FVector2D& B) {
        return A.X * B.Y - A.Y * B.X;
    }

    constexpr float SizeSquared() const { return X * X + Y * Y; }
    float Size() const { return FMath::Sqrt(SizeSquared()); }

    static constexpr float DistSquared(const FVector2D& A, const FVector2D& B) {
        return (A - B).SizeSquared();
    }
    static float Dist(const FVector2D& A, const FVector2D& B) { return (A - B).Size(); }

    constexpr bool IsZero() const { return X == 0.0f && Y == 0.0f; }

    constexpr bool Equals(const FVector2D& V, float Tolerance = FMath::KINDA_SMALL_NUMBER) const {
        return FMath::Abs(X - V.X) <= Tolerance && FMath::Abs(Y - V.Y) <= Tolerance;
    }

    /** Unit-length copy, or zero if the length is too small. */
    FVector2D GetSafeNormal(float Tolerance = FMath::SMALL_NUMBER) const {
        const float Sq = SizeSquared();
        if (Sq <= Tolerance) {
            return FVector2D();
        }
        return *this * FMath::InvSqrt(Sq);
    }

    static constexpr FVector2D Lerp(const FVector2D& A, const FVector2D& B, float Alpha) {
        return A + (B - A) * Alpha;
    }

    LString ToString() const { return LString::Printf("X=%.3f Y=%.3f", X, Y); }
};

inline uint32 GetTypeHash(const FVector2D& V) {
    return HashCombine(GetTypeHash(V.X), GetTypeHash(V.Y));
}
