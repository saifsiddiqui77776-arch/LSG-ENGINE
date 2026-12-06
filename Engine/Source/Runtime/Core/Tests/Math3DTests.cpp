#include <gtest/gtest.h>

#include "Containers/Map.h"
#include "Math/Color.h"
#include "Math/Curve.h"
#include "Math/Matrix.h"
#include "Math/Quat.h"
#include "Math/Shapes.h"
#include "Math/Transform.h"
#include "Math/Vector2D.h"
#include "Math/Vector4.h"

namespace {
void ExpectVec(const FVector& Actual, const FVector& Expected, float Tol = 1e-4f) {
    EXPECT_TRUE(Actual.Equals(Expected, Tol))
        << "actual " << *Actual.ToString() << " expected " << *Expected.ToString();
}
}  // namespace

// ---------------------------------------------------------------- FVector2D

TEST(Vector2D, ArithmeticAndCompare) {
    const FVector2D A(1.0f, 2.0f);
    const FVector2D B(3.0f, 5.0f);
    EXPECT_EQ(A + B, FVector2D(4.0f, 7.0f));
    EXPECT_EQ(B - A, FVector2D(2.0f, 3.0f));
    EXPECT_EQ(A * B, FVector2D(3.0f, 10.0f));
    EXPECT_EQ(A * 3.0f, FVector2D(3.0f, 6.0f));
    EXPECT_EQ(3.0f * A, FVector2D(3.0f, 6.0f));
    EXPECT_EQ(B / 2.0f, FVector2D(1.5f, 2.5f));
    EXPECT_EQ(-A, FVector2D(-1.0f, -2.0f));
    EXPECT_NE(A, B);
}

TEST(Vector2D, CompoundAssignment) {
    FVector2D V(1.0f, 1.0f);
    V += FVector2D(2.0f, 3.0f);
    EXPECT_EQ(V, FVector2D(3.0f, 4.0f));
    V -= FVector2D(1.0f, 1.0f);
    EXPECT_EQ(V, FVector2D(2.0f, 3.0f));
    V *= 2.0f;
    EXPECT_EQ(V, FVector2D(4.0f, 6.0f));
}

TEST(Vector2D, DotCrossSize) {
    EXPECT_FLOAT_EQ(FVector2D::DotProduct(FVector2D(1.0f, 2.0f), FVector2D(3.0f, 4.0f)), 11.0f);
    EXPECT_FLOAT_EQ(FVector2D::CrossProduct(FVector2D(1.0f, 0.0f), FVector2D(0.0f, 1.0f)), 1.0f);
    EXPECT_FLOAT_EQ(FVector2D::CrossProduct(FVector2D(0.0f, 1.0f), FVector2D(1.0f, 0.0f)), -1.0f);
    EXPECT_FLOAT_EQ(FVector2D(3.0f, 4.0f).Size(), 5.0f);
    EXPECT_FLOAT_EQ(FVector2D::Dist(FVector2D(0.0f, 0.0f), FVector2D(6.0f, 8.0f)), 10.0f);
    EXPECT_FLOAT_EQ(FVector2D::DistSquared(FVector2D(0.0f, 0.0f), FVector2D(6.0f, 8.0f)), 100.0f);
}

TEST(Vector2D, SafeNormalLerpEquals) {
    EXPECT_TRUE(FVector2D(0.0f, 9.0f).GetSafeNormal().Equals(FVector2D(0.0f, 1.0f)));
    EXPECT_TRUE(FVector2D(0.0f, 0.0f).GetSafeNormal().IsZero());
    EXPECT_EQ(FVector2D::Lerp(FVector2D(0.0f, 0.0f), FVector2D(10.0f, 20.0f), 0.5f),
              FVector2D(5.0f, 10.0f));
    EXPECT_TRUE(FVector2D(1.0f, 1.0f).Equals(FVector2D(1.00001f, 1.0f)));
}

TEST(Vector2D, HashAndToString) {
    EXPECT_EQ(GetTypeHash(FVector2D(1.0f, 2.0f)), GetTypeHash(FVector2D(1.0f, 2.0f)));
    EXPECT_NE(GetTypeHash(FVector2D(1.0f, 2.0f)), GetTypeHash(FVector2D(2.0f, 1.0f)));
    EXPECT_STREQ(*FVector2D(1.0f, -2.5f).ToString(), "X=1.000 Y=-2.500");
}

// ---------------------------------------------------------------- FVector4

TEST(Vector4, DefaultAndFromVector) {
    const FVector4 Zero;
    EXPECT_EQ(Zero, FVector4(0.0f, 0.0f, 0.0f, 0.0f));
    const FVector4 P(FVector(1.0f, 2.0f, 3.0f));
    EXPECT_EQ(P, FVector4(1.0f, 2.0f, 3.0f, 1.0f));
    const FVector4 D(FVector(1.0f, 2.0f, 3.0f), 0.0f);
    EXPECT_FLOAT_EQ(D.W, 0.0f);
    EXPECT_EQ(P.ToVector3(), FVector(1.0f, 2.0f, 3.0f));
}

TEST(Vector4, AddSubScale) {
    const FVector4 A(1.0f, 2.0f, 3.0f, 4.0f);
    const FVector4 B(10.0f, 20.0f, 30.0f, 40.0f);
    EXPECT_EQ(A + B, FVector4(11.0f, 22.0f, 33.0f, 44.0f));
    EXPECT_EQ(B - A, FVector4(9.0f, 18.0f, 27.0f, 36.0f));
    EXPECT_EQ(A * 2.0f, FVector4(2.0f, 4.0f, 6.0f, 8.0f));
    EXPECT_EQ(0.5f * B, FVector4(5.0f, 10.0f, 15.0f, 20.0f));
}

TEST(Vector4, Dot) {
    EXPECT_FLOAT_EQ(FVector4(1.0f, 2.0f, 3.0f, 4.0f).Dot(FVector4(5.0f, 6.0f, 7.0f, 8.0f)), 70.0f);
    EXPECT_FLOAT_EQ(FVector4(1.0f, 0.0f, 0.0f, 0.0f).Dot(FVector4(0.0f, 1.0f, 0.0f, 0.0f)), 0.0f);
}

TEST(Vector4, EqualsAndHash) {
    EXPECT_TRUE(FVector4(1.0f, 2.0f, 3.0f, 4.0f).Equals(FVector4(1.00001f, 2.0f, 3.0f, 4.0f)));
    EXPECT_FALSE(FVector4(1.0f, 2.0f, 3.0f, 4.0f).Equals(FVector4(1.0f, 2.0f, 3.0f, 5.0f)));
    EXPECT_EQ(GetTypeHash(FVector4(1.0f, 2.0f, 3.0f, 4.0f)), GetTypeHash(FVector4(1.0f, 2.0f, 3.0f, 4.0f)));
    EXPECT_NE(GetTypeHash(FVector4(1.0f, 2.0f, 3.0f, 4.0f)), GetTypeHash(FVector4(4.0f, 3.0f, 2.0f, 1.0f)));
}

TEST(Vector4, SimdPathMatchesPlainMath) {
    // Runs the NEON path on arm64 and the scalar path elsewhere; both must match plain math.
    for (int32 I = 0; I < 8; ++I) {
        const float F = static_cast<float>(I);
        const FVector4 A(F, F * 2.0f - 3.0f, 0.5f * F, 7.0f - F);
        const FVector4 B(1.0f + F, -F, 2.0f, 0.25f * F);
        const float Expected = A.X * B.X + A.Y * B.Y + A.Z * B.Z + A.W * B.W;
        EXPECT_NEAR(A.Dot(B), Expected, 1e-4f);
        EXPECT_TRUE((A + B).Equals(FVector4(A.X + B.X, A.Y + B.Y, A.Z + B.Z, A.W + B.W)));
    }
}

