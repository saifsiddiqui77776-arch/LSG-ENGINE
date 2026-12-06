#pragma once

#include <cmath>

#include "CoreTypes.h"
#include "Math/MathUtils.h"
#include "Math/Matrix.h"
#include "Math/Vector.h"

/** Plane: points P with Dot(Normal, P) + D == 0. Positive distance = side the normal points to. */
struct FPlane {
    FVector Normal = FVector::UpVector;
    float D = 0.0f;

    FPlane() = default;
    FPlane(const FVector& InNormal, float InD) : Normal(InNormal), D(InD) {}

    /** Plane through Point with the given (not necessarily unit) normal. */
    static FPlane FromPointNormal(const FVector& Point, const FVector& InNormal) {
        const FVector N = InNormal.GetSafeNormal();
        return FPlane(N, -FVector::DotProduct(N, Point));
    }

    /** Signed distance (for a unit normal). */
    float PlaneDot(const FVector& P) const { return FVector::DotProduct(Normal, P) + D; }

    /** Scales so that Normal has length 1. Returns false (unchanged) for a zero normal. */
    bool Normalize() {
        const float Len = Normal.Size();
        if (Len <= FMath::SMALL_NUMBER) {
            return false;
        }
        const float Inv = 1.0f / Len;
        Normal = Normal * Inv;
        D *= Inv;
        return true;
    }
};

/** Axis-aligned box. Default-constructed boxes are invalid until a point is added. */
struct FBox {
    FVector Min;
    FVector Max;
    bool bIsValid = false;

    FBox() = default;
    FBox(const FVector& InMin, const FVector& InMax) : Min(InMin), Max(InMax), bIsValid(true) {}

    static FBox FromCenterExtent(const FVector& Center, const FVector& Extent) {
        return FBox(Center - Extent, Center + Extent);
    }

    void Init() {
        Min = FVector();
        Max = FVector();
        bIsValid = false;
    }

    FBox& operator+=(const FVector& P) {
        if (!bIsValid) {
            Min = P;
            Max = P;
            bIsValid = true;
        } else {
            Min = FVector(FMath::Min(Min.X, P.X), FMath::Min(Min.Y, P.Y), FMath::Min(Min.Z, P.Z));
            Max = FVector(FMath::Max(Max.X, P.X), FMath::Max(Max.Y, P.Y), FMath::Max(Max.Z, P.Z));
        }
        return *this;
    }

    FBox& operator+=(const FBox& Other) {
        if (Other.bIsValid) {
            *this += Other.Min;
            *this += Other.Max;
        }
        return *this;
    }

    FVector GetCenter() const { return (Min + Max) * 0.5f; }
    /** Half size on each axis. */
    FVector GetExtent() const { return (Max - Min) * 0.5f; }
    FVector GetSize() const { return Max - Min; }

    /** Inside or on the border. */
    bool IsInside(const FVector& P) const {
        return bIsValid && P.X >= Min.X && P.X <= Max.X && P.Y >= Min.Y && P.Y <= Max.Y &&
               P.Z >= Min.Z && P.Z <= Max.Z;
    }

    /** True if the boxes overlap or touch. */
    bool Intersect(const FBox& O) const {
        return bIsValid && O.bIsValid && Min.X <= O.Max.X && Max.X >= O.Min.X &&
               Min.Y <= O.Max.Y && Max.Y >= O.Min.Y && Min.Z <= O.Max.Z && Max.Z >= O.Min.Z;
    }

    FBox ExpandBy(float Amount) const {
        return bIsValid ? FBox(Min - FVector(Amount), Max + FVector(Amount)) : *this;
    }

    FVector GetClosestPoint(const FVector& P) const {
        return FVector(FMath::Clamp(P.X, Min.X, Max.X), FMath::Clamp(P.Y, Min.Y, Max.Y),
                       FMath::Clamp(P.Z, Min.Z, Max.Z));
    }

    float ComputeSquaredDistanceToPoint(const FVector& P) const {
        return FVector::DistSquared(GetClosestPoint(P), P);
    }

    /** Axis-aligned box around the 8 transformed corners. */
    FBox TransformBy(const FMatrix& Matrix) const {
        FBox Result;
        if (!bIsValid) {
            return Result;
        }
        for (int32 I = 0; I < 8; ++I) {
            const FVector Corner((I & 1) ? Max.X : Min.X, (I & 2) ? Max.Y : Min.Y,
                                 (I & 4) ? Max.Z : Min.Z);
            Result += Matrix.TransformPosition(Corner);
        }
        return Result;
    }
};

struct FSphere {
    FVector Center;
    float Radius = 0.0f;

    FSphere() = default;
    FSphere(const FVector& InCenter, float InRadius) : Center(InCenter), Radius(InRadius) {}
    /** Smallest sphere around the box that shares the box's center. */
    explicit FSphere(const FBox& Box) : Center(Box.GetCenter()), Radius(Box.GetExtent().Size()) {}

    bool IsInside(const FVector& P) const {
        return FVector::DistSquared(Center, P) <= FMath::Square(Radius);
    }

    /** Overlap or touch. */
    bool Intersects(const FSphere& O) const {
        return FVector::DistSquared(Center, O.Center) <= FMath::Square(Radius + O.Radius);
    }

    bool Intersects(const FBox& Box) const {
        return Box.bIsValid && Box.ComputeSquaredDistanceToPoint(Center) <= FMath::Square(Radius);
    }
};

