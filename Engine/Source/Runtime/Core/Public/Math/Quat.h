#pragma once

#include "Assert.h"
#include "Containers/LString.h"
#include "CoreTypes.h"
#include "Math/MathUtils.h"
#include "Math/Vector.h"
#include "Templates/TypeHash.h"

struct FQuat;

/**
 * Euler angles in DEGREES. Pitch: positive looks up (X toward Z). Yaw: positive turns
 * X toward Y (right). Roll: right-hand rotation about X (Y toward Z).
 * Applied in the order roll, then pitch, then yaw (all about fixed world axes), i.e.
 * R = Rz(Yaw) * Ry(-Pitch) * Rx(Roll). Pitch of exactly +-90 degrees is a gimbal case.
 */
struct FRotator {
    float Pitch = 0.0f;
    float Yaw = 0.0f;
    float Roll = 0.0f;

    constexpr FRotator() = default;
    constexpr FRotator(float InPitch, float InYaw, float InRoll)
        : Pitch(InPitch), Yaw(InYaw), Roll(InRoll) {}

    friend constexpr bool operator==(const FRotator& A, const FRotator& B) {
        return A.Pitch == B.Pitch && A.Yaw == B.Yaw && A.Roll == B.Roll;
    }
    friend constexpr bool operator!=(const FRotator& A, const FRotator& B) { return !(A == B); }

    /** Wraps an angle in degrees into (-180, 180]. */
    static float NormalizeAxis(float Angle) {
        Angle = FMath::Fmod(Angle, 360.0f);
        if (Angle > 180.0f) {
            Angle -= 360.0f;
        } else if (Angle <= -180.0f) {
            Angle += 360.0f;
        }
        return Angle;
    }

    FRotator GetNormalized() const {
        return {NormalizeAxis(Pitch), NormalizeAxis(Yaw), NormalizeAxis(Roll)};
    }

    /** Compares angle by angle, treating 359 and -1 degrees as equal. */
    bool Equals(const FRotator& R, float ToleranceDegrees = 1.0e-3f) const {
        return FMath::Abs(NormalizeAxis(Pitch - R.Pitch)) <= ToleranceDegrees &&
               FMath::Abs(NormalizeAxis(Yaw - R.Yaw)) <= ToleranceDegrees &&
               FMath::Abs(NormalizeAxis(Roll - R.Roll)) <= ToleranceDegrees;
    }

    /** The forward (+X) direction after this rotation. */
    FVector Vector() const {
        const float P = FMath::DegreesToRadians(Pitch);
        const float Y = FMath::DegreesToRadians(Yaw);
        return FVector(FMath::Cos(P) * FMath::Cos(Y), FMath::Cos(P) * FMath::Sin(Y),
                       FMath::Sin(P));
    }

    FQuat Quaternion() const;
    FVector RotateVector(const FVector& V) const;

    LString ToString() const {
        return LString::Printf("P=%.3f Y=%.3f R=%.3f", Pitch, Yaw, Roll);
    }
};

/**
 * Rotation quaternion (X, Y, Z imaginary, W real). Rotates vectors as q * v * q^-1 with the
 * usual right-hand rule about the numeric axes. Most functions assume a unit quaternion.
 */
struct FQuat {
    float X = 0.0f;
    float Y = 0.0f;
    float Z = 0.0f;
    float W = 1.0f;

    static const FQuat Identity;

    constexpr FQuat() = default;
    constexpr FQuat(float InX, float InY, float InZ, float InW) : X(InX), Y(InY), Z(InZ), W(InW) {}

    /** Rotation of AngleRadians about Axis (the axis is normalized; zero axis gives identity). */
    static FQuat FromAxisAngle(const FVector& Axis, float AngleRadians) {
        const FVector N = Axis.GetSafeNormal();
        if (N.IsZero()) {
            return FQuat();
        }
        const float Half = 0.5f * AngleRadians;
        const float S = FMath::Sin(Half);
        return FQuat(N.X * S, N.Y * S, N.Z * S, FMath::Cos(Half));
    }