// ---------------------------------------------------------------- FQuat

TEST(Quat, IdentityRotatesNothing) {
    ExpectVec(FQuat::Identity.RotateVector(FVector(1.0f, 2.0f, 3.0f)), FVector(1.0f, 2.0f, 3.0f));
    EXPECT_TRUE(FQuat().IsNormalized());
}

TEST(Quat, AxisAngleRotatesForwardToRight) {
    const FQuat Q = FQuat::FromAxisAngle(FVector::UpVector, FMath::HALF_PI);
    ExpectVec(Q.RotateVector(FVector::ForwardVector), FVector::RightVector);
    ExpectVec(Q.RotateVector(FVector::UpVector), FVector::UpVector);
}

TEST(Quat, AxisIsNormalizedAndZeroAxisGivesIdentity) {
    const FQuat Q = FQuat::FromAxisAngle(FVector(0.0f, 0.0f, 10.0f), FMath::HALF_PI);
    EXPECT_TRUE(Q.IsNormalized());
    EXPECT_EQ(FQuat::FromAxisAngle(FVector::ZeroVector, 1.0f), FQuat::Identity);
}

TEST(Quat, ProductAppliesRightOperandFirst) {
    const FQuat YawQ = FQuat::FromAxisAngle(FVector::UpVector, FMath::HALF_PI);
    const FQuat RollQ = FQuat::FromAxisAngle(FVector::ForwardVector, FMath::HALF_PI);
    // Roll first: Right -> Up, then yaw leaves Up alone.
    ExpectVec((YawQ * RollQ).RotateVector(FVector::RightVector), FVector::UpVector);
    // Yaw first: Right -> -Forward, then roll leaves Forward alone.
    ExpectVec((RollQ * YawQ).RotateVector(FVector::RightVector), -FVector::ForwardVector);
}

TEST(Quat, InverseUndoesRotation) {
    const FQuat Q = FQuat::FromAxisAngle(FVector(1.0f, 2.0f, 3.0f), 0.9f);
    const FVector V(4.0f, -5.0f, 6.0f);
    ExpectVec(Q.Inverse().RotateVector(Q.RotateVector(V)), V);
    ExpectVec(Q.UnrotateVector(Q.RotateVector(V)), V);
    ExpectVec(Q.Conjugate().RotateVector(Q.RotateVector(V)), V);
    EXPECT_TRUE((Q * Q.Inverse()).Equals(FQuat::Identity, 1e-5f));
}

TEST(Quat, InverseOfNonUnitQuaternion) {
    const FQuat Q(0.0f, 0.0f, 2.0f, 2.0f);
    const FQuat P = Q * Q.Inverse();
    EXPECT_TRUE(P.Equals(FQuat::Identity, 1e-5f));
}

TEST(Quat, RotationPreservesLength) {
    const FQuat Q = FQuat::FromAxisAngle(FVector(0.3f, -1.0f, 0.7f), 2.1f);
    EXPECT_NEAR(Q.RotateVector(FVector(3.0f, 4.0f, 12.0f)).Size(), 13.0f, 1e-3f);
}

TEST(Quat, NormalizeAndReset) {
    FQuat Q(0.0f, 0.0f, 3.0f, 4.0f);
    Q.Normalize();
    EXPECT_NEAR(Q.Size(), 1.0f, 1e-6f);
    EXPECT_NEAR(Q.Z, 0.6f, 1e-6f);
    FQuat Zero(0.0f, 0.0f, 0.0f, 0.0f);
    Zero.Normalize();
    EXPECT_EQ(Zero, FQuat::Identity);
}

TEST(Quat, AxesOfRotatedFrame) {
    const FQuat Q = FQuat::FromAxisAngle(FVector::UpVector, FMath::HALF_PI);
    ExpectVec(Q.GetAxisX(), FVector::RightVector);
    ExpectVec(Q.GetAxisY(), -FVector::ForwardVector);
    ExpectVec(Q.GetAxisZ(), FVector::UpVector);
}

TEST(Quat, SlerpEndpointsAndMiddle) {
    const FQuat A = FQuat::Identity;
    const FQuat B = FQuat::FromAxisAngle(FVector::UpVector, FMath::HALF_PI);
    EXPECT_TRUE(FQuat::Slerp(A, B, 0.0f).Equals(A, 1e-5f));
    EXPECT_TRUE(FQuat::Slerp(A, B, 1.0f).Equals(B, 1e-5f));
    const FQuat Mid = FQuat::Slerp(A, B, 0.5f);
    EXPECT_TRUE(Mid.IsNormalized());
    const float C = FMath::Cos(FMath::PI * 0.25f);
    ExpectVec(Mid.RotateVector(FVector::ForwardVector), FVector(C, C, 0.0f));
}

TEST(Quat, SlerpTakesShortestArc) {
    const FQuat A = FQuat::Identity;
    const FQuat B = FQuat::FromAxisAngle(FVector::UpVector, 0.4f);
    const FQuat NegB(-B.X, -B.Y, -B.Z, -B.W);  // same rotation, opposite sign
    const FQuat Mid = FQuat::Slerp(A, NegB, 0.5f);
    ExpectVec(Mid.RotateVector(FVector::ForwardVector),
              FQuat::FromAxisAngle(FVector::UpVector, 0.2f).RotateVector(FVector::ForwardVector));
}

TEST(Quat, SlerpOfNearlyEqualQuaternionsIsStable) {
    const FQuat A = FQuat::FromAxisAngle(FVector::UpVector, 0.5f);
    const FQuat Result = FQuat::Slerp(A, A, 0.3f);
    EXPECT_TRUE(Result.Equals(A, 1e-5f));
}

TEST(Quat, FindBetweenVectors) {
    const FQuat Q = FQuat::FindBetween(FVector::ForwardVector, FVector::UpVector);
    ExpectVec(Q.RotateVector(FVector::ForwardVector), FVector::UpVector);
    const FQuat Same = FQuat::FindBetween(FVector(2.0f, 0.0f, 0.0f), FVector(5.0f, 0.0f, 0.0f));
    EXPECT_TRUE(Same.Equals(FQuat::Identity, 1e-5f));
    const FQuat Arbitrary = FQuat::FindBetween(FVector(1.0f, 2.0f, 3.0f), FVector(-3.0f, 1.0f, 0.5f));
    ExpectVec(Arbitrary.RotateVector(FVector(1.0f, 2.0f, 3.0f).GetSafeNormal()),
              FVector(-3.0f, 1.0f, 0.5f).GetSafeNormal());
}

TEST(Quat, FindBetweenOppositeVectors) {
    const FQuat Q = FQuat::FindBetween(FVector::ForwardVector, -FVector::ForwardVector);
    ExpectVec(Q.RotateVector(FVector::ForwardVector), -FVector::ForwardVector);
    EXPECT_TRUE(Q.IsNormalized());
    const FQuat Q2 = FQuat::FindBetween(FVector::UpVector, -FVector::UpVector);
    ExpectVec(Q2.RotateVector(FVector::UpVector), -FVector::UpVector);
}

