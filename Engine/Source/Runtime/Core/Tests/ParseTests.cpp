#include <gtest/gtest.h>

#include "Misc/Parse.h"

TEST(Parse, BoolAcceptsWordsAndDigits) {
    bool Value = false;
    for (const char* Text : {"true", "TRUE", "True", "yes", "YES", "on", "On", "1", "  true  "}) {
        Value = false;
        EXPECT_TRUE(FParse::Bool(Text, Value)) << Text;
        EXPECT_TRUE(Value) << Text;
    }
    for (const char* Text : {"false", "False", "no", "off", "OFF", "0", " 0 "}) {
        Value = true;
        EXPECT_TRUE(FParse::Bool(Text, Value)) << Text;
        EXPECT_FALSE(Value) << Text;
    }
}

TEST(Parse, BoolRejectsOtherText) {
    bool Value = true;
    EXPECT_FALSE(FParse::Bool("", Value));
    EXPECT_FALSE(FParse::Bool("2", Value));
    EXPECT_FALSE(FParse::Bool("maybe", Value));
    EXPECT_FALSE(FParse::Bool("tru", Value));
    EXPECT_TRUE(Value);  // untouched on failure
}

TEST(Parse, Int64DecimalAndSigns) {
    int64 Value = 0;
    EXPECT_TRUE(FParse::Int64("42", Value));
    EXPECT_EQ(Value, 42);
    EXPECT_TRUE(FParse::Int64("-17", Value));
    EXPECT_EQ(Value, -17);
    EXPECT_TRUE(FParse::Int64("+8", Value));
    EXPECT_EQ(Value, 8);
    EXPECT_TRUE(FParse::Int64("  100  ", Value));
    EXPECT_EQ(Value, 100);
}

TEST(Parse, Int64Hex) {
    int64 Value = 0;
    EXPECT_TRUE(FParse::Int64("0x10", Value));
    EXPECT_EQ(Value, 16);
    EXPECT_TRUE(FParse::Int64("0XfF", Value));
    EXPECT_EQ(Value, 255);
    EXPECT_TRUE(FParse::Int64("-0x10", Value));
    EXPECT_EQ(Value, -16);
}

TEST(Parse, Int64LeadingZeroIsDecimal) {
    int64 Value = 0;
    EXPECT_TRUE(FParse::Int64("010", Value));
    EXPECT_EQ(Value, 10);
}

TEST(Parse, Int64RejectsGarbageAndOverflow) {
    int64 Value = 7;
    EXPECT_FALSE(FParse::Int64("", Value));
    EXPECT_FALSE(FParse::Int64("   ", Value));
    EXPECT_FALSE(FParse::Int64("12abc", Value));
    EXPECT_FALSE(FParse::Int64("abc", Value));
    EXPECT_FALSE(FParse::Int64("1.5", Value));
    EXPECT_FALSE(FParse::Int64("99999999999999999999", Value));
    EXPECT_EQ(Value, 7);
}

TEST(Parse, Int64Limits) {
    int64 Value = 0;
    EXPECT_TRUE(FParse::Int64("9223372036854775807", Value));
    EXPECT_EQ(Value, INT64_MAX);
    EXPECT_TRUE(FParse::Int64("-9223372036854775808", Value));
    EXPECT_EQ(Value, INT64_MIN);
}

TEST(Parse, Int32RangeCheck) {
    int32 Value = 0;
    EXPECT_TRUE(FParse::Int32("2147483647", Value));
    EXPECT_EQ(Value, INT32_MAX);
    EXPECT_TRUE(FParse::Int32("-2147483648", Value));
    EXPECT_EQ(Value, INT32_MIN);
    Value = 5;
    EXPECT_FALSE(FParse::Int32("2147483648", Value));
    EXPECT_FALSE(FParse::Int32("-2147483649", Value));
    EXPECT_EQ(Value, 5);
}

