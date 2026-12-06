#pragma once

#include "Assert.h"
#include "CoreTypes.h"
#include "Math/MathUtils.h"
#include "Math/Quat.h"
#include "Math/Simd.h"
#include "Math/Vector.h"
#include "Math/Vector4.h"

/**
 * 4x4 matrix, stored row-major as M[Row][Column], column-vector convention:
 * p' = M * [p, 1]. The translation lives in column 3 (M[0][3], M[1][3], M[2][3]).
 * (A * B) applies B first, then A. For GLSL, upload the raw bytes with the transpose flag
 * (or declare the uniform row_major), then write `Matrix * Vector` in the shader.
 * Default-constructed = identity. Multiplication uses NEON on arm64.
 */
struct FMatrix {
    float M[4][4] = {{1.0f, 0.0f, 0.0f, 0.0f},
                     {0.0f, 1.0f, 0.0f, 0.0f},
                     {0.0f, 0.0f, 1.0f, 0.0f},
                     {0.0f, 0.0f, 0.0f, 1.0f}};

    FMatrix() = default;

    static FMatrix MakeTranslation(const FVector& T) {
        FMatrix R;
        R.M[0][3] = T.X;
        R.M[1][3] = T.Y;
        R.M[2][3] = T.Z;
        return R;
    }

    static FMatrix MakeScale(const FVector& S) {
        FMatrix R;
        R.M[0][0] = S.X;
        R.M[1][1] = S.Y;
        R.M[2][2] = S.Z;
        return R;
    }

    /** Rotation part from a unit quaternion, with optional per-axis scale applied first. */
    static FMatrix MakeRotation(const FQuat& Q, const FVector& Scale = FVector(1.0f)) {
        const float X2 = Q.X + Q.X;
        const float Y2 = Q.Y + Q.Y;
        const float Z2 = Q.Z + Q.Z;
        const float XX = Q.X * X2;
        const float YY = Q.Y * Y2;
        const float ZZ = Q.Z * Z2;
        const float XY = Q.X * Y2;
        const float XZ = Q.X * Z2;
        const float YZ = Q.Y * Z2;
        const float WX = Q.W * X2;
        const float WY = Q.W * Y2;
        const float WZ = Q.W * Z2;
        FMatrix R;
        R.M[0][0] = (1.0f - (YY + ZZ)) * Scale.X;
        R.M[0][1] = (XY - WZ) * Scale.Y;
        R.M[0][2] = (XZ + WY) * Scale.Z;
        R.M[1][0] = (XY + WZ) * Scale.X;
        R.M[1][1] = (1.0f - (XX + ZZ)) * Scale.Y;
        R.M[1][2] = (YZ - WX) * Scale.Z;
        R.M[2][0] = (XZ - WY) * Scale.X;
        R.M[2][1] = (YZ + WX) * Scale.Y;
        R.M[2][2] = (1.0f - (XX + YY)) * Scale.Z;
        return R;
    }

    /**
     * Perspective projection for a camera at the origin looking along +X with +Y right and
     * +Z up (our view space). Output depth runs 0 (Near) to 1 (Far); clip w equals view X.
     */
    static FMatrix MakePerspective(float VerticalFovRadians, float AspectRatio, float NearPlane,
                                   float FarPlane) {
        const float FocalY = 1.0f / FMath::Tan(0.5f * VerticalFovRadians);
        const float FocalX = FocalY / AspectRatio;
        const float Range = FarPlane / (FarPlane - NearPlane);
        FMatrix R;
        for (int32 I = 0; I < 4; ++I) {
            for (int32 J = 0; J < 4; ++J) {
                R.M[I][J] = 0.0f;
            }
        }
        R.M[0][1] = FocalX;
        R.M[1][2] = FocalY;
        R.M[2][0] = Range;
        R.M[2][3] = -NearPlane * Range;
        R.M[3][0] = 1.0f;
        return R;
    }

    FVector4 GetRow(int32 Row) const {
        check(Row >= 0 && Row < 4);
        return FVector4(M[Row][0], M[Row][1], M[Row][2], M[Row][3]);
    }

    FVector GetOrigin() const { return FVector(M[0][3], M[1][3], M[2][3]); }

    void SetOrigin(const FVector& Origin) {
        M[0][3] = Origin.X;
        M[1][3] = Origin.Y;
        M[2][3] = Origin.Z;
    }