TEST(Quat, HashAndToString) {
    EXPECT_EQ(GetTypeHash(FQuat::Identity), GetTypeHash(FQuat(0.0f, 0.0f, 0.0f, 1.0f)));
    EXPECT_STREQ(*FQuat::Identity.ToString(), "X=0.0000 Y=0.0000 Z=0.0000 W=1.0000");
}

// ---------------------------------------------------------------- FRotator

TEST(Rotator, NormalizeAxis) {
    EXPECT_FLOAT_EQ(FRotator::NormalizeAxis(190.0f), -170.0f);
    EXPECT_FLOAT_EQ(FRotator::NormalizeAxis(-190.0f), 170.0f);
    EXPECT_FLOAT_EQ(FRotator::NormalizeAxis(360.0f), 0.0f);
    EXPECT_FLOAT_EQ(FRotator::NormalizeAxis(180.0f), 180.0f);
    EXPECT_FLOAT_EQ(FRotator::NormalizeAxis(-180.0f), 180.0f);
    EXPECT_FLOAT_EQ(FRotator::NormalizeAxis(725.0f), 5.0f);
}

TEST(Rotator, EqualsWrapsAngles) {
    EXPECT_TRUE(FRotator(0.0f, 359.9999f, 0.0f).Equals(FRotator(0.0f, -0.0001f, 0.0f)));
    EXPECT_FALSE(FRotator(0.0f, 10.0f, 0.0f).Equals(FRotator(0.0f, 20.0f, 0.0f)));
    EXPECT_EQ(FRotator(1.0f, 2.0f, 3.0f).GetNormalized(), FRotator(1.0f, 2.0f, 3.0f));
}

TEST(Rotator, YawTurnsForwardTowardRight) {
    ExpectVec(FRotator(0.0f, 90.0f, 0.0f).RotateVector(FVector::ForwardVector), FVector::RightVector);
    ExpectVec(FRotator(0.0f, 90.0f, 0.0f).RotateVector(FVector::RightVector), -FVector::ForwardVector);
}

TEST(Rotator, PitchLooksUp) {
    ExpectVec(FRotator(90.0f, 0.0f, 0.0f).RotateVector(FVector::ForwardVector), FVector::UpVector);
    const float C = FMath::Cos(FMath::PI * 0.25f);
    ExpectVec(FRotator(45.0f, 0.0f, 0.0f).Vector(), FVector(C, 0.0f, C));
}

TEST(Rotator, RollRotatesRightTowardUp) {
    ExpectVec(FRotator(0.0f, 0.0f, 90.0f).RotateVector(FVector::RightVector), FVector::UpVector);
    ExpectVec(FRotator(0.0f, 0.0f, 90.0f).RotateVector(FVector::ForwardVector), FVector::ForwardVector);
}

TEST(Rotator, AppliesRollThenPitchThenYaw) {
    // Roll 90 (Right -> Up), pitch 90 (Up -> -Forward), yaw 90 (-Forward -> -Right).
    ExpectVec(FRotator(90.0f, 90.0f, 90.0f).RotateVector(FVector::RightVector), -FVector::RightVector);
}

TEST(Rotator, VectorMatchesQuaternionForward) {
    const FRotator R(25.0f, 130.0f, -40.0f);
    ExpectVec(R.Vector(), R.Quaternion().GetAxisX());
}

TEST(Rotator, RoundTripThroughQuaternion) {
    const float Pitches[] = {-60.0f, -10.0f, 0.0f, 30.0f, 75.0f};
    const float Yaws[] = {-170.0f, -45.0f, 0.0f, 90.0f, 179.0f};
    const float Rolls[] = {-120.0f, 0.0f, 45.0f, 170.0f};
    for (float P : Pitches) {
        for (float Y : Yaws) {
            for (float R : Rolls) {
                const FRotator In(P, Y, R);
                const FRotator Out = In.Quaternion().Rotator();
                EXPECT_TRUE(Out.Equals(In, 0.01f)) << *In.ToString() << " -> " << *Out.ToString();
            }
        }
    }
}

TEST(Rotator, HashAndToString) {
    EXPECT_EQ(GetTypeHash(FRotator(1.0f, 2.0f, 3.0f)), GetTypeHash(FRotator(1.0f, 2.0f, 3.0f)));
    EXPECT_STREQ(*FRotator(1.0f, 2.0f, 3.0f).ToString(), "P=1.000 Y=2.000 R=3.000");
}

// ---------------------------------------------------------------- FMatrix

TEST(Matrix, DefaultIsIdentity) {
    const FMatrix I;
    for (int32 R = 0; R < 4; ++R) {
        for (int32 C = 0; C < 4; ++C) {
            EXPECT_FLOAT_EQ(I.M[R][C], R == C ? 1.0f : 0.0f);
        }
    }
    ExpectVec(I.TransformPosition(FVector(1.0f, 2.0f, 3.0f)), FVector(1.0f, 2.0f, 3.0f));
}

TEST(Matrix, TranslationMovesPointsNotDirections) {
    const FMatrix T = FMatrix::MakeTranslation(FVector(10.0f, 20.0f, 30.0f));
    ExpectVec(T.TransformPosition(FVector(1.0f, 1.0f, 1.0f)), FVector(11.0f, 21.0f, 31.0f));
    ExpectVec(T.TransformVector(FVector(1.0f, 1.0f, 1.0f)), FVector(1.0f, 1.0f, 1.0f));
    ExpectVec(T.GetOrigin(), FVector(10.0f, 20.0f, 30.0f));
}

TEST(Matrix, ScaleAndSetOrigin) {
    FMatrix S = FMatrix::MakeScale(FVector(2.0f, 3.0f, 4.0f));
    ExpectVec(S.TransformPosition(FVector(1.0f, 1.0f, 1.0f)), FVector(2.0f, 3.0f, 4.0f));
    S.SetOrigin(FVector(1.0f, 1.0f, 1.0f));
    ExpectVec(S.TransformPosition(FVector(1.0f, 1.0f, 1.0f)), FVector(3.0f, 4.0f, 5.0f));
}

TEST(Matrix, RotationMatchesQuaternion) {
    const FQuat Q = FRotator(20.0f, 70.0f, -35.0f).Quaternion();
    const FMatrix R = FMatrix::MakeRotation(Q);
    const FVector V(3.0f, -2.0f, 5.0f);
    ExpectVec(R.TransformVector(V), Q.RotateVector(V));
}

TEST(Matrix, MultiplyAppliesRightOperandFirst) {
    const FMatrix T = FMatrix::MakeTranslation(FVector(10.0f, 0.0f, 0.0f));
    const FMatrix S = FMatrix::MakeScale(FVector(2.0f));
    // Scale first, then translate: (1,0,0) -> (2,0,0) -> (12,0,0)
    ExpectVec((T * S).TransformPosition(FVector(1.0f, 0.0f, 0.0f)), FVector(12.0f, 0.0f, 0.0f));
    // Translate first, then scale: (1,0,0) -> (11,0,0) -> (22,0,0)
    ExpectVec((S * T).TransformPosition(FVector(1.0f, 0.0f, 0.0f)), FVector(22.0f, 0.0f, 0.0f));
}

TEST(Matrix, MultiplyByIdentity) {
    FMatrix A = FMatrix::MakeRotation(FRotator(10.0f, 20.0f, 30.0f).Quaternion(), FVector(1.0f, 2.0f, 3.0f));
    A.SetOrigin(FVector(5.0f, 6.0f, 7.0f));
    EXPECT_TRUE((A * FMatrix()).Equals(A, 1e-5f));
    EXPECT_TRUE((FMatrix() * A).Equals(A, 1e-5f));
}

