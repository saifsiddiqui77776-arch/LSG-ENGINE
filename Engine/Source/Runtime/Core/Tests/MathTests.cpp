#include <gtest/gtest.h>

#include <limits>

#include "Containers/Map.h"
#include "Math/MathUtils.h"
#include "Math/Vector.h"

TEST(Math, ConstantsAreConsistent) {
    EXPECT_FLOAT_EQ(FMath::TWO_PI, 2.0f * FMath::PI);
    EXPECT_FLOAT_EQ(FMath::HALF_PI, 0.5f * FMath::PI);
    EXPECT_LT(FMath::SMALL_NUMBER, FMath::KINDA_SMALL_NUMBER);
}

TEST(Math, AbsMinMaxClamp) {
    EXPECT_EQ(FMath::Abs(-5), 5);
    EXPECT_FLOAT_EQ(FMath::Abs(-2.5f), 2.5f);
    EXPECT_EQ(FMath::Min(3, 7), 3);
    EXPECT_EQ(FMath::Max(3, 7), 7);
    EXPECT_EQ(FMath::Clamp(15, 0, 10), 10);
    EXPECT_EQ(FMath::Clamp(-5, 0, 10), 0);
    EXPECT_EQ(FMath::Clamp(5, 0, 10), 5);
}

TEST(Math, SquareAndSign) {
    EXPECT_EQ(FMath::Square(-4), 16);
    EXPECT_EQ(FMath::Sign(-9), -1);
    EXPECT_EQ(FMath::Sign(0), 0);
    EXPECT_EQ(FMath::Sign(9), 1);
}

TEST(Math, LerpEndpointsAndMiddle) {
    EXPECT_FLOAT_EQ(FMath::Lerp(10.0f, 20.0f, 0.0f), 10.0f);
    EXPECT_FLOAT_EQ(FMath::Lerp(10.0f, 20.0f, 1.0f), 20.0f);
    EXPECT_FLOAT_EQ(FMath::Lerp(10.0f, 20.0f, 0.5f), 15.0f);
}

TEST(Math, DegreesRadiansRoundTrip) {
    EXPECT_NEAR(FMath::DegreesToRadians(180.0f), FMath::PI, 1e-6f);
    EXPECT_NEAR(FMath::RadiansToDegrees(FMath::HALF_PI), 90.0f, 1e-4f);
    EXPECT_NEAR(FMath::RadiansToDegrees(FMath::DegreesToRadians(37.0f)), 37.0f, 1e-4f);
}

TEST(Math, NearlyEqualAndZero) {
    EXPECT_TRUE(FMath::IsNearlyEqual(1.0f, 1.00005f));
    EXPECT_FALSE(FMath::IsNearlyEqual(1.0f, 1.01f));
    EXPECT_TRUE(FMath::IsNearlyEqual(1.0f, 1.01f, 0.1f));
    EXPECT_TRUE(FMath::IsNearlyZero(0.00001f));
    EXPECT_FALSE(FMath::IsNearlyZero(0.01f));
}

TEST(Math, MappedRangeClamped) {
    EXPECT_FLOAT_EQ(FMath::GetMappedRangeClamped(0.0f, 10.0f, 0.0f, 100.0f, 5.0f), 50.0f);
    EXPECT_FLOAT_EQ(FMath::GetMappedRangeClamped(0.0f, 10.0f, 0.0f, 100.0f, -5.0f), 0.0f);
    EXPECT_FLOAT_EQ(FMath::GetMappedRangeClamped(0.0f, 10.0f, 0.0f, 100.0f, 50.0f), 100.0f);
    // Empty input range must not divide by zero.
    EXPECT_FLOAT_EQ(FMath::GetMappedRangeClamped(3.0f, 3.0f, 7.0f, 9.0f, 3.0f), 7.0f);
}

