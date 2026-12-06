#include <gtest/gtest.h>

#include "Containers/LString.h"
#include "Containers/Map.h"
#include "Containers/Set.h"

TEST(LString, DefaultIsEmpty) {
    LString S;
    EXPECT_TRUE(S.IsEmpty());
    EXPECT_EQ(S.Len(), 0);
    EXPECT_STREQ(*S, "");
}

TEST(LString, ConstructFromCString) {
    LString S("Hello");
    EXPECT_EQ(S.Len(), 5);
    EXPECT_STREQ(*S, "Hello");
    EXPECT_TRUE(LString(nullptr).IsEmpty());
}

TEST(LString, ConstructWithLength) {
    LString S("HelloWorld", 5);
    EXPECT_STREQ(*S, "Hello");
    EXPECT_TRUE(LString("abc", 0).IsEmpty());
}

TEST(LString, CopyAndMoveKeepContents) {
    LString A("copy me");
    LString B(A);
    LString C(std::move(A));
    EXPECT_EQ(B, LString("copy me"));
    EXPECT_EQ(C, LString("copy me"));
}

TEST(LString, IndexOperator) {
    LString S("abc");
    EXPECT_EQ(S[0], 'a');
    EXPECT_EQ(S[2], 'c');
}

TEST(LString, ConcatOperators) {
    LString S("foo");
    S += "bar";
    S += LString("!");
    S += '?';
    EXPECT_STREQ(*S, "foobar!?");
    EXPECT_STREQ(*(LString("a") + LString("b")), "ab");
    EXPECT_STREQ(*(LString("a") + "b"), "ab");
}

TEST(LString, ResetClears) {
    LString S("data");
    S.Reset();
    EXPECT_TRUE(S.IsEmpty());
}

TEST(LString, EqualityAndOrdering) {
    EXPECT_TRUE(LString("a") == LString("a"));
    EXPECT_TRUE(LString("a") != LString("b"));
    EXPECT_TRUE(LString("a") < LString("b"));
    EXPECT_FALSE(LString("b") < LString("a"));
}

TEST(LString, EqualsIgnoreCase) {
    EXPECT_TRUE(LString("LSG Engine").Equals(LString("lsg ENGINE"), ESearchCase::IgnoreCase));
    EXPECT_FALSE(LString("LSG Engine").Equals(LString("lsg ENGINE")));
    EXPECT_FALSE(LString("abc").Equals(LString("abcd"), ESearchCase::IgnoreCase));
}

TEST(LString, PrintfFormats) {
    EXPECT_STREQ(*LString::Printf("%d-%s-%.1f", 42, "x", 1.5), "42-x-1.5");
    EXPECT_TRUE(LString::Printf("%s", "").IsEmpty());
}

TEST(LString, PrintfLongOutput) {
    LString Long = LString::Printf("%0512d", 7);
    EXPECT_EQ(Long.Len(), 512);
    EXPECT_EQ(Long[511], '7');
}

TEST(LString, FromInt) {
    EXPECT_STREQ(*LString::FromInt(-123), "-123");
    EXPECT_STREQ(*LString::FromInt(9000000000LL), "9000000000");
}

TEST(LString, FindBasic) {
    LString S("hello world");
    EXPECT_EQ(S.Find("world"), 6);
    EXPECT_EQ(S.Find("o"), 4);
    EXPECT_EQ(S.Find("o", ESearchCase::CaseSensitive, 5), 7);
    EXPECT_EQ(S.Find("xyz"), INDEX_NONE);
    EXPECT_EQ(S.Find("o", ESearchCase::CaseSensitive, 99), INDEX_NONE);
    EXPECT_EQ(S.Find("o", ESearchCase::CaseSensitive, -1), INDEX_NONE);
}

TEST(LString, FindIgnoreCase) {
    LString S("Hello World");
    EXPECT_EQ(S.Find("WORLD", ESearchCase::IgnoreCase), 6);
    EXPECT_EQ(S.Find("WORLD"), INDEX_NONE);
}

TEST(LString, ContainsStartsEndsWith) {
    LString S("LSG_Engine.lasset");
    EXPECT_TRUE(S.Contains("Engine"));
    EXPECT_FALSE(S.Contains("engine"));
    EXPECT_TRUE(S.Contains("engine", ESearchCase::IgnoreCase));
    EXPECT_TRUE(S.StartsWith("LSG"));
    EXPECT_TRUE(S.StartsWith("lsg", ESearchCase::IgnoreCase));
    EXPECT_FALSE(S.StartsWith("Engine"));
    EXPECT_TRUE(S.EndsWith(".lasset"));
    EXPECT_TRUE(S.EndsWith(".LASSET", ESearchCase::IgnoreCase));
    EXPECT_FALSE(S.EndsWith("LSG"));
    EXPECT_FALSE(LString("a").StartsWith("abc"));
    EXPECT_FALSE(LString("a").EndsWith("abc"));
}