TEST(Matrix, MultiplyIsAssociative) {
    const FMatrix A = FMatrix::MakeRotation(FRotator(10.0f, 20.0f, 30.0f).Quaternion());
    const FMatrix B = FMatrix::MakeTranslation(FVector(1.0f, 2.0f, 3.0f));
    const FMatrix C = FMatrix::MakeScale(FVector(2.0f, 1.0f, 0.5f));
    EXPECT_TRUE(((A * B) * C).Equals(A * (B * C), 1e-4f));
}

TEST(Matrix, TransposeTwiceIsOriginal) {
    FMatrix A = FMatrix::MakeRotation(FRotator(10.0f, 20.0f, 30.0f).Quaternion());
    A.SetOrigin(FVector(1.0f, 2.0f, 3.0f));
    EXPECT_TRUE(A.GetTransposed().GetTransposed().Equals(A));
    EXPECT_FLOAT_EQ(A.GetTransposed().M[3][0], 1.0f);
}

TEST(Matrix, Determinant3x3) {
    EXPECT_FLOAT_EQ(FMatrix().Determinant3x3(), 1.0f);
    EXPECT_FLOAT_EQ(FMatrix::MakeScale(FVector(2.0f, 3.0f, 4.0f)).Determinant3x3(), 24.0f);
    EXPECT_LT(FMatrix::MakeScale(FVector(-1.0f, 1.0f, 1.0f)).Determinant3x3(), 0.0f);
}

TEST(Matrix, InverseUndoesTransform) {
    FMatrix A = FMatrix::MakeRotation(FRotator(15.0f, -80.0f, 40.0f).Quaternion(), FVector(2.0f, 1.0f, 3.0f));
    A.SetOrigin(FVector(100.0f, -50.0f, 25.0f));
    FMatrix Inv;
    ASSERT_TRUE(A.TryInverse(Inv));
    EXPECT_TRUE((A * Inv).Equals(FMatrix(), 1e-4f));
    EXPECT_TRUE((Inv * A).Equals(FMatrix(), 1e-4f));
    const FVector P(7.0f, 8.0f, 9.0f);
    ExpectVec(Inv.TransformPosition(A.TransformPosition(P)), P, 1e-3f);
    EXPECT_TRUE(A.Inverse().Equals(Inv, 1e-6f));
}

TEST(Matrix, InverseNeedsPivoting) {
    FMatrix A;  // zero on the diagonal forces a row swap
    A.M[0][0] = 0.0f;
    A.M[0][1] = 1.0f;
    A.M[1][0] = 1.0f;
    A.M[1][1] = 0.0f;
    FMatrix Inv;
    ASSERT_TRUE(A.TryInverse(Inv));
    EXPECT_TRUE((A * Inv).Equals(FMatrix(), 1e-5f));
}

TEST(Matrix, SingularMatrixHasNoInverse) {
    const FMatrix Flat = FMatrix::MakeScale(FVector(1.0f, 1.0f, 0.0f));
    FMatrix Out;
    EXPECT_FALSE(Flat.TryInverse(Out));
}

TEST(Matrix, Perspective) {
    const FMatrix P = FMatrix::MakePerspective(FMath::HALF_PI, 2.0f, 10.0f, 1000.0f);
    // Point on the view axis at the near plane: depth 0; at the far plane: depth 1.
    FVector4 Near = P.TransformVector4(FVector4(FVector(10.0f, 0.0f, 0.0f), 1.0f));
    EXPECT_NEAR(Near.Z / Near.W, 0.0f, 1e-5f);
    FVector4 Far = P.TransformVector4(FVector4(FVector(1000.0f, 0.0f, 0.0f), 1.0f));
    EXPECT_NEAR(Far.Z / Far.W, 1.0f, 1e-4f);
    // 90 degree vertical FOV: the top edge at depth 100 is z = 100 -> NDC y = 1.
    FVector4 Top = P.TransformVector4(FVector4(FVector(100.0f, 0.0f, 100.0f), 1.0f));
    EXPECT_NEAR(Top.Y / Top.W, 1.0f, 1e-5f);
    // Aspect 2: the right edge is twice as wide, so y = 200 maps to NDC x = 1.
    FVector4 Right = P.TransformVector4(FVector4(FVector(100.0f, 100.0f, 0.0f), 1.0f));
    EXPECT_NEAR(Right.X / Right.W, 0.5f, 1e-5f);
}

TEST(Matrix, TransformVector4RowAccess) {
    FMatrix A = FMatrix::MakeTranslation(FVector(1.0f, 2.0f, 3.0f));
    EXPECT_EQ(A.GetRow(0), FVector4(1.0f, 0.0f, 0.0f, 1.0f));
    const FVector4 R = A.TransformVector4(FVector4(0.0f, 0.0f, 0.0f, 1.0f));
    EXPECT_EQ(R, FVector4(1.0f, 2.0f, 3.0f, 1.0f));
}

// ---------------------------------------------------------------- FTransform

TEST(Transform, DefaultIsIdentity) {
    const FTransform T;
    ExpectVec(T.TransformPosition(FVector(1.0f, 2.0f, 3.0f)), FVector(1.0f, 2.0f, 3.0f));
    EXPECT_TRUE(T.ToMatrix().Equals(FMatrix()));
}

TEST(Transform, ScaleThenRotateThenTranslate) {
    const FTransform T(FRotator(0.0f, 90.0f, 0.0f), FVector(100.0f, 0.0f, 0.0f), FVector(2.0f));
    // (1,0,0) * 2 = (2,0,0), yaw 90 -> (0,2,0), + (100,0,0)
    ExpectVec(T.TransformPosition(FVector(1.0f, 0.0f, 0.0f)), FVector(100.0f, 2.0f, 0.0f));
    ExpectVec(T.TransformVector(FVector(1.0f, 0.0f, 0.0f)), FVector(0.0f, 2.0f, 0.0f));
}

TEST(Transform, MatchesMatrix) {
    const FTransform T(FRotator(10.0f, 50.0f, -20.0f), FVector(5.0f, -6.0f, 7.0f), FVector(1.0f, 2.0f, 3.0f));
    const FMatrix M = T.ToMatrix();
    const FVector P(3.0f, 4.0f, -5.0f);
    ExpectVec(M.TransformPosition(P), T.TransformPosition(P), 1e-3f);
    ExpectVec(M.TransformVector(P), T.TransformVector(P), 1e-3f);
}

TEST(Transform, InverseTransformPositionIsExact) {
    const FTransform T(FRotator(10.0f, 50.0f, -20.0f), FVector(5.0f, -6.0f, 7.0f), FVector(1.0f, 2.0f, 3.0f));
    const FVector P(3.0f, 4.0f, -5.0f);
    ExpectVec(T.InverseTransformPosition(T.TransformPosition(P)), P, 1e-3f);
    ExpectVec(T.InverseTransformVector(T.TransformVector(P)), P, 1e-3f);
}

TEST(Transform, InverseWithUniformScale) {
    const FTransform T(FRotator(30.0f, -60.0f, 10.0f), FVector(10.0f, 20.0f, 30.0f), FVector(2.0f));
    const FTransform Inv = T.Inverse();
    const FVector P(1.0f, 2.0f, 3.0f);
    ExpectVec(Inv.TransformPosition(T.TransformPosition(P)), P, 1e-3f);
    EXPECT_TRUE((T * Inv).Equals(FTransform(), 1e-3f));
}

