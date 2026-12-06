#include <gtest/gtest.h>

#include <cstring>

#include "Templates/TypeHash.h"

namespace {
enum class EColor : uint8 { Red, Green, Blue };
}  // namespace

TEST(Hash, MixIsDeterministicAndSpreads) {
    EXPECT_EQ(MixHash32(12345u), MixHash32(12345u));
    EXPECT_NE(MixHash32(1u), MixHash32(2u));
}

TEST(Hash, FnvKnownVectors) {
    EXPECT_EQ(HashBytes("", 0), 0x811c9dc5u);
    EXPECT_EQ(HashCString("a"), 0xe40c292cu);
    EXPECT_EQ(HashCString("foobar"), 0xbf9cf968u);
}

TEST(Hash, CStringMatchesBytes) {
    const char* Text = "LSG ENGINE";
    EXPECT_EQ(HashCString(Text), HashBytes(Text, std::strlen(Text)));
    EXPECT_EQ(HashCString(nullptr), HashBytes(nullptr, 0));
}

TEST(Hash, CombineDependsOnOrder) {
    EXPECT_NE(HashCombine(1u, 2u), HashCombine(2u, 1u));
}

TEST(Hash, IntegralTypes) {
    EXPECT_EQ(GetTypeHash(42), GetTypeHash(42));
    EXPECT_NE(GetTypeHash(1), GetTypeHash(2));
    EXPECT_EQ(GetTypeHash(int8{-1}), GetTypeHash(int8{-1}));
    EXPECT_NE(GetTypeHash(uint64{1}), GetTypeHash(uint64{1} << 32));
}

TEST(Hash, EnumMatchesUnderlying) {
    EXPECT_EQ(GetTypeHash(EColor::Green), GetTypeHash(static_cast<uint8>(1)));
}

TEST(Hash, FloatNegativeZeroEqualsZero) {
    EXPECT_EQ(GetTypeHash(0.0f), GetTypeHash(-0.0f));
    EXPECT_EQ(GetTypeHash(0.0), GetTypeHash(-0.0));
    EXPECT_NE(GetTypeHash(1.0f), GetTypeHash(2.0f));
}

TEST(Hash, PointerHashesAddress) {
    int A = 0;
    int B = 0;
    EXPECT_EQ(GetTypeHash(&A), GetTypeHash(&A));
    EXPECT_NE(GetTypeHash(&A), GetTypeHash(&B));
    EXPECT_EQ(GetTypeHash(nullptr), 0u);
}