TEST(Math, SqrtPowFmod) {
    EXPECT_FLOAT_EQ(FMath::Sqrt(9.0f), 3.0f);
    EXPECT_NEAR(FMath::InvSqrt(4.0f), 0.5f, 1e-6f);
    EXPECT_FLOAT_EQ(FMath::Pow(2.0f, 10.0f), 1024.0f);
    EXPECT_FLOAT_EQ(FMath::Fmod(7.5f, 2.0f), 1.5f);
}

TEST(Math, Trigonometry) {
    EXPECT_NEAR(FMath::Sin(FMath::HALF_PI), 1.0f, 1e-6f);
    EXPECT_NEAR(FMath::Cos(FMath::PI), -1.0f, 1e-6f);
    EXPECT_NEAR(FMath::Tan(FMath::PI * 0.25f), 1.0f, 1e-5f);
    EXPECT_NEAR(FMath::Atan2(1.0f, 1.0f), FMath::PI * 0.25f, 1e-6f);
}

TEST(Math, AsinAcosClampTheirInput) {
    EXPECT_NEAR(FMath::Asin(2.0f), FMath::HALF_PI, 1e-6f);
    EXPECT_NEAR(FMath::Acos(-2.0f), FMath::PI, 1e-6f);
    EXPECT_FALSE(FMath::IsNaN(FMath::Acos(1.0000001f)));
}

TEST(Math, FloorCeilRound) {
    EXPECT_EQ(FMath::FloorToInt(-1.5f), -2);
    EXPECT_EQ(FMath::FloorToInt(1.5f), 1);
    EXPECT_EQ(FMath::CeilToInt(-1.5f), -1);
    EXPECT_EQ(FMath::CeilToInt(1.2f), 2);
    EXPECT_EQ(FMath::RoundToInt(2.5f), 3);
    EXPECT_EQ(FMath::RoundToInt(-2.5f), -3);
    EXPECT_EQ(FMath::RoundToInt(2.4f), 2);
    EXPECT_FLOAT_EQ(FMath::Floor(2.7f), 2.0f);
    EXPECT_FLOAT_EQ(FMath::Ceil(2.1f), 3.0f);
}

TEST(Math, FracIsAlwaysPositive) {
    EXPECT_NEAR(FMath::Frac(1.25f), 0.25f, 1e-6f);
    EXPECT_NEAR(FMath::Frac(-0.25f), 0.75f, 1e-6f);
}

TEST(Math, NaNAndFinite) {
    const float Nan = std::numeric_limits<float>::quiet_NaN();
    const float Inf = std::numeric_limits<float>::infinity();
    EXPECT_TRUE(FMath::IsNaN(Nan));
    EXPECT_FALSE(FMath::IsNaN(1.0f));
    EXPECT_FALSE(FMath::IsFinite(Nan));
    EXPECT_FALSE(FMath::IsFinite(Inf));
    EXPECT_TRUE(FMath::IsFinite(1.0f));
}

TEST(Vector, DefaultIsZeroAndConstants) {
    const FVector V;
    EXPECT_TRUE(V.IsZero());
    EXPECT_EQ(FVector::ZeroVector, FVector(0.0f, 0.0f, 0.0f));
    EXPECT_EQ(FVector::OneVector, FVector(1.0f));
    EXPECT_EQ(FVector::ForwardVector, FVector(1.0f, 0.0f, 0.0f));
    EXPECT_EQ(FVector::RightVector, FVector(0.0f, 1.0f, 0.0f));
    EXPECT_EQ(FVector::UpVector, FVector(0.0f, 0.0f, 1.0f));
}

TEST(Vector, Arithmetic) {
    const FVector A(1.0f, 2.0f, 3.0f);
    const FVector B(4.0f, 5.0f, 6.0f);
    EXPECT_EQ(A + B, FVector(5.0f, 7.0f, 9.0f));
    EXPECT_EQ(B - A, FVector(3.0f, 3.0f, 3.0f));
    EXPECT_EQ(A * B, FVector(4.0f, 10.0f, 18.0f));
    EXPECT_EQ(A * 2.0f, FVector(2.0f, 4.0f, 6.0f));
    EXPECT_EQ(2.0f * A, FVector(2.0f, 4.0f, 6.0f));
    EXPECT_EQ(-A, FVector(-1.0f, -2.0f, -3.0f));
    EXPECT_EQ(B / 2.0f, FVector(2.0f, 2.5f, 3.0f));
}