    /** Shortest rotation taking direction From to direction To (both need not be unit). */
    static FQuat FindBetween(const FVector& From, const FVector& To) {
        const FVector A = From.GetSafeNormal();
        const FVector B = To.GetSafeNormal();
        if (A.IsZero() || B.IsZero()) {
            return FQuat();
        }
        const float D = FVector::DotProduct(A, B);
        if (D < -0.999999f) {
            // Opposite directions: rotate 180 degrees about any axis perpendicular to A.
            FVector Axis = FVector::CrossProduct(FVector::ForwardVector, A);
            if (Axis.SizeSquared() < 1.0e-6f) {
                Axis = FVector::CrossProduct(FVector::RightVector, A);
            }
            return FromAxisAngle(Axis, FMath::PI);
        }
        const FVector C = FVector::CrossProduct(A, B);
        FQuat Result(C.X, C.Y, C.Z, 1.0f + D);
        Result.Normalize();
        return Result;
    }

    /** Hamilton product: (*this * Other) applies Other first, then *this. */
    FQuat operator*(const FQuat& O) const {
        return FQuat(W * O.X + X * O.W + Y * O.Z - Z * O.Y, W * O.Y - X * O.Z + Y * O.W + Z * O.X,
                     W * O.Z + X * O.Y - Y * O.X + Z * O.W, W * O.W - X * O.X - Y * O.Y - Z * O.Z);
    }

    friend constexpr bool operator==(const FQuat& A, const FQuat& B) {
        return A.X == B.X && A.Y == B.Y && A.Z == B.Z && A.W == B.W;
    }
    friend constexpr bool operator!=(const FQuat& A, const FQuat& B) { return !(A == B); }

    constexpr float SizeSquared() const { return X * X + Y * Y + Z * Z + W * W; }
    float Size() const { return FMath::Sqrt(SizeSquared()); }

    constexpr float Dot(const FQuat& Q) const { return X * Q.X + Y * Q.Y + Z * Q.Z + W * Q.W; }

    bool IsNormalized(float Tolerance = 0.01f) const {
        return FMath::Abs(1.0f - SizeSquared()) < Tolerance;
    }

    /** Normalizes in place; resets to identity when the length is too small. */
    void Normalize(float Tolerance = FMath::SMALL_NUMBER) {
        const float Sq = SizeSquared();
        if (Sq <= Tolerance) {
            *this = FQuat();
            return;
        }
        const float Inv = FMath::InvSqrt(Sq);
        X *= Inv;
        Y *= Inv;
        Z *= Inv;
        W *= Inv;
    }

    FQuat GetNormalized() const {
        FQuat Copy = *this;
        Copy.Normalize();
        return Copy;
    }

    /** Conjugate (inverse of a unit quaternion). */
    constexpr FQuat Conjugate() const { return FQuat(-X, -Y, -Z, W); }

    /** Exact inverse (also valid for non-unit quaternions). */
    FQuat Inverse() const {
        const float Sq = SizeSquared();
        if (Sq <= FMath::SMALL_NUMBER) {
            return FQuat();
        }
        const float Inv = 1.0f / Sq;
        return FQuat(-X * Inv, -Y * Inv, -Z * Inv, W * Inv);
    }

    FVector RotateVector(const FVector& V) const {
        const FVector Q(X, Y, Z);
        const FVector T = FVector::CrossProduct(Q, V) * 2.0f;
        return V + T * W + FVector::CrossProduct(Q, T);
    }

    FVector UnrotateVector(const FVector& V) const { return Conjugate().RotateVector(V); }

    FVector GetAxisX() const { return RotateVector(FVector::ForwardVector); }
    FVector GetAxisY() const { return RotateVector(FVector::RightVector); }
    FVector GetAxisZ() const { return RotateVector(FVector::UpVector); }

