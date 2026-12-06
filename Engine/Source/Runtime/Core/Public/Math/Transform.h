#pragma once

#include "CoreTypes.h"
#include "Math/Matrix.h"
#include "Math/Quat.h"
#include "Math/Vector.h"

/**
 * Translation + rotation + scale. A point is scaled, then rotated, then translated:
 * p' = Rotation * (Scale3D * p) + Translation.
 * (A * B) applies B first, then A, like FMatrix. Composition and Inverse() are exact for
 * uniform scale; with non-uniform scale and rotation the result is only an approximation
 * (use ToMatrix() and FMatrix::Inverse() then).
 */
struct FTransform {
    FQuat Rotation;
    FVector Translation;
    FVector Scale3D = FVector(1.0f);

    FTransform() = default;
    explicit FTransform(const FVector& InTranslation) : Translation(InTranslation) {}
    explicit FTransform(const FQuat& InRotation) : Rotation(InRotation) {}
    FTransform(const FQuat& InRotation, const FVector& InTranslation,
               const FVector& InScale3D = FVector(1.0f))
        : Rotation(InRotation), Translation(InTranslation), Scale3D(InScale3D) {}
    FTransform(const FRotator& InRotation, const FVector& InTranslation,
               const FVector& InScale3D = FVector(1.0f))
        : Rotation(InRotation.Quaternion()), Translation(InTranslation), Scale3D(InScale3D) {}

    const FQuat& GetRotation() const { return Rotation; }
    const FVector& GetLocation() const { return Translation; }
    const FVector& GetScale3D() const { return Scale3D; }
    FRotator Rotator() const { return Rotation.Rotator(); }

    FVector TransformPosition(const FVector& P) const {
        return Rotation.RotateVector(Scale3D * P) + Translation;
    }

    /** Rotation and scale only (directions). */
    FVector TransformVector(const FVector& V) const { return Rotation.RotateVector(Scale3D * V); }

    /** Exact inverse of TransformPosition, also for non-uniform scale. */
    FVector InverseTransformPosition(const FVector& P) const {
        const FVector Local = Rotation.UnrotateVector(P - Translation);
        return FVector(Local.X / Scale3D.X, Local.Y / Scale3D.Y, Local.Z / Scale3D.Z);
    }

    FVector InverseTransformVector(const FVector& V) const {
        const FVector Local = Rotation.UnrotateVector(V);
        return FVector(Local.X / Scale3D.X, Local.Y / Scale3D.Y, Local.Z / Scale3D.Z);
    }

    /** this * Other: applies Other first, then this. */
    FTransform operator*(const FTransform& Other) const {
        return FTransform(Rotation * Other.Rotation, TransformPosition(Other.Translation),
                          Scale3D * Other.Scale3D);
    }

    FTransform Inverse() const {
        const FQuat InvRot = Rotation.Inverse();
        const FVector InvScale(1.0f / Scale3D.X, 1.0f / Scale3D.Y, 1.0f / Scale3D.Z);
        return FTransform(InvRot, InvRot.RotateVector(-Translation) * InvScale, InvScale);
    }

    FMatrix ToMatrix() const {
        FMatrix R = FMatrix::MakeRotation(Rotation, Scale3D);
        R.SetOrigin(Translation);
        return R;
    }

    bool Equals(const FTransform& Other, float Tolerance = FMath::KINDA_SMALL_NUMBER) const {
        return Rotation.Equals(Other.Rotation, Tolerance) &&
               Translation.Equals(Other.Translation, Tolerance) &&
               Scale3D.Equals(Other.Scale3D, Tolerance);
    }
};