TEST(Vector, CompoundAssignment) {
    FVector V(1.0f, 1.0f, 1.0f);
    V += FVector(1.0f, 2.0f, 3.0f);
    EXPECT_EQ(V, FVector(2.0f, 3.0f, 4.0f));
    V -= FVector(1.0f);
    EXPECT_EQ(V, FVector(1.0f, 2.0f, 3.0f));
    V *= 2.0f;
    EXPECT_EQ(V, FVector(2.0f, 4.0f, 6.0f));
    V /= 2.0f;
    EXPECT_EQ(V, FVector(1.0f, 2.0f, 3.0f));
}

TEST(Vector, IndexOperator) {
    FVector V(7.0f, 8.0f, 9.0f);
    EXPECT_FLOAT_EQ(V[0], 7.0f);
    EXPECT_FLOAT_EQ(V[1], 8.0f);
    EXPECT_FLOAT_EQ(V[2], 9.0f);
    V[2] = 1.0f;
    EXPECT_FLOAT_EQ(V.Z, 1.0f);
}

TEST(Vector, DotProduct) {
    EXPECT_FLOAT_EQ(FVector::DotProduct(FVector(1.0f, 2.0f, 3.0f), FVector(4.0f, 5.0f, 6.0f)),
                    32.0f);
    EXPECT_FLOAT_EQ(FVector::ForwardVector.Dot(FVector::RightVector), 0.0f);
}

TEST(Vector, CrossProductAxes) {
    EXPECT_EQ(FVector::ForwardVector.Cross(FVector::RightVector), FVector::UpVector);
    EXPECT_EQ(FVector::RightVector.Cross(FVector::UpVector), FVector::ForwardVector);
    EXPECT_EQ(FVector::UpVector.Cross(FVector::ForwardVector), FVector::RightVector);
    EXPECT_EQ(FVector::RightVector.Cross(FVector::ForwardVector), -FVector::UpVector);
}

TEST(Vector, CrossIsPerpendicularToBoth) {
    const FVector A(1.0f, 2.0f, 3.0f);
    const FVector B(-2.0f, 0.5f, 4.0f);
    const FVector C = A.Cross(B);
    EXPECT_NEAR(C.Dot(A), 0.0f, 1e-4f);
    EXPECT_NEAR(C.Dot(B), 0.0f, 1e-4f);
}

TEST(Vector, SizeAndDistance) {
    const FVector V(3.0f, 4.0f, 12.0f);
    EXPECT_FLOAT_EQ(V.SizeSquared(), 169.0f);
    EXPECT_FLOAT_EQ(V.Size(), 13.0f);
    EXPECT_FLOAT_EQ(V.SizeSquared2D(), 25.0f);
    EXPECT_FLOAT_EQ(V.Size2D(), 5.0f);
    EXPECT_FLOAT_EQ(FVector::DistSquared(FVector(1.0f, 1.0f, 1.0f), FVector(4.0f, 5.0f, 1.0f)),
                    25.0f);
    EXPECT_FLOAT_EQ(FVector::Dist(FVector(1.0f, 1.0f, 1.0f), FVector(4.0f, 5.0f, 1.0f)), 5.0f);
}

TEST(Vector, NormalizeInPlace) {
    FVector V(0.0f, 3.0f, 4.0f);
    EXPECT_TRUE(V.Normalize());
    EXPECT_NEAR(V.Size(), 1.0f, 1e-6f);
    EXPECT_NEAR(V.Y, 0.6f, 1e-6f);
    EXPECT_NEAR(V.Z, 0.8f, 1e-6f);
    EXPECT_TRUE(V.IsNormalized());
}