TEST(LString, LeftRightMid) {
    LString S("abcdef");
    EXPECT_STREQ(*S.Left(2), "ab");
    EXPECT_STREQ(*S.Left(99), "abcdef");
    EXPECT_TRUE(S.Left(0).IsEmpty());
    EXPECT_STREQ(*S.Right(2), "ef");
    EXPECT_STREQ(*S.Right(99), "abcdef");
    EXPECT_TRUE(S.Right(0).IsEmpty());
    EXPECT_STREQ(*S.Mid(1, 3), "bcd");
    EXPECT_STREQ(*S.Mid(3), "def");
    EXPECT_STREQ(*S.Mid(-5, 2), "ab");
    EXPECT_TRUE(S.Mid(6).IsEmpty());
    EXPECT_STREQ(*S.Mid(4, 99), "ef");
}

TEST(LString, CaseConversion) {
    EXPECT_STREQ(*LString("Hello 123 World").ToLower(), "hello 123 world");
    EXPECT_STREQ(*LString("Hello 123 World").ToUpper(), "HELLO 123 WORLD");
}

TEST(LString, Trim) {
    EXPECT_STREQ(*LString("  \t hi there \r\n").TrimStartAndEnd(), "hi there");
    EXPECT_TRUE(LString("   ").TrimStartAndEnd().IsEmpty());
    EXPECT_TRUE(LString().TrimStartAndEnd().IsEmpty());
    EXPECT_STREQ(*LString("x").TrimStartAndEnd(), "x");
}

TEST(LString, Replace) {
    EXPECT_STREQ(*LString("a-b-c").Replace("-", "+"), "a+b+c");
    EXPECT_STREQ(*LString("aaa").Replace("aa", "b"), "ba");
    EXPECT_STREQ(*LString("abc").Replace("x", "y"), "abc");
    EXPECT_STREQ(*LString("abc").Replace("", "y"), "abc");
    EXPECT_STREQ(*LString("abc").Replace("b", ""), "ac");
}

TEST(LString, SplitKeepsEmptyPieces) {
    TArray<LString> Parts = LString("a,b,,c").Split(",");
    ASSERT_EQ(Parts.Num(), 4);
    EXPECT_STREQ(*Parts[0], "a");
    EXPECT_STREQ(*Parts[1], "b");
    EXPECT_TRUE(Parts[2].IsEmpty());
    EXPECT_STREQ(*Parts[3], "c");
}

TEST(LString, SplitEdgeCases) {
    EXPECT_EQ(LString("").Split(",").Num(), 1);
    EXPECT_EQ(LString("abc").Split("").Num(), 1);
    EXPECT_EQ(LString("a::b::c").Split("::").Num(), 3);
    EXPECT_EQ(LString(",").Split(",").Num(), 2);
}

TEST(LString, HashMatchesForEqualStrings) {
    EXPECT_EQ(GetTypeHash(LString("lsg")), GetTypeHash(LString("lsg")));
    EXPECT_NE(GetTypeHash(LString("lsg")), GetTypeHash(LString("lsh")));
    EXPECT_EQ(GetTypeHash(LString("lsg")), HashCString("lsg"));
}

TEST(LString, WorksAsSetAndMapKey) {
    TSet<LString> Set;
    Set.Add(LString("a"));
    Set.Add(LString("b"));
    Set.Add(LString("a"));
    EXPECT_EQ(Set.Num(), 2);
    EXPECT_TRUE(Set.Contains(LString("b")));

    TMap<LString, int32> Map;
    Map.Add(LString("one"), 1);
    Map.Add(LString("two"), 2);
    ASSERT_NE(Map.Find(LString("two")), nullptr);
    EXPECT_EQ(*Map.Find(LString("two")), 2);
    EXPECT_EQ(Map.Find(LString("three")), nullptr);
}

TEST(LString, UsableInArray) {
    TArray<LString> Items;
    for (int32 I = 0; I < 100; ++I) {
        Items.Add(LString::FromInt(I));
    }
    EXPECT_EQ(Items.Num(), 100);
    EXPECT_STREQ(*Items[99], "99");
    EXPECT_EQ(Items.Find(LString("42")), 42);
}