TEST(Transform, CompositionAppliesRightOperandFirst) {
    const FTransform Local(FQuat::Identity, FVector(10.0f, 0.0f, 0.0f));
    const FTransform Parent(FRotator(0.0f, 90.0f, 0.0f), FVector(0.0f, 0.0f, 100.0f), FVector(1.0f));
    const FTransform World = Parent * Local;
    // Local origin (10,0,0) is rotated by the parent's yaw to (0,10,0) and lifted by 100.
    ExpectVec(World.TransformPosition(FVector::ZeroVector), FVector(0.0f, 10.0f, 100.0f));
    const FVector P(1.0f, 2.0f, 3.0f);
    ExpectVec(World.TransformPosition(P), Parent.TransformPosition(Local.TransformPosition(P)), 1e-3f);
}

TEST(Transform, CompositionMatchesMatrixProduct) {
    const FTransform A(FRotator(10.0f, 20.0f, 30.0f), FVector(1.0f, 2.0f, 3.0f), FVector(2.0f));
    const FTransform B(FRotator(-30.0f, 40.0f, 5.0f), FVector(-4.0f, 5.0f, 6.0f), FVector(1.5f));
    EXPECT_TRUE((A * B).ToMatrix().Equals(A.ToMatrix() * B.ToMatrix(), 1e-3f));
}

TEST(Transform, GettersAndEquals) {
    const FTransform T(FQuat::Identity, FVector(1.0f, 2.0f, 3.0f), FVector(2.0f));
    EXPECT_EQ(T.GetLocation(), FVector(1.0f, 2.0f, 3.0f));
    EXPECT_EQ(T.GetScale3D(), FVector(2.0f));
    EXPECT_EQ(T.GetRotation(), FQuat::Identity);
    EXPECT_TRUE(T.Rotator().Equals(FRotator()));
    EXPECT_TRUE(T.Equals(T));
    EXPECT_FALSE(T.Equals(FTransform()));
}

// ---------------------------------------------------------------- Colors

TEST(Color, DefaultsAndEquality) {
    EXPECT_EQ(FColor(), FColor(0, 0, 0, 255));
    EXPECT_NE(FColor(1, 2, 3), FColor(1, 2, 4));
    EXPECT_EQ(FLinearColor(), FLinearColor(0.0f, 0.0f, 0.0f, 1.0f));
}

TEST(Color, LinearArithmetic) {
    const FLinearColor A(0.1f, 0.2f, 0.3f, 1.0f);
    const FLinearColor B(0.4f, 0.5f, 0.6f, 0.5f);
    EXPECT_TRUE((A + B).Equals(FLinearColor(0.5f, 0.7f, 0.9f, 1.5f)));
    EXPECT_TRUE((B - A).Equals(FLinearColor(0.3f, 0.3f, 0.3f, -0.5f)));
    EXPECT_TRUE((A * B).Equals(FLinearColor(0.04f, 0.1f, 0.18f, 0.5f)));
    EXPECT_TRUE((A * 2.0f).Equals(FLinearColor(0.2f, 0.4f, 0.6f, 2.0f)));
    EXPECT_TRUE(FLinearColor::Lerp(FLinearColor::Black, FLinearColor::White, 0.5f)
                    .Equals(FLinearColor(0.5f, 0.5f, 0.5f, 1.0f)));
}

TEST(Color, Luminance) {
    EXPECT_NEAR(FLinearColor::White.GetLuminance(), 1.0f, 1e-5f);
    EXPECT_FLOAT_EQ(FLinearColor::Black.GetLuminance(), 0.0f);
    EXPECT_GT(FLinearColor::Green.GetLuminance(), FLinearColor::Red.GetLuminance());
    EXPECT_GT(FLinearColor::Red.GetLuminance(), FLinearColor::Blue.GetLuminance());
}

TEST(Color, SrgbEndpointsAndMidpoint) {
    EXPECT_FLOAT_EQ(FLinearColor::SRGBToLinear(0.0f), 0.0f);
    EXPECT_NEAR(FLinearColor::SRGBToLinear(1.0f), 1.0f, 1e-6f);
    EXPECT_NEAR(FLinearColor::LinearToSRGB(1.0f), 1.0f, 1e-6f);
    EXPECT_NEAR(FLinearColor::SRGBToLinear(0.5f), 0.2140f, 1e-3f);
    EXPECT_NEAR(FLinearColor::LinearToSRGB(0.5f), 0.7354f, 1e-3f);
    // Out-of-range input is clamped.
    EXPECT_NEAR(FLinearColor::LinearToSRGB(5.0f), 1.0f, 1e-6f);
    EXPECT_FLOAT_EQ(FLinearColor::SRGBToLinear(-1.0f), 0.0f);
}

TEST(Color, FColorRoundTripEveryByteValue) {
    for (int32 V = 0; V <= 255; ++V) {
        const FColor In(static_cast<uint8>(V), static_cast<uint8>(255 - V), static_cast<uint8>(V / 2), 255);
        EXPECT_EQ(In.ToLinear().ToFColor(), In) << "value " << V;
    }
}

TEST(Color, ToFColorClampsAndKeepsAlphaLinear) {
    EXPECT_EQ(FLinearColor(2.0f, -1.0f, 0.0f, 1.0f).ToFColor(), FColor(255, 0, 0, 255));
    EXPECT_EQ(FLinearColor(0.5f, 0.5f, 0.5f, 0.5f).ToFColor(false), FColor(128, 128, 128, 128));
    EXPECT_EQ(FLinearColor(0.5f, 0.5f, 0.5f, 0.5f).ToFColor(true).A, 128);
    EXPECT_NEAR(static_cast<float>(FLinearColor(0.5f, 0.5f, 0.5f).ToFColor().R), 188.0f, 1.0f);
    EXPECT_NEAR(FColor(0, 0, 0, 128).ToLinear().A, 128.0f / 255.0f, 1e-6f);
}

TEST(Color, Hash) {
    EXPECT_EQ(GetTypeHash(FColor(1, 2, 3, 4)), GetTypeHash(FColor(1, 2, 3, 4)));
    EXPECT_NE(GetTypeHash(FColor(1, 2, 3, 4)), GetTypeHash(FColor(4, 3, 2, 1)));
    EXPECT_EQ(GetTypeHash(FLinearColor::Red), GetTypeHash(FLinearColor(1.0f, 0.0f, 0.0f, 1.0f)));
}

// ---------------------------------------------------------------- Plane, Box, Sphere

TEST(Plane, SignedDistance) {
    const FPlane P = FPlane::FromPointNormal(FVector(0.0f, 0.0f, 5.0f), FVector(0.0f, 0.0f, 10.0f));
    EXPECT_FLOAT_EQ(P.PlaneDot(FVector(0.0f, 0.0f, 8.0f)), 3.0f);
    EXPECT_FLOAT_EQ(P.PlaneDot(FVector(7.0f, 7.0f, 5.0f)), 0.0f);
    EXPECT_FLOAT_EQ(P.PlaneDot(FVector(0.0f, 0.0f, 1.0f)), -4.0f);
}