TEST(Vector, NormalizeTinyVectorFails) {
    FVector V(0.0f, 0.0f, 0.0f);
    EXPECT_FALSE(V.Normalize());
    EXPECT_TRUE(V.IsZero());
    EXPECT_TRUE(FVector(1.0e-6f, 0.0f, 0.0f).GetSafeNormal().IsZero());
}

TEST(Vector, GetSafeNormal) {
    const FVector N = FVector(10.0f, 0.0f, 0.0f).GetSafeNormal();
    EXPECT_TRUE(N.Equals(FVector::ForwardVector));
}

TEST(Vector, NearlyZeroAndEquals) {
    EXPECT_TRUE(FVector(0.00001f, -0.00001f, 0.0f).IsNearlyZero());
    EXPECT_FALSE(FVector(0.01f, 0.0f, 0.0f).IsNearlyZero());
    EXPECT_TRUE(FVector(1.0f, 2.0f, 3.0f).Equals(FVector(1.00005f, 2.0f, 3.0f)));
    EXPECT_FALSE(FVector(1.0f, 2.0f, 3.0f).Equals(FVector(1.1f, 2.0f, 3.0f)));
    EXPECT_TRUE(FVector(1.0f, 2.0f, 3.0f).Equals(FVector(1.1f, 2.0f, 3.0f), 0.2f));
}

TEST(Vector, AbsMinMaxComponents) {
    const FVector V(-3.0f, 2.0f, -7.0f);
    EXPECT_EQ(V.GetAbs(), FVector(3.0f, 2.0f, 7.0f));
    EXPECT_FLOAT_EQ(V.GetMin(), -7.0f);
    EXPECT_FLOAT_EQ(V.GetMax(), 2.0f);
}

TEST(Vector, Lerp) {
    const FVector A(0.0f, 0.0f, 0.0f);
    const FVector B(10.0f, 20.0f, 30.0f);
    EXPECT_EQ(FVector::Lerp(A, B, 0.0f), A);
    EXPECT_EQ(FVector::Lerp(A, B, 1.0f), B);
    EXPECT_EQ(FVector::Lerp(A, B, 0.5f), FVector(5.0f, 10.0f, 15.0f));
}

TEST(Vector, ToStringFormat) {
    EXPECT_STREQ(*FVector(1.0f, 2.5f, -3.0f).ToString(), "X=1.000 Y=2.500 Z=-3.000");
}

TEST(Vector, HashAndMapKey) {
    EXPECT_EQ(GetTypeHash(FVector(1.0f, 2.0f, 3.0f)), GetTypeHash(FVector(1.0f, 2.0f, 3.0f)));
    EXPECT_NE(GetTypeHash(FVector(1.0f, 2.0f, 3.0f)), GetTypeHash(FVector(3.0f, 2.0f, 1.0f)));
    EXPECT_EQ(GetTypeHash(FVector(0.0f, 0.0f, 0.0f)), GetTypeHash(FVector(-0.0f, 0.0f, 0.0f)));

    TMap<FVector, int32> Map;
    Map.Add(FVector(1.0f, 0.0f, 0.0f), 10);
    Map.Add(FVector(0.0f, 1.0f, 0.0f), 20);
    ASSERT_NE(Map.Find(FVector(0.0f, 1.0f, 0.0f)), nullptr);
    EXPECT_EQ(*Map.Find(FVector(0.0f, 1.0f, 0.0f)), 20);
    EXPECT_EQ(Map.Find(FVector(5.0f, 5.0f, 5.0f)), nullptr);
}

TEST(Vector, ConstexprUsable) {
    constexpr FVector A(1.0f, 2.0f, 3.0f);
    constexpr FVector B = A + FVector(1.0f);
    static_assert(B.X == 2.0f && B.Z == 4.0f, "constexpr add");
    static_assert(FVector::DotProduct(A, A) == 14.0f, "constexpr dot");
    SUCCEED();
}
