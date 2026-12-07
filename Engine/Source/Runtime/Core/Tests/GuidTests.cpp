#include <gtest/gtest.h>

#include "Containers/Array.h"
#include "Containers/Map.h"
#include "Containers/Set.h"
#include "Guid.h"

TEST(Guid, DefaultIsInvalid) {
    const FGuid G;
    EXPECT_FALSE(G.IsValid());
    EXPECT_EQ(G, FGuid(0, 0, 0, 0));
}

TEST(Guid, AnyNonZeroWordIsValid) {
    EXPECT_TRUE(FGuid(1, 0, 0, 0).IsValid());
    EXPECT_TRUE(FGuid(0, 1, 0, 0).IsValid());
    EXPECT_TRUE(FGuid(0, 0, 1, 0).IsValid());
    EXPECT_TRUE(FGuid(0, 0, 0, 1).IsValid());
}

TEST(Guid, InvalidateResets) {
    FGuid G(1, 2, 3, 4);
    G.Invalidate();
    EXPECT_FALSE(G.IsValid());
}

TEST(Guid, EqualityAndOrdering) {
    const FGuid A(1, 2, 3, 4);
    EXPECT_EQ(A, FGuid(1, 2, 3, 4));
    EXPECT_NE(A, FGuid(1, 2, 3, 5));
    EXPECT_LT(FGuid(1, 2, 3, 4), FGuid(2, 0, 0, 0));
    EXPECT_LT(FGuid(1, 2, 3, 4), FGuid(1, 3, 0, 0));
    EXPECT_LT(FGuid(1, 2, 3, 4), FGuid(1, 2, 4, 0));
    EXPECT_LT(FGuid(1, 2, 3, 4), FGuid(1, 2, 3, 5));
    EXPECT_FALSE(FGuid(1, 2, 3, 4) < FGuid(1, 2, 3, 4));
}

TEST(Guid, ToStringKnownValue) {
    const FGuid G(0x12345678u, 0x9ABCDEF0u, 0x0FEDCBA9u, 0x87654321u);
    EXPECT_STREQ(*G.ToString(), "12345678-9abc-def0-0fed-cba987654321");
    EXPECT_STREQ(*FGuid().ToString(), "00000000-0000-0000-0000-000000000000");
    EXPECT_STREQ(*FGuid(1, 2, 3, 4).ToString(), "00000001-0000-0002-0000-000300000004");
}

TEST(Guid, ParseDashed) {
    FGuid G;
    ASSERT_TRUE(FGuid::Parse("12345678-9abc-def0-0fed-cba987654321", G));
    EXPECT_EQ(G, FGuid(0x12345678u, 0x9ABCDEF0u, 0x0FEDCBA9u, 0x87654321u));
}

TEST(Guid, ParsePlainAndUppercase) {
    FGuid G;
    ASSERT_TRUE(FGuid::Parse("123456789ABCDEF00FEDCBA987654321", G));
    EXPECT_EQ(G, FGuid(0x12345678u, 0x9ABCDEF0u, 0x0FEDCBA9u, 0x87654321u));
    FGuid H;
    ASSERT_TRUE(FGuid::Parse("12345678-9ABC-DEF0-0FED-CBA987654321", H));
    EXPECT_EQ(G, H);
}

TEST(Guid, ParseFromLString) {
    FGuid G;
    ASSERT_TRUE(FGuid::Parse(LString("00000001-0000-0002-0000-000300000004"), G));
    EXPECT_EQ(G, FGuid(1, 2, 3, 4));
}

TEST(Guid, ParseRejectsBadInput) {
    FGuid G(9, 9, 9, 9);
    EXPECT_FALSE(FGuid::Parse(nullptr, G));
    EXPECT_FALSE(FGuid::Parse("", G));
    EXPECT_FALSE(FGuid::Parse("1234", G));                                    // too short
    EXPECT_FALSE(FGuid::Parse("12345678-9abc-def0-0fed-cba9876543210", G));   // too long
    EXPECT_FALSE(FGuid::Parse("12345678-9abc-def0-0fed-cba98765432g", G));    // bad digit
    EXPECT_FALSE(FGuid::Parse("1234567-89abc-def0-0fed-cba987654321", G));    // dash in wrong place
    EXPECT_FALSE(FGuid::Parse("12345678-9abc-def0-0fedcba987654321", G));     // missing dash
    EXPECT_FALSE(FGuid::Parse("12345678-9abc-def0-0fed-cba987654321-", G));   // trailing dash
    EXPECT_FALSE(FGuid::Parse(" 12345678-9abc-def0-0fed-cba987654321", G));   // leading space
    EXPECT_EQ(G, FGuid(9, 9, 9, 9));                                          // untouched on failure
}

TEST(Guid, ToStringParseRoundTrip) {
    for (int32 I = 0; I < 200; ++I) {
        const FGuid In = FGuid::NewGuid();
        FGuid Out;
        ASSERT_TRUE(FGuid::Parse(In.ToString(), Out));
        EXPECT_EQ(In, Out);
    }
}

TEST(Guid, NewGuidIsValidAndLooksLikeVersion4) {
    for (int32 I = 0; I < 100; ++I) {
        const FGuid G = FGuid::NewGuid();
        EXPECT_TRUE(G.IsValid());
        const LString Text = G.ToString();
        ASSERT_EQ(std::strlen(*Text), 36u);
        EXPECT_EQ((*Text)[14], '4');
        const char Variant = (*Text)[19];
        EXPECT_TRUE(Variant == '8' || Variant == '9' || Variant == 'a' || Variant == 'b') << *Text;
    }
}

TEST(Guid, NewGuidIsUnique) {
    TSet<FGuid> Seen;
    for (int32 I = 0; I < 5000; ++I) {
        Seen.Add(FGuid::NewGuid());
    }
    EXPECT_EQ(Seen.Num(), 5000);
}

TEST(Guid, HashAndMapKey) {
    EXPECT_EQ(GetTypeHash(FGuid(1, 2, 3, 4)), GetTypeHash(FGuid(1, 2, 3, 4)));
    EXPECT_NE(GetTypeHash(FGuid(1, 2, 3, 4)), GetTypeHash(FGuid(4, 3, 2, 1)));
    TMap<FGuid, int32> Map;
    const FGuid Key = FGuid::NewGuid();
    Map.Add(Key, 42);
    ASSERT_NE(Map.Find(Key), nullptr);
    EXPECT_EQ(*Map.Find(Key), 42);
    EXPECT_EQ(Map.Find(FGuid::NewGuid()), nullptr);
}