TEST(Plane, NormalizeScalesDistanceToo) {
    FPlane P(FVector(0.0f, 0.0f, 2.0f), -10.0f);
    ASSERT_TRUE(P.Normalize());
    EXPECT_FLOAT_EQ(P.Normal.Z, 1.0f);
    EXPECT_FLOAT_EQ(P.D, -5.0f);
    FPlane Degenerate(FVector::ZeroVector, 1.0f);
    EXPECT_FALSE(Degenerate.Normalize());
}

TEST(Box, InvalidUntilPointAdded) {
    FBox Box;
    EXPECT_FALSE(Box.bIsValid);
    EXPECT_FALSE(Box.IsInside(FVector::ZeroVector));
    Box += FVector(1.0f, 2.0f, 3.0f);
    EXPECT_TRUE(Box.bIsValid);
    EXPECT_EQ(Box.Min, Box.Max);
    Box += FVector(-1.0f, 5.0f, 0.0f);
    EXPECT_EQ(Box.Min, FVector(-1.0f, 2.0f, 0.0f));
    EXPECT_EQ(Box.Max, FVector(1.0f, 5.0f, 3.0f));
    Box.Init();
    EXPECT_FALSE(Box.bIsValid);
}

TEST(Box, CenterExtentSize) {
    const FBox Box(FVector(0.0f, 0.0f, 0.0f), FVector(10.0f, 20.0f, 30.0f));
    EXPECT_EQ(Box.GetCenter(), FVector(5.0f, 10.0f, 15.0f));
    EXPECT_EQ(Box.GetExtent(), FVector(5.0f, 10.0f, 15.0f));
    EXPECT_EQ(Box.GetSize(), FVector(10.0f, 20.0f, 30.0f));
    const FBox FromCE = FBox::FromCenterExtent(FVector(5.0f, 10.0f, 15.0f), FVector(5.0f, 10.0f, 15.0f));
    EXPECT_EQ(FromCE.Min, Box.Min);
    EXPECT_EQ(FromCE.Max, Box.Max);
}

TEST(Box, AddBoxIgnoresInvalid) {
    FBox A(FVector(0.0f), FVector(1.0f));
    A += FBox();
    EXPECT_EQ(A.Max, FVector(1.0f));
    A += FBox(FVector(-2.0f), FVector(0.5f));
    EXPECT_EQ(A.Min, FVector(-2.0f));
    EXPECT_EQ(A.Max, FVector(1.0f));
}

TEST(Box, InsideIncludesBorder) {
    const FBox Box(FVector(-1.0f), FVector(1.0f));
    EXPECT_TRUE(Box.IsInside(FVector(0.0f)));
    EXPECT_TRUE(Box.IsInside(FVector(1.0f, 1.0f, 1.0f)));
    EXPECT_FALSE(Box.IsInside(FVector(1.001f, 0.0f, 0.0f)));
}

TEST(Box, IntersectOverlapTouchAndMiss) {
    const FBox A(FVector(0.0f), FVector(2.0f));
    EXPECT_TRUE(A.Intersect(FBox(FVector(1.0f), FVector(3.0f))));
    EXPECT_TRUE(A.Intersect(FBox(FVector(2.0f), FVector(3.0f))));  // touching corner
    EXPECT_FALSE(A.Intersect(FBox(FVector(2.1f, 0.0f, 0.0f), FVector(3.0f))));
    EXPECT_FALSE(A.Intersect(FBox()));
}

TEST(Box, ExpandAndClosestPoint) {
    const FBox Box(FVector(0.0f), FVector(2.0f));
    const FBox Bigger = Box.ExpandBy(1.0f);
    EXPECT_EQ(Bigger.Min, FVector(-1.0f));
    EXPECT_EQ(Bigger.Max, FVector(3.0f));
    EXPECT_EQ(Box.GetClosestPoint(FVector(5.0f, 1.0f, -3.0f)), FVector(2.0f, 1.0f, 0.0f));
    EXPECT_FLOAT_EQ(Box.ComputeSquaredDistanceToPoint(FVector(5.0f, 1.0f, -3.0f)), 18.0f);
    EXPECT_FLOAT_EQ(Box.ComputeSquaredDistanceToPoint(FVector(1.0f)), 0.0f);
}

TEST(Box, TransformByRotatedCube) {
    const FBox Box(FVector(-1.0f), FVector(1.0f));
    const FMatrix Rot = FMatrix::MakeRotation(FQuat::FromAxisAngle(FVector::UpVector, FMath::PI * 0.25f));
    const FBox Out = Box.TransformBy(Rot);
    EXPECT_NEAR(Out.Max.X, 1.41421f, 1e-4f);
    EXPECT_NEAR(Out.Min.Y, -1.41421f, 1e-4f);
    EXPECT_NEAR(Out.Max.Z, 1.0f, 1e-5f);
    const FBox Moved = Box.TransformBy(FMatrix::MakeTranslation(FVector(10.0f, 0.0f, 0.0f)));
    EXPECT_EQ(Moved.Min, FVector(9.0f, -1.0f, -1.0f));
    EXPECT_FALSE(FBox().TransformBy(Rot).bIsValid);
}

TEST(Sphere, PointAndSphereTests) {
    const FSphere S(FVector(0.0f), 2.0f);
    EXPECT_TRUE(S.IsInside(FVector(1.0f, 1.0f, 1.0f)));
    EXPECT_TRUE(S.IsInside(FVector(2.0f, 0.0f, 0.0f)));
    EXPECT_FALSE(S.IsInside(FVector(2.1f, 0.0f, 0.0f)));
    EXPECT_TRUE(S.Intersects(FSphere(FVector(3.0f, 0.0f, 0.0f), 1.0f)));  // touching
    EXPECT_FALSE(S.Intersects(FSphere(FVector(3.1f, 0.0f, 0.0f), 1.0f)));
}

TEST(Sphere, BoxTests) {
    const FSphere S(FVector(0.0f), 1.0f);
    EXPECT_TRUE(S.Intersects(FBox(FVector(0.5f, -1.0f, -1.0f), FVector(3.0f, 1.0f, 1.0f))));
    EXPECT_FALSE(S.Intersects(FBox(FVector(1.1f, -1.0f, -1.0f), FVector(3.0f, 1.0f, 1.0f))));
    EXPECT_FALSE(S.Intersects(FBox()));
    const FSphere Around(FBox(FVector(-1.0f), FVector(1.0f)));
    EXPECT_EQ(Around.Center, FVector::ZeroVector);
    EXPECT_NEAR(Around.Radius, 1.73205f, 1e-4f);
}

// ---------------------------------------------------------------- FRay

TEST(Ray, DirectionIsNormalized) {
    const FRay R(FVector(1.0f, 2.0f, 3.0f), FVector(0.0f, 0.0f, 10.0f));
    EXPECT_TRUE(R.Direction.Equals(FVector::UpVector));
    ExpectVec(R.GetPoint(5.0f), FVector(1.0f, 2.0f, 8.0f));
    EXPECT_EQ(FRay(FVector::ZeroVector, FVector::ZeroVector).Direction, FVector::ForwardVector);
}

TEST(Ray, HitsBox) {
    const FBox Box(FVector(-1.0f), FVector(1.0f));
    float T = -1.0f;
    ASSERT_TRUE(FRay(FVector(-10.0f, 0.0f, 0.0f), FVector::ForwardVector).IntersectBox(Box, T));
    EXPECT_NEAR(T, 9.0f, 1e-5f);
    ASSERT_TRUE(FRay(FVector(0.0f, 0.0f, 10.0f), -FVector::UpVector).IntersectBox(Box, T));
    EXPECT_NEAR(T, 9.0f, 1e-5f);
}

