#pragma once

#include "Assert.h"
#include "Containers/LString.h"
#include "CoreTypes.h"
#include "Math/MathUtils.h"
#include "Templates/TypeHash.h"

/**
 * 3D vector of floats. Axes: X forward, Y right, Z up (centimeters).
 * Cross() uses the standard component formula, so X cross Y = Z numerically.
 */
struct FVector {
    float X = 0.0f;
    float Y = 0.0f;
    float Z = 0.0f;

    static const FVector ZeroVector;
    static const FVector OneVector;
    static const FVector ForwardVector;  // +X
    static const FVector RightVector;    // +Y
    static const FVector UpVector;       // +Z

    constexpr FVector() = default;
    constexpr explicit FVector(float InScalar) : X(InScalar), Y(InScalar), Z(InScalar) {}
    constexpr FVector(float InX, float InY, float InZ) : X(InX), Y(InY), Z(InZ) {}

    constexpr FVector operator+(const FVector& V) const { return {X + V.X, Y + V.Y, Z + V.Z}; }
    constexpr FVector operator-(const FVector& V) const { return {X - V.X, Y - V.Y, Z - V.Z}; }
    constexpr FVector operator*(const FVector& V) const { return {X * V.X, Y * V.Y, Z * V.Z}; }
    constexpr FVector operator*(float Scale) const { return {X * Scale, Y * Scale, Z * Scale}; }
    constexpr FVector operator-() const { return {-X, -Y, -Z}; }

    /** Divides by Scale (multiplies by 1/Scale). Scale must not be 0. */
    constexpr FVector operator/(float Scale) const {
        const float Inv = 1.0f / Scale;
        return {X * Inv, Y * Inv, Z * Inv};
    }

    FVector& operator+=(const FVector& V) {
        X += V.X;
        Y += V.Y;
        Z += V.Z;
        return *this;
    }
    FVector& operator-=(const FVector& V) {
        X -= V.X;
        Y -= V.Y;
        Z -= V.Z;
        return *this;
    }
    FVector& operator*=(float Scale) {
        X *= Scale;
        Y *= Scale;
        Z *= Scale;
        return *this;
    }
    FVector& operator/=(float Scale) {
        *this = *this / Scale;
        return *this;
    }

    friend constexpr FVector operator*(float Scale, const FVector& V) { return V * Scale; }

    friend constexpr bool operator==(const FVector& A, const FVector& B) {
        return A.X == B.X && A.Y == B.Y && A.Z == B.Z;
    }
    friend constexpr bool operator!=(const FVector& A, const FVector& B) { return !(A == B); }

    /** Component access: 0 = X, 1 = Y, 2 = Z. */
    float& operator[](int32 Index) {
        check(Index >= 0 && Index < 3);
        return Index == 0 ? X : (Index == 1 ? Y : Z);
    }
    const float& operator[](int32 Index) const {
        check(Index >= 0 && Index < 3);
        return Index == 0 ? X : (Index == 1 ? Y : Z);
    }

    static constexpr float DotProduct(const FVector& A, const FVector& B) {
        return A.X * B.X + A.Y * B.Y + A.Z * B.Z;
    }
    static constexpr FVector CrossProduct(const FVector& A, const FVector& B) {
        return {A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X};
    }

    constexpr float Dot(const FVector& V) const { return DotProduct(*this, V); }
    constexpr FVector Cross(const FVector& V) const { return CrossProduct(*this, V); }

    constexpr float SizeSquared() const { return X * X + Y * Y + Z * Z; }
    float Size() const { return FMath::Sqrt(SizeSquared()); }
    constexpr float SizeSquared2D() const { return X * X + Y * Y; }
    float Size2D() const { return FMath::Sqrt(SizeSquared2D()); }

    static constexpr float DistSquared(const FVector& A, const FVector& B) {
        return (A - B).SizeSquared();
    }
    static float Dist(const FVector& A, const FVector& B) { return (A - B).Size(); }

    constexpr bool IsZero() const { return X == 0.0f && Y == 0.0f && Z == 0.0f; }

    constexpr bool IsNearlyZero(float Tolerance = FMath::KINDA_SMALL_NUMBER) const {
        return FMath::Abs(X) <= Tolerance && FMath::Abs(Y) <= Tolerance &&
               FMath::Abs(Z) <= Tolerance;
    }

    constexpr bool Equals(const FVector& V, float Tolerance = FMath::KINDA_SMALL_NUMBER) const {
        return FMath::Abs(X - V.X) <= Tolerance && FMath::Abs(Y - V.Y) <= Tolerance &&
               FMath::Abs(Z - V.Z) <= Tolerance;
    }

    /** True when the length is 1 within Tolerance (compares squared length). */
    constexpr bool IsNormalized(float Tolerance = 0.01f) const {
        return FMath::Abs(1.0f - SizeSquared()) < Tolerance;
    }

    /** Normalizes in place. Returns false and leaves the vector untouched if too short. */
    bool Normalize(float Tolerance = FMath::SMALL_NUMBER) {
        const float Sq = SizeSquared();
        if (Sq <= Tolerance) {
            return false;
        }
        *this *= FMath::InvSqrt(Sq);
        return true;
    }

    /** Unit-length copy, or the zero vector if the length is too small. */
    FVector GetSafeNormal(float Tolerance = FMath::SMALL_NUMBER) const {
        const float Sq = SizeSquared();
        if (Sq <= Tolerance) {
            return FVector();
        }
        return *this * FMath::InvSqrt(Sq);
    }

    constexpr FVector GetAbs() const { return {FMath::Abs(X), FMath::Abs(Y), FMath::Abs(Z)}; }
    constexpr float GetMin() const { return FMath::Min(FMath::Min(X, Y), Z); }
    constexpr float GetMax() const { return FMath::Max(FMath::Max(X, Y), Z); }

    static constexpr FVector Lerp(const FVector& A, const FVector& B, float Alpha) {
        return A + (B - A) * Alpha;
    }

    LString ToString() const { return LString::Printf("X=%.3f Y=%.3f Z=%.3f", X, Y, Z); }
};

inline const FVector FVector::ZeroVector(0.0f, 0.0f, 0.0f);
inline const FVector FVector::OneVector(1.0f, 1.0f, 1.0f);
inline const FVector FVector::ForwardVector(1.0f, 0.0f, 0.0f);
inline const FVector FVector::RightVector(0.0f, 1.0f, 0.0f);
inline const FVector FVector::UpVector(0.0f, 0.0f, 1.0f);

inline uint32 GetTypeHash(const FVector& V) {
    return HashCombine(HashCombine(GetTypeHash(V.X), GetTypeHash(V.Y)), GetTypeHash(V.Z));
}