/** Ray with a unit direction. */
struct FRay {
    FVector Origin;
    FVector Direction = FVector::ForwardVector;

    FRay() = default;
    /** The direction is normalized; a zero direction falls back to +X. */
    FRay(const FVector& InOrigin, const FVector& InDirection) : Origin(InOrigin) {
        const FVector N = InDirection.GetSafeNormal();
        Direction = N.IsZero() ? FVector::ForwardVector : N;
    }

    FVector GetPoint(float T) const { return Origin + Direction * T; }

    /** Slab test. OutT is the entry distance, or 0 if the origin is inside the box. */
    bool IntersectBox(const FBox& Box, float& OutT) const {
        if (!Box.bIsValid) {
            return false;
        }
        float TNear = 0.0f;
        float TFar = INFINITY;
        for (int32 Axis = 0; Axis < 3; ++Axis) {
            const float O = Origin[Axis];
            const float D = Direction[Axis];
            const float Lo = Box.Min[Axis];
            const float Hi = Box.Max[Axis];
            if (FMath::Abs(D) < FMath::SMALL_NUMBER) {
                if (O < Lo || O > Hi) {
                    return false;
                }
                continue;
            }
            float T0 = (Lo - O) / D;
            float T1 = (Hi - O) / D;
            if (T0 > T1) {
                const float Tmp = T0;
                T0 = T1;
                T1 = Tmp;
            }
            TNear = FMath::Max(TNear, T0);
            TFar = FMath::Min(TFar, T1);
            if (TNear > TFar) {
                return false;
            }
        }
        OutT = TNear;
        return true;
    }

    /** OutT is the nearest hit in front of the origin (the far side if the origin is inside). */
    bool IntersectSphere(const FSphere& Sphere, float& OutT) const {
        const FVector OC = Origin - Sphere.Center;
        const float B = FVector::DotProduct(OC, Direction);
        const float C = OC.SizeSquared() - FMath::Square(Sphere.Radius);
        const float Disc = B * B - C;
        if (Disc < 0.0f) {
            return false;
        }
        const float Root = FMath::Sqrt(Disc);
        float T = -B - Root;
        if (T < 0.0f) {
            T = -B + Root;
        }
        if (T < 0.0f) {
            return false;
        }
        OutT = T;
        return true;
    }

    /** False when parallel to the plane or when the hit would be behind the origin. */
    bool IntersectPlane(const FPlane& Plane, float& OutT) const {
        const float Denom = FVector::DotProduct(Plane.Normal, Direction);
        if (FMath::Abs(Denom) < FMath::SMALL_NUMBER) {
            return false;
        }
        const float T = -Plane.PlaneDot(Origin) / Denom;
        if (T < 0.0f) {
            return false;
        }
        OutT = T;
        return true;
    }
};

/**
 * Six planes with normals pointing inward (left, right, bottom, top, near, far), built from
 * a view-projection matrix whose clip volume is -w<=x<=w, -w<=y<=w, 0<=z<=w
 * (see FMatrix::MakePerspective). Tests are conservative: they never cull a visible object.
 */
struct FFrustum {
    FPlane Planes[6];

    static FFrustum FromViewProjection(const FMatrix& VP) {
        FFrustum F;
        auto Make = [&VP](int32 Row, float Sign, int32 Other) {
            // Plane = Row(Other) + Sign * Row(Row)  (coefficients a, b, c, d)
            return FPlane(FVector(VP.M[Other][0] + Sign * VP.M[Row][0],
                                  VP.M[Other][1] + Sign * VP.M[Row][1],
                                  VP.M[Other][2] + Sign * VP.M[Row][2]),
                          VP.M[Other][3] + Sign * VP.M[Row][3]);
        };
        F.Planes[0] = Make(0, 1.0f, 3);   // left:   w + x >= 0
        F.Planes[1] = Make(0, -1.0f, 3);  // right:  w - x >= 0
        F.Planes[2] = Make(1, 1.0f, 3);   // bottom: w + y >= 0
        F.Planes[3] = Make(1, -1.0f, 3);  // top:    w - y >= 0
        F.Planes[4] = FPlane(FVector(VP.M[2][0], VP.M[2][1], VP.M[2][2]), VP.M[2][3]);  // near
        F.Planes[5] = Make(2, -1.0f, 3);  // far:    w - z >= 0
        for (FPlane& P : F.Planes) {
            P.Normalize();
        }
        return F;
    }

    bool ContainsPoint(const FVector& P) const {
        for (const FPlane& Plane : Planes) {
            if (Plane.PlaneDot(P) < 0.0f) {
                return false;
            }
        }
        return true;
    }

    bool IntersectsSphere(const FSphere& S) const {
        for (const FPlane& Plane : Planes) {
            if (Plane.PlaneDot(S.Center) < -S.Radius) {
                return false;
            }
        }
        return true;
    }

    bool IntersectsBox(const FBox& Box) const {
        if (!Box.bIsValid) {
            return false;
        }
        for (const FPlane& Plane : Planes) {
            // Corner farthest along the plane normal: if even it is behind, the box is outside.
            const FVector Corner(Plane.Normal.X >= 0.0f ? Box.Max.X : Box.Min.X,
                                 Plane.Normal.Y >= 0.0f ? Box.Max.Y : Box.Min.Y,
                                 Plane.Normal.Z >= 0.0f ? Box.Max.Z : Box.Min.Z);
            if (Plane.PlaneDot(Corner) < 0.0f) {
                return false;
            }
        }
        return true;
    }
};