TEST(Ray, BoxMissAndParallelMiss) {
    const FBox Box(FVector(-1.0f), FVector(1.0f));
    float T = 0.0f;
    EXPECT_FALSE(FRay(FVector(-10.0f, 5.0f, 0.0f), FVector::ForwardVector).IntersectBox(Box, T));
    EXPECT_FALSE(FRay(FVector(10.0f, 0.0f, 0.0f), FVector::ForwardVector).IntersectBox(Box, T));  // behind
    EXPECT_FALSE(FRay(FVector(-10.0f, 0.0f, 0.0f), FVector::ForwardVector).IntersectBox(FBox(), T));
}

TEST(Ray, OriginInsideBoxGivesZero) {
    float T = -1.0f;
    ASSERT_TRUE(FRay(FVector::ZeroVector, FVector(1.0f, 1.0f, 0.0f))
                    .IntersectBox(FBox(FVector(-1.0f), FVector(1.0f)), T));
    EXPECT_FLOAT_EQ(T, 0.0f);
}

TEST(Ray, DiagonalHitOnBox) {
    float T = 0.0f;
    const FRay R(FVector(-5.0f, -5.0f, 0.0f), FVector(1.0f, 1.0f, 0.0f));
    ASSERT_TRUE(R.IntersectBox(FBox(FVector(-1.0f), FVector(1.0f)), T));
    ExpectVec(R.GetPoint(T), FVector(-1.0f, -1.0f, 0.0f), 1e-4f);
}

TEST(Ray, HitsSphere) {
    const FSphere S(FVector::ZeroVector, 1.0f);
    float T = 0.0f;
    ASSERT_TRUE(FRay(FVector(-10.0f, 0.0f, 0.0f), FVector::ForwardVector).IntersectSphere(S, T));
    EXPECT_NEAR(T, 9.0f, 1e-5f);
    ASSERT_TRUE(FRay(FVector::ZeroVector, FVector::UpVector).IntersectSphere(S, T));  // from inside
    EXPECT_NEAR(T, 1.0f, 1e-5f);
    EXPECT_FALSE(FRay(FVector(-10.0f, 2.0f, 0.0f), FVector::ForwardVector).IntersectSphere(S, T));
    EXPECT_FALSE(FRay(FVector(10.0f, 0.0f, 0.0f), FVector::ForwardVector).IntersectSphere(S, T));
}

TEST(Ray, HitsPlane) {
    const FPlane Floor = FPlane::FromPointNormal(FVector(0.0f, 0.0f, 5.0f), FVector::UpVector);
    float T = 0.0f;
    ASSERT_TRUE(FRay(FVector::ZeroVector, FVector::UpVector).IntersectPlane(Floor, T));
    EXPECT_NEAR(T, 5.0f, 1e-5f);
    EXPECT_FALSE(FRay(FVector::ZeroVector, -FVector::UpVector).IntersectPlane(Floor, T));
    EXPECT_FALSE(FRay(FVector::ZeroVector, FVector::ForwardVector).IntersectPlane(Floor, T));
    ASSERT_TRUE(FRay(FVector(0.0f, 0.0f, 10.0f), -FVector::UpVector).IntersectPlane(Floor, T));
    EXPECT_NEAR(T, 5.0f, 1e-5f);
}

// ---------------------------------------------------------------- FFrustum

namespace {
FFrustum MakeTestFrustum() {
    // Camera at the origin looking along +X, 90 degree vertical FOV, aspect 1, near 10, far 1000.
    return FFrustum::FromViewProjection(FMatrix::MakePerspective(FMath::HALF_PI, 1.0f, 10.0f, 1000.0f));
}
}  // namespace

TEST(Frustum, ContainsPoint) {
    const FFrustum F = MakeTestFrustum();
    EXPECT_TRUE(F.ContainsPoint(FVector(100.0f, 0.0f, 0.0f)));
    EXPECT_TRUE(F.ContainsPoint(FVector(100.0f, 50.0f, -50.0f)));
    EXPECT_FALSE(F.ContainsPoint(FVector(5.0f, 0.0f, 0.0f)));      // before near
    EXPECT_FALSE(F.ContainsPoint(FVector(2000.0f, 0.0f, 0.0f)));   // beyond far
    EXPECT_FALSE(F.ContainsPoint(FVector(100.0f, 200.0f, 0.0f)));  // right of the view
    EXPECT_FALSE(F.ContainsPoint(FVector(100.0f, -200.0f, 0.0f)));
    EXPECT_FALSE(F.ContainsPoint(FVector(100.0f, 0.0f, 200.0f)));
    EXPECT_FALSE(F.ContainsPoint(FVector(-100.0f, 0.0f, 0.0f)));   // behind the camera
}

TEST(Frustum, PlaneNormalsAreUnitAndPointInward) {
    const FFrustum F = MakeTestFrustum();
    for (const FPlane& P : F.Planes) {
        EXPECT_NEAR(P.Normal.Size(), 1.0f, 1e-5f);
        EXPECT_GT(P.PlaneDot(FVector(100.0f, 0.0f, 0.0f)), 0.0f);
    }
}

TEST(Frustum, SphereTests) {
    const FFrustum F = MakeTestFrustum();
    EXPECT_TRUE(F.IntersectsSphere(FSphere(FVector(100.0f, 0.0f, 0.0f), 5.0f)));
    // Center is 35 cm outside the right plane: radius 60 reaches in, radius 30 does not.
    EXPECT_TRUE(F.IntersectsSphere(FSphere(FVector(100.0f, 150.0f, 0.0f), 60.0f)));
    EXPECT_FALSE(F.IntersectsSphere(FSphere(FVector(100.0f, 150.0f, 0.0f), 30.0f)));
    EXPECT_FALSE(F.IntersectsSphere(FSphere(FVector(-500.0f, 0.0f, 0.0f), 10.0f)));
}

TEST(Frustum, BoxTests) {
    const FFrustum F = MakeTestFrustum();
    EXPECT_TRUE(F.IntersectsBox(FBox(FVector(90.0f, -10.0f, -10.0f), FVector(110.0f, 10.0f, 10.0f))));
    EXPECT_TRUE(F.IntersectsBox(FBox(FVector(90.0f, 95.0f, -5.0f), FVector(110.0f, 120.0f, 5.0f))));
    EXPECT_FALSE(F.IntersectsBox(FBox(FVector(90.0f, 150.0f, -5.0f), FVector(110.0f, 200.0f, 5.0f))));
    EXPECT_FALSE(F.IntersectsBox(FBox(FVector(2000.0f, -5.0f, -5.0f), FVector(2100.0f, 5.0f, 5.0f))));
    EXPECT_FALSE(F.IntersectsBox(FBox()));
    // A box that contains the whole frustum volume near the camera still intersects.
    EXPECT_TRUE(F.IntersectsBox(FBox(FVector(-5000.0f), FVector(5000.0f))));
}

TEST(Frustum, MovedCamera) {
    // Same projection but the camera sits at X = 500 looking along -X (yaw 180).
    const FTransform CameraToWorld(FRotator(0.0f, 180.0f, 0.0f), FVector(500.0f, 0.0f, 0.0f));
    const FMatrix View = CameraToWorld.ToMatrix().Inverse();
    const FMatrix VP = FMatrix::MakePerspective(FMath::HALF_PI, 1.0f, 10.0f, 1000.0f) * View;
    const FFrustum F = FFrustum::FromViewProjection(VP);
    EXPECT_TRUE(F.ContainsPoint(FVector(400.0f, 0.0f, 0.0f)));
    EXPECT_FALSE(F.ContainsPoint(FVector(600.0f, 0.0f, 0.0f)));
    EXPECT_FALSE(F.ContainsPoint(FVector(-600.0f, 0.0f, 0.0f)));  // farther than 1000 along -X
}