    /** Componentwise compare. Note q and -q are the same rotation but not Equals. */
    bool Equals(const FQuat& Q, float Tolerance = FMath::KINDA_SMALL_NUMBER) const {
        return FMath::Abs(X - Q.X) <= Tolerance && FMath::Abs(Y - Q.Y) <= Tolerance &&
               FMath::Abs(Z - Q.Z) <= Tolerance && FMath::Abs(W - Q.W) <= Tolerance;
    }

    /** Spherical interpolation along the shortest arc. The result is normalized. */
    static FQuat Slerp(const FQuat& A, const FQuat& B, float Alpha) {
        float Cos = A.Dot(B);
        FQuat Target = B;
        if (Cos < 0.0f) {
            Cos = -Cos;
            Target = FQuat(-B.X, -B.Y, -B.Z, -B.W);
        }
        float ScaleA = 1.0f - Alpha;
        float ScaleB = Alpha;
        if (Cos < 0.9995f) {
            const float Angle = FMath::Acos(Cos);
            const float InvSin = 1.0f / FMath::Sin(Angle);
            ScaleA = FMath::Sin((1.0f - Alpha) * Angle) * InvSin;
            ScaleB = FMath::Sin(Alpha * Angle) * InvSin;
        }
        FQuat Result(ScaleA * A.X + ScaleB * Target.X, ScaleA * A.Y + ScaleB * Target.Y,
                     ScaleA * A.Z + ScaleB * Target.Z, ScaleA * A.W + ScaleB * Target.W);
        Result.Normalize();
        return Result;
    }

    /** Back to Euler angles (see FRotator for the convention). */
    FRotator Rotator() const {
        const FVector F = GetAxisX();
        const FVector R = GetAxisY();
        const float SinPitch = FMath::Clamp(F.Z, -1.0f, 1.0f);
        const float PitchRad = FMath::Asin(SinPitch);
        const float YawRad = FMath::Atan2(F.Y, F.X);
        const float CosPitch = FMath::Cos(PitchRad);
        const float SinYaw = FMath::Sin(YawRad);
        const float CosYaw = FMath::Cos(YawRad);
        const FVector Right0(-SinYaw, CosYaw, 0.0f);
        const FVector Up0(-SinPitch * CosYaw, -SinPitch * SinYaw, CosPitch);
        const float RollRad = FMath::Atan2(FVector::DotProduct(R, Up0), FVector::DotProduct(R, Right0));
        return FRotator(FMath::RadiansToDegrees(PitchRad), FMath::RadiansToDegrees(YawRad),
                        FMath::RadiansToDegrees(RollRad));
    }

    LString ToString() const {
        return LString::Printf("X=%.4f Y=%.4f Z=%.4f W=%.4f", X, Y, Z, W);
    }
};

inline const FQuat FQuat::Identity(0.0f, 0.0f, 0.0f, 1.0f);

inline FQuat FRotator::Quaternion() const {
    const FQuat Roll_ = FQuat::FromAxisAngle(FVector::ForwardVector, FMath::DegreesToRadians(Roll));
    const FQuat Pitch_ = FQuat::FromAxisAngle(FVector::RightVector, FMath::DegreesToRadians(-Pitch));
    const FQuat Yaw_ = FQuat::FromAxisAngle(FVector::UpVector, FMath::DegreesToRadians(Yaw));
    return Yaw_ * Pitch_ * Roll_;
}

inline FVector FRotator::RotateVector(const FVector& V) const {
    return Quaternion().RotateVector(V);
}

inline uint32 GetTypeHash(const FRotator& R) {
    return HashCombine(HashCombine(GetTypeHash(R.Pitch), GetTypeHash(R.Yaw)), GetTypeHash(R.Roll));
}

inline uint32 GetTypeHash(const FQuat& Q) {
    return HashCombine(HashCombine(GetTypeHash(Q.X), GetTypeHash(Q.Y)),
                       HashCombine(GetTypeHash(Q.Z), GetTypeHash(Q.W)));
}