TEST(Parse, DoubleBasics) {
    double Value = 0.0;
    EXPECT_TRUE(FParse::Double("3.25", Value));
    EXPECT_DOUBLE_EQ(Value, 3.25);
    EXPECT_TRUE(FParse::Double("-0.5", Value));
    EXPECT_DOUBLE_EQ(Value, -0.5);
    EXPECT_TRUE(FParse::Double("1e3", Value));
    EXPECT_DOUBLE_EQ(Value, 1000.0);
    EXPECT_TRUE(FParse::Double("  7 ", Value));
    EXPECT_DOUBLE_EQ(Value, 7.0);
    EXPECT_TRUE(FParse::Double(".5", Value));
    EXPECT_DOUBLE_EQ(Value, 0.5);
}

TEST(Parse, DoubleRejectsNonFiniteAndGarbage) {
    double Value = 1.0;
    EXPECT_FALSE(FParse::Double("", Value));
    EXPECT_FALSE(FParse::Double("nan", Value));
    EXPECT_FALSE(FParse::Double("inf", Value));
    EXPECT_FALSE(FParse::Double("-infinity", Value));
    EXPECT_FALSE(FParse::Double("1.5x", Value));
    EXPECT_FALSE(FParse::Double("x1.5", Value));
    EXPECT_FALSE(FParse::Double("1e999", Value));
    EXPECT_DOUBLE_EQ(Value, 1.0);
}

TEST(Parse, TokenizeSplitsOnSpaces) {
    const TArray<LString> Tokens = FParse::Tokenize("stat fps   now");
    ASSERT_EQ(Tokens.Num(), 3);
    EXPECT_EQ(Tokens[0], "stat");
    EXPECT_EQ(Tokens[1], "fps");
    EXPECT_EQ(Tokens[2], "now");
}

TEST(Parse, TokenizeEmptyAndBlank) {
    EXPECT_EQ(FParse::Tokenize("").Num(), 0);
    EXPECT_EQ(FParse::Tokenize("   \t ").Num(), 0);
}

TEST(Parse, TokenizeTabsAndNewlines) {
    const TArray<LString> Tokens = FParse::Tokenize("a\tb\r\nc");
    ASSERT_EQ(Tokens.Num(), 3);
    EXPECT_EQ(Tokens[2], "c");
}

TEST(Parse, TokenizeQuotedKeepsSpaces) {
    const TArray<LString> Tokens = FParse::Tokenize("say \"hello big world\" now");
    ASSERT_EQ(Tokens.Num(), 3);
    EXPECT_EQ(Tokens[1], "hello big world");
    EXPECT_EQ(Tokens[2], "now");
}

TEST(Parse, TokenizeQuoteInsideToken) {
    const TArray<LString> Tokens = FParse::Tokenize("-ExecCmds=\"stat fps; t.x 3\" -Other");
    ASSERT_EQ(Tokens.Num(), 2);
    EXPECT_EQ(Tokens[0], "-ExecCmds=stat fps; t.x 3");
    EXPECT_EQ(Tokens[1], "-Other");
}

TEST(Parse, TokenizeEmptyQuotesGiveEmptyToken) {
    const TArray<LString> Tokens = FParse::Tokenize("a \"\" b");
    ASSERT_EQ(Tokens.Num(), 3);
    EXPECT_TRUE(Tokens[1].IsEmpty());
}

TEST(Parse, TokenizeEscapesInsideQuotes) {
    const TArray<LString> Tokens = FParse::Tokenize("\"say \\\"hi\\\" \\\\ ok\"");
    ASSERT_EQ(Tokens.Num(), 1);
    EXPECT_EQ(Tokens[0], "say \"hi\" \\ ok");
}

TEST(Parse, TokenizeUnterminatedQuoteRunsToEnd) {
    const TArray<LString> Tokens = FParse::Tokenize("a \"b c");
    ASSERT_EQ(Tokens.Num(), 2);
    EXPECT_EQ(Tokens[1], "b c");
}

TEST(Parse, TokenizeBackslashOutsideQuotesIsLiteral) {
    const TArray<LString> Tokens = FParse::Tokenize("C:\\dir\\file");
    ASSERT_EQ(Tokens.Num(), 1);
    EXPECT_EQ(Tokens[0], "C:\\dir\\file");
}