// ---------------------------------------------------------------- FFloatCurve

TEST(Curve, EmptyCurve) {
    const FFloatCurve C;
    EXPECT_TRUE(C.IsEmpty());
    EXPECT_FLOAT_EQ(C.Eval(1.0f), 0.0f);
    EXPECT_FLOAT_EQ(C.Eval(1.0f, 7.0f), 7.0f);
    float Lo = 0.0f;
    float Hi = 0.0f;
    EXPECT_FALSE(C.GetTimeRange(Lo, Hi));
}

TEST(Curve, KeysStaySorted) {
    FFloatCurve C;
    EXPECT_EQ(C.AddKey(2.0f, 20.0f), 0);
    EXPECT_EQ(C.AddKey(0.0f, 0.0f), 0);
    EXPECT_EQ(C.AddKey(1.0f, 10.0f), 1);
    ASSERT_EQ(C.GetNumKeys(), 3);
    EXPECT_FLOAT_EQ(C.GetKey(0).Time, 0.0f);
    EXPECT_FLOAT_EQ(C.GetKey(1).Time, 1.0f);
    EXPECT_FLOAT_EQ(C.GetKey(2).Time, 2.0f);
    float Lo = 0.0f;
    float Hi = 0.0f;
    ASSERT_TRUE(C.GetTimeRange(Lo, Hi));
    EXPECT_FLOAT_EQ(Lo, 0.0f);
    EXPECT_FLOAT_EQ(Hi, 2.0f);
}

TEST(Curve, SameTimeOverwrites) {
    FFloatCurve C;
    C.AddKey(1.0f, 5.0f);
    EXPECT_EQ(C.AddKey(1.0f, 9.0f), 0);
    EXPECT_EQ(C.GetNumKeys(), 1);
    EXPECT_FLOAT_EQ(C.GetKey(0).Value, 9.0f);
}

TEST(Curve, LinearInterpolationAndClamping) {
    FFloatCurve C;
    C.AddKey(0.0f, 0.0f);
    C.AddKey(1.0f, 10.0f);
    C.AddKey(2.0f, 0.0f);
    EXPECT_FLOAT_EQ(C.Eval(0.5f), 5.0f);
    EXPECT_FLOAT_EQ(C.Eval(1.0f), 10.0f);
    EXPECT_FLOAT_EQ(C.Eval(1.5f), 5.0f);
    EXPECT_FLOAT_EQ(C.Eval(-3.0f), 0.0f);
    EXPECT_FLOAT_EQ(C.Eval(99.0f), 0.0f);
}

TEST(Curve, SingleKeyIsConstant) {
    FFloatCurve C;
    C.AddKey(5.0f, 3.0f);
    EXPECT_FLOAT_EQ(C.Eval(-10.0f), 3.0f);
    EXPECT_FLOAT_EQ(C.Eval(5.0f), 3.0f);
    EXPECT_FLOAT_EQ(C.Eval(10.0f), 3.0f);
}

TEST(Curve, ConstantStepInterpolation) {
    FFloatCurve C;
    C.AddKey(0.0f, 1.0f, ECurveInterp::Constant);
    C.AddKey(1.0f, 2.0f, ECurveInterp::Constant);
    C.AddKey(2.0f, 3.0f);
    EXPECT_FLOAT_EQ(C.Eval(0.99f), 1.0f);
    EXPECT_FLOAT_EQ(C.Eval(1.0f), 2.0f);
    EXPECT_FLOAT_EQ(C.Eval(1.99f), 2.0f);
    EXPECT_FLOAT_EQ(C.Eval(2.0f), 3.0f);
}

TEST(Curve, MixedModesPerSegment) {
    FFloatCurve C;
    C.AddKey(0.0f, 0.0f, ECurveInterp::Constant);
    C.AddKey(1.0f, 10.0f, ECurveInterp::Linear);
    C.AddKey(2.0f, 20.0f);
    EXPECT_FLOAT_EQ(C.Eval(0.5f), 0.0f);   // step segment
    EXPECT_FLOAT_EQ(C.Eval(1.5f), 15.0f);  // linear segment
}

TEST(Curve, CubicWithAutoTangents) {
    FFloatCurve C;
    C.AddKey(0.0f, 0.0f, ECurveInterp::Cubic);
    C.AddKey(1.0f, 1.0f, ECurveInterp::Cubic);
    C.AddKey(2.0f, 4.0f, ECurveInterp::Cubic);
    C.AutoSetTangents();
    EXPECT_FLOAT_EQ(C.GetKey(0).LeaveTangent, 0.0f);
    EXPECT_FLOAT_EQ(C.GetKey(1).ArriveTangent, 2.0f);
    EXPECT_FLOAT_EQ(C.GetKey(2).ArriveTangent, 0.0f);
    EXPECT_FLOAT_EQ(C.Eval(1.0f), 1.0f);
    EXPECT_FLOAT_EQ(C.Eval(2.0f), 4.0f);
    EXPECT_NEAR(C.Eval(1.5f), 2.75f, 1e-5f);
}

TEST(Curve, CubicSegmentIsSmoothAtKeys) {
    FFloatCurve C;
    C.AddKey(0.0f, 0.0f, ECurveInterp::Cubic);
    C.AddKey(1.0f, 10.0f, ECurveInterp::Cubic);
    C.AddKey(2.0f, 0.0f, ECurveInterp::Cubic);
    C.AutoSetTangents();
    // Symmetric curve with flat ends: halfway between keys the value is exactly 5.
    EXPECT_NEAR(C.Eval(0.5f), 5.0f, 1e-5f);
    EXPECT_NEAR(C.Eval(1.5f), 5.0f, 1e-5f);
    // Tangent at the middle key is 0, so values just next to it stay close to 10.
    EXPECT_GT(C.Eval(0.99f), 9.9f);
    EXPECT_GT(C.Eval(1.01f), 9.9f);
}

TEST(Curve, ExplicitTangents) {
    FFloatCurve C;
    C.AddKey(0.0f, 0.0f, ECurveInterp::Cubic);
    C.AddKey(1.0f, 0.0f, ECurveInterp::Cubic);
    C.SetKeyTangents(0, 0.0f, 4.0f);  // leaves going up
    C.SetKeyTangents(1, 0.0f, 0.0f);
    EXPECT_GT(C.Eval(0.25f), 0.0f);
    EXPECT_NEAR(C.Eval(1.0f), 0.0f, 1e-6f);
}

TEST(Curve, ManyKeysEvaluateEveryInterval) {
    FFloatCurve C;
    for (int32 I = 0; I <= 20; ++I) {
        C.AddKey(static_cast<float>(I), static_cast<float>(I * I));
    }
    ASSERT_EQ(C.GetNumKeys(), 21);
    for (int32 I = 0; I <= 20; ++I) {
        EXPECT_FLOAT_EQ(C.Eval(static_cast<float>(I)), static_cast<float>(I * I)) << "key " << I;
    }
    EXPECT_FLOAT_EQ(C.Eval(19.5f), 0.5f * (19.0f * 19.0f + 20.0f * 20.0f));
}