    /** this * B: applies B first, then this. */
    FMatrix operator*(const FMatrix& B) const {
        FMatrix R;
#if LSG_MATH_NEON
        const float32x4_t B0 = vld1q_f32(B.M[0]);
        const float32x4_t B1 = vld1q_f32(B.M[1]);
        const float32x4_t B2 = vld1q_f32(B.M[2]);
        const float32x4_t B3 = vld1q_f32(B.M[3]);
        for (int32 I = 0; I < 4; ++I) {
            const float32x4_t A = vld1q_f32(M[I]);
            float32x4_t Acc = vmulq_laneq_f32(B0, A, 0);
            Acc = vfmaq_laneq_f32(Acc, B1, A, 1);
            Acc = vfmaq_laneq_f32(Acc, B2, A, 2);
            Acc = vfmaq_laneq_f32(Acc, B3, A, 3);
            vst1q_f32(R.M[I], Acc);
        }
#else
        for (int32 I = 0; I < 4; ++I) {
            for (int32 J = 0; J < 4; ++J) {
                R.M[I][J] = M[I][0] * B.M[0][J] + M[I][1] * B.M[1][J] + M[I][2] * B.M[2][J] +
                            M[I][3] * B.M[3][J];
            }
        }
#endif
        return R;
    }

    FVector4 TransformVector4(const FVector4& V) const {
        return FVector4(GetRow(0).Dot(V), GetRow(1).Dot(V), GetRow(2).Dot(V), GetRow(3).Dot(V));
    }

    /** Transforms a point (w = 1). The result's w is ignored (no perspective divide). */
    FVector TransformPosition(const FVector& P) const {
        return TransformVector4(FVector4(P, 1.0f)).ToVector3();
    }

    /** Transforms a direction (w = 0): rotation and scale, no translation. */
    FVector TransformVector(const FVector& V) const {
        return TransformVector4(FVector4(V, 0.0f)).ToVector3();
    }

    FMatrix GetTransposed() const {
        FMatrix R;
        for (int32 I = 0; I < 4; ++I) {
            for (int32 J = 0; J < 4; ++J) {
                R.M[I][J] = M[J][I];
            }
        }
        return R;
    }

    /** Determinant of the upper-left 3x3 block (sign tells if the transform mirrors). */
    float Determinant3x3() const {
        return M[0][0] * (M[1][1] * M[2][2] - M[1][2] * M[2][1]) -
               M[0][1] * (M[1][0] * M[2][2] - M[1][2] * M[2][0]) +
               M[0][2] * (M[1][0] * M[2][1] - M[1][1] * M[2][0]);
    }

    /** General 4x4 inverse (Gauss-Jordan, partial pivoting). Returns false if singular. */
    bool TryInverse(FMatrix& Out) const {
        double A[4][8];
        for (int32 I = 0; I < 4; ++I) {
            for (int32 J = 0; J < 4; ++J) {
                A[I][J] = M[I][J];
                A[I][4 + J] = (I == J) ? 1.0 : 0.0;
            }
        }
        for (int32 Col = 0; Col < 4; ++Col) {
            int32 Pivot = Col;
            for (int32 R = Col + 1; R < 4; ++R) {
                if (FMath::Abs(A[R][Col]) > FMath::Abs(A[Pivot][Col])) {
                    Pivot = R;
                }
            }
            if (FMath::Abs(A[Pivot][Col]) < 1.0e-12) {
                return false;
            }
            if (Pivot != Col) {
                for (int32 J = 0; J < 8; ++J) {
                    const double Tmp = A[Col][J];
                    A[Col][J] = A[Pivot][J];
                    A[Pivot][J] = Tmp;
                }
            }
            const double InvPivot = 1.0 / A[Col][Col];
            for (int32 J = 0; J < 8; ++J) {
                A[Col][J] *= InvPivot;
            }
            for (int32 R = 0; R < 4; ++R) {
                if (R == Col) {
                    continue;
                }
                const double Factor = A[R][Col];
                for (int32 J = 0; J < 8; ++J) {
                    A[R][J] -= Factor * A[Col][J];
                }
            }
        }
        for (int32 I = 0; I < 4; ++I) {
            for (int32 J = 0; J < 4; ++J) {
                Out.M[I][J] = static_cast<float>(A[I][4 + J]);
            }
        }
        return true;
    }

    /** Inverse, or identity (and an ensure failure) if the matrix is singular. */
    FMatrix Inverse() const {
        FMatrix Result;
        if (!ensure(TryInverse(Result))) {
            return FMatrix();
        }
        return Result;
    }

    bool Equals(const FMatrix& Other, float Tolerance = FMath::KINDA_SMALL_NUMBER) const {
        for (int32 I = 0; I < 4; ++I) {
            for (int32 J = 0; J < 4; ++J) {
                if (FMath::Abs(M[I][J] - Other.M[I][J]) > Tolerance) {
                    return false;
                }
            }
        }
        return true;
    }
};
