#include <gtest/gtest.h>

#include "Containers/Map.h"
#include "Time.h"

// ---------------------------------------------------------------- FPlatformTime

TEST(PlatformTime, SecondsNeverGoesBackwards) {
    const double A = FPlatformTime::Seconds();
    const double B = FPlatformTime::Seconds();
    EXPECT_GE(A, 0.0);
    EXPECT_GE(B, A);
}

// ---------------------------------------------------------------- FTimespan

TEST(Timespan, TickConstants) {
    EXPECT_EQ(FTimespan::TicksPerSecond, 10000000);
    EXPECT_EQ(FTimespan::TicksPerMinute, 600000000);
    EXPECT_EQ(FTimespan::TicksPerHour, 36000000000);
    EXPECT_EQ(FTimespan::TicksPerDay, 864000000000);
}

TEST(Timespan, ConstructFromParts) {
    const FTimespan T(1, 2, 3, 4, 500);
    EXPECT_EQ(T.GetDays(), 1);
    EXPECT_EQ(T.GetHours(), 2);
    EXPECT_EQ(T.GetMinutes(), 3);
    EXPECT_EQ(T.GetSeconds(), 4);
    EXPECT_EQ(T.GetMilliseconds(), 500);
    EXPECT_EQ(FTimespan().Ticks, 0);
    EXPECT_EQ(FTimespan::Zero(), FTimespan());
}

TEST(Timespan, FromUnits) {
    EXPECT_EQ(FTimespan::FromSeconds(1.5).Ticks, 15000000);
    EXPECT_EQ(FTimespan::FromMilliseconds(250.0).Ticks, 2500000);
    EXPECT_EQ(FTimespan::FromMinutes(2.0), FTimespan(0, 0, 2, 0));
    EXPECT_EQ(FTimespan::FromHours(3.0), FTimespan(0, 3, 0, 0));
    EXPECT_EQ(FTimespan::FromDays(1.0), FTimespan(1, 0, 0, 0));
    EXPECT_EQ(FTimespan::FromSeconds(-1.5).Ticks, -15000000);
}

TEST(Timespan, FromSecondsRoundsToNearestTick) {
    EXPECT_EQ(FTimespan::FromSeconds(0.00000004).Ticks, 0);  // 0.4 tick
    EXPECT_EQ(FTimespan::FromSeconds(0.00000006).Ticks, 1);  // 0.6 tick
    EXPECT_EQ(FTimespan::FromSeconds(-0.00000006).Ticks, -1);
}

TEST(Timespan, Totals) {
    const FTimespan T(1, 12, 0, 0);
    EXPECT_DOUBLE_EQ(T.GetTotalDays(), 1.5);
    EXPECT_DOUBLE_EQ(T.GetTotalHours(), 36.0);
    EXPECT_DOUBLE_EQ(T.GetTotalMinutes(), 2160.0);
    EXPECT_DOUBLE_EQ(T.GetTotalSeconds(), 129600.0);
    EXPECT_DOUBLE_EQ(T.GetTotalMilliseconds(), 129600000.0);
}

TEST(Timespan, Arithmetic) {
    const FTimespan A = FTimespan::FromSeconds(10.0);
    const FTimespan B = FTimespan::FromSeconds(4.0);
    EXPECT_EQ(A + B, FTimespan::FromSeconds(14.0));
    EXPECT_EQ(A - B, FTimespan::FromSeconds(6.0));
    EXPECT_EQ(-A, FTimespan::FromSeconds(-10.0));
    EXPECT_EQ(A * 2.5, FTimespan::FromSeconds(25.0));
    EXPECT_EQ(A / 4.0, FTimespan::FromSeconds(2.5));
    FTimespan C = A;
    C += B;
    EXPECT_EQ(C, FTimespan::FromSeconds(14.0));
    C -= A;
    EXPECT_EQ(C, B);
}

TEST(Timespan, Comparison) {
    EXPECT_LT(FTimespan::FromSeconds(1.0), FTimespan::FromSeconds(2.0));
    EXPECT_GT(FTimespan::FromSeconds(3.0), FTimespan::FromSeconds(2.0));
    EXPECT_LE(FTimespan::FromSeconds(2.0), FTimespan::FromSeconds(2.0));
    EXPECT_NE(FTimespan::FromSeconds(1.0), FTimespan::FromSeconds(2.0));
}

TEST(Timespan, NegativeComponentsAndAbs) {
    const FTimespan T = -FTimespan(0, 1, 30, 15, 250);
    EXPECT_EQ(T.GetHours(), -1);
    EXPECT_EQ(T.GetMinutes(), -30);
    EXPECT_EQ(T.GetAbs(), FTimespan(0, 1, 30, 15, 250));
    EXPECT_EQ(FTimespan(0, 1, 30, 15, 250).GetAbs(), FTimespan(0, 1, 30, 15, 250));
}

TEST(Timespan, ToString) {
    EXPECT_STREQ(*FTimespan(1, 2, 3, 4, 500).ToString(), "1.02:03:04.500");
    EXPECT_STREQ(*FTimespan().ToString(), "0.00:00:00.000");
    EXPECT_STREQ(*(-FTimespan(0, 0, 0, 1, 5)).ToString(), "-0.00:00:01.005");
}

TEST(Timespan, HashAndMapKey) {
    EXPECT_EQ(GetTypeHash(FTimespan(5)), GetTypeHash(FTimespan(5)));
    EXPECT_NE(GetTypeHash(FTimespan(5)), GetTypeHash(FTimespan(6)));
    TMap<FTimespan, int32> Map;
    Map.Add(FTimespan::FromSeconds(1.0), 1);
    ASSERT_NE(Map.Find(FTimespan::FromSeconds(1.0)), nullptr);
    EXPECT_EQ(*Map.Find(FTimespan::FromSeconds(1.0)), 1);
}

TEST(Timespan, ConstexprUsable) {
    constexpr FTimespan T = FTimespan::FromSeconds(2.0) + FTimespan(0, 0, 1, 0);
    static_assert(T.Ticks == 620000000, "constexpr timespan");
    SUCCEED();
}

// ---------------------------------------------------------------- Calendar helpers

TEST(DateTime, LeapYears) {
    EXPECT_TRUE(FDateTime::IsLeapYear(4));
    EXPECT_TRUE(FDateTime::IsLeapYear(2000));
    EXPECT_TRUE(FDateTime::IsLeapYear(2024));
    EXPECT_FALSE(FDateTime::IsLeapYear(1900));
    EXPECT_FALSE(FDateTime::IsLeapYear(2100));
    EXPECT_FALSE(FDateTime::IsLeapYear(2023));
}

TEST(DateTime, DaysInMonthAndYear) {
    EXPECT_EQ(FDateTime::DaysInMonth(2024, 2), 29);
    EXPECT_EQ(FDateTime::DaysInMonth(2023, 2), 28);
    EXPECT_EQ(FDateTime::DaysInMonth(2023, 1), 31);
    EXPECT_EQ(FDateTime::DaysInMonth(2023, 4), 30);
    EXPECT_EQ(FDateTime::DaysInMonth(2023, 12), 31);
    EXPECT_EQ(FDateTime::DaysInMonth(2023, 0), 0);
    EXPECT_EQ(FDateTime::DaysInMonth(2023, 13), 0);
    EXPECT_EQ(FDateTime::DaysInYear(2024), 366);
    EXPECT_EQ(FDateTime::DaysInYear(2023), 365);
}

TEST(DateTime, Validate) {
    EXPECT_TRUE(FDateTime::Validate(2024, 2, 29, 23, 59, 59, 999));
    EXPECT_FALSE(FDateTime::Validate(2023, 2, 29, 0, 0, 0, 0));
    EXPECT_FALSE(FDateTime::Validate(0, 1, 1, 0, 0, 0, 0));
    EXPECT_FALSE(FDateTime::Validate(10000, 1, 1, 0, 0, 0, 0));
    EXPECT_FALSE(FDateTime::Validate(2024, 0, 1, 0, 0, 0, 0));
    EXPECT_FALSE(FDateTime::Validate(2024, 13, 1, 0, 0, 0, 0));
    EXPECT_FALSE(FDateTime::Validate(2024, 4, 31, 0, 0, 0, 0));
    EXPECT_FALSE(FDateTime::Validate(2024, 1, 1, 24, 0, 0, 0));
    EXPECT_FALSE(FDateTime::Validate(2024, 1, 1, 0, 60, 0, 0));
    EXPECT_FALSE(FDateTime::Validate(2024, 1, 1, 0, 0, 60, 0));
    EXPECT_FALSE(FDateTime::Validate(2024, 1, 1, 0, 0, 0, 1000));
    EXPECT_FALSE(FDateTime::Validate(2024, 1, 0, 0, 0, 0, 0));
}

// ---------------------------------------------------------------- FDateTime

TEST(DateTime, DefaultIsYearOne) {
    const FDateTime T;
    EXPECT_EQ(T.Ticks, 0);
    EXPECT_EQ(T.GetYear(), 1);
    EXPECT_EQ(T.GetMonth(), 1);
    EXPECT_EQ(T.GetDay(), 1);
    EXPECT_EQ(T.GetDayOfWeek(), EDayOfWeek::Monday);
    EXPECT_EQ(FDateTime(1, 1, 1).Ticks, 0);
}

TEST(DateTime, ComponentsRoundTrip) {
    const FDateTime T(2026, 12, 7, 13, 45, 9, 123);
    EXPECT_EQ(T.GetYear(), 2026);
    EXPECT_EQ(T.GetMonth(), 12);
    EXPECT_EQ(T.GetDay(), 7);
    EXPECT_EQ(T.GetHour(), 13);
    EXPECT_EQ(T.GetMinute(), 45);
    EXPECT_EQ(T.GetSecond(), 9);
    EXPECT_EQ(T.GetMillisecond(), 123);
}

TEST(DateTime, KnownDaysOfWeek) {
    EXPECT_EQ(FDateTime(2000, 1, 1).GetDayOfWeek(), EDayOfWeek::Saturday);
    EXPECT_EQ(FDateTime(1970, 1, 1).GetDayOfWeek(), EDayOfWeek::Thursday);
    EXPECT_EQ(FDateTime(2024, 2, 29).GetDayOfWeek(), EDayOfWeek::Thursday);
    EXPECT_EQ(FDateTime(2026, 12, 7).GetDayOfWeek(), EDayOfWeek::Monday);
    EXPECT_EQ(FDateTime(2026, 12, 6).GetDayOfWeek(), EDayOfWeek::Sunday);
}

TEST(DateTime, DayOfYear) {
    EXPECT_EQ(FDateTime(2026, 1, 1).GetDayOfYear(), 1);
    EXPECT_EQ(FDateTime(2026, 12, 7).GetDayOfYear(), 341);
    EXPECT_EQ(FDateTime(2026, 12, 31).GetDayOfYear(), 365);
    EXPECT_EQ(FDateTime(2024, 12, 31).GetDayOfYear(), 366);
    EXPECT_EQ(FDateTime(2024, 3, 1).GetDayOfYear(), 61);
}

TEST(DateTime, UnixTimestamps) {
    EXPECT_EQ(FDateTime(1970, 1, 1).Ticks, FDateTime::UnixEpochTicks);
    EXPECT_EQ(FDateTime(1970, 1, 1).ToUnixTimestamp(), 0);
    EXPECT_EQ(FDateTime(2000, 1, 1).ToUnixTimestamp(), 946684800);
    EXPECT_EQ(FDateTime(2024, 2, 29, 12, 0, 0).ToUnixTimestamp(), 1709208000);
    EXPECT_EQ(FDateTime::FromUnixTimestamp(1709208000), FDateTime(2024, 2, 29, 12, 0, 0));
    EXPECT_EQ(FDateTime::FromUnixTimestamp(0), FDateTime(1970, 1, 1));
}

TEST(DateTime, UnixTimestampBeforeEpochRoundsDown) {
    EXPECT_EQ(FDateTime::FromUnixTimestamp(-1), FDateTime(1969, 12, 31, 23, 59, 59));
    EXPECT_EQ(FDateTime(1969, 12, 31, 23, 59, 59, 500).ToUnixTimestamp(), -1);
    EXPECT_EQ(FDateTime(1970, 1, 1, 0, 0, 0, 500).ToUnixTimestamp(), 0);
}

TEST(DateTime, LastValidInstant) {
    const FDateTime T(9999, 12, 31, 23, 59, 59, 999);
    EXPECT_EQ(T.GetYear(), 9999);
    EXPECT_EQ(T.GetMonth(), 12);
    EXPECT_EQ(T.GetDay(), 31);
    EXPECT_EQ(T.GetMillisecond(), 999);
    EXPECT_EQ(T.GetDayOfYear(), 365);
}

TEST(DateTime, EveryDayOfTheCalendarRoundTrips) {
    // Walk all days from 0001-01-01 to 9999-12-31 and compare with a day-by-day counter.
    int32 ExpectedYear = 1;
    int32 ExpectedMonth = 1;
    int32 ExpectedDay = 1;
    const int64 LastDay = 3652058;  // 9999-12-31
    for (int64 Day = 0; Day <= LastDay; ++Day) {
        int32 Y = 0;
        int32 M = 0;
        int32 D = 0;
        FDateTime(Day * FTimespan::TicksPerDay).GetDate(Y, M, D);
        if (Y != ExpectedYear || M != ExpectedMonth || D != ExpectedDay) {
            FAIL() << "day " << Day << " gave " << Y << "-" << M << "-" << D << " expected "
                   << ExpectedYear << "-" << ExpectedMonth << "-" << ExpectedDay;
        }
        if (++ExpectedDay > FDateTime::DaysInMonth(ExpectedYear, ExpectedMonth)) {
            ExpectedDay = 1;
            if (++ExpectedMonth > 12) {
                ExpectedMonth = 1;
                ++ExpectedYear;
            }
        }
    }
    EXPECT_EQ(ExpectedYear, 10000);  // one day past the end rolled over
}

TEST(DateTime, ConstructorMatchesDayCounterAtMonthEdges) {
    int64 ExpectedDays = 0;
    for (int32 Year = 1; Year <= 9999; ++Year) {
        for (int32 Month = 1; Month <= 12; ++Month) {
            const int32 Last = FDateTime::DaysInMonth(Year, Month);
            if (FDateTime(Year, Month, 1).Ticks != ExpectedDays * FTimespan::TicksPerDay ||
                FDateTime(Year, Month, Last).Ticks != (ExpectedDays + Last - 1) * FTimespan::TicksPerDay) {
                FAIL() << "mismatch at " << Year << "-" << Month;
            }
            ExpectedDays += Last;
        }
    }
    EXPECT_EQ(ExpectedDays, 3652059);
}

TEST(DateTime, ArithmeticAcrossLeapDay) {
    const FDateTime Feb28(2024, 2, 28, 12, 0, 0);
    EXPECT_EQ(Feb28 + FTimespan(1, 0, 0, 0), FDateTime(2024, 2, 29, 12, 0, 0));
    EXPECT_EQ(Feb28 + FTimespan(2, 0, 0, 0), FDateTime(2024, 3, 1, 12, 0, 0));
    EXPECT_EQ(FDateTime(2023, 2, 28, 12, 0, 0) + FTimespan(1, 0, 0, 0), FDateTime(2023, 3, 1, 12, 0, 0));
    EXPECT_EQ(Feb28 - FTimespan(0, 12, 0, 0), FDateTime(2024, 2, 28));
    EXPECT_EQ(FDateTime(2025, 1, 1) - FDateTime(2024, 1, 1), FTimespan(366, 0, 0, 0));
}

TEST(DateTime, CompoundAssignmentAndComparison) {
    FDateTime T(2026, 1, 1);
    T += FTimespan(0, 1, 0, 0);
    EXPECT_EQ(T, FDateTime(2026, 1, 1, 1, 0, 0));
    T -= FTimespan(0, 0, 30, 0);
    EXPECT_EQ(T, FDateTime(2026, 1, 1, 0, 30, 0));
    EXPECT_LT(FDateTime(2026, 1, 1), FDateTime(2026, 1, 2));
    EXPECT_GT(FDateTime(2027, 1, 1), FDateTime(2026, 12, 31));
    EXPECT_NE(FDateTime(2026, 1, 1), FDateTime(2026, 1, 2));
}

TEST(DateTime, TimeOfDayAndDateOnly) {
    const FDateTime T(2026, 12, 7, 13, 45, 9, 500);
    EXPECT_EQ(T.GetTimeOfDay(), FTimespan(0, 13, 45, 9, 500));
    EXPECT_EQ(T.GetDateOnly(), FDateTime(2026, 12, 7));
}

TEST(DateTime, ToStringFormats) {
    const FDateTime T(2026, 12, 7, 1, 5, 9, 7);
    EXPECT_STREQ(*T.ToString(), "2026-12-07 01:05:09");
    EXPECT_STREQ(*T.ToIso8601(), "2026-12-07T01:05:09.007Z");
    EXPECT_STREQ(*FDateTime().ToIso8601(), "0001-01-01T00:00:00.000Z");
}

TEST(DateTime, ParseIso8601) {
    FDateTime T;
    ASSERT_TRUE(FDateTime::ParseIso8601("2026-12-07T13:45:09.123Z", T));
    EXPECT_EQ(T, FDateTime(2026, 12, 7, 13, 45, 9, 123));
    ASSERT_TRUE(FDateTime::ParseIso8601("2024-02-29T00:00:00Z", T));
    EXPECT_EQ(T, FDateTime(2024, 2, 29));
}

TEST(DateTime, ParseRoundTrip) {
    const FDateTime In(1999, 7, 4, 23, 59, 58, 321);
    FDateTime Out;
    ASSERT_TRUE(FDateTime::ParseIso8601(*In.ToIso8601(), Out));
    EXPECT_EQ(In, Out);
}

TEST(DateTime, ParseRejectsBadInput) {
    FDateTime T(FDateTime::FromUnixTimestamp(42));
    const FDateTime Before = T;
    EXPECT_FALSE(FDateTime::ParseIso8601(nullptr, T));
    EXPECT_FALSE(FDateTime::ParseIso8601("", T));
    EXPECT_FALSE(FDateTime::ParseIso8601("2026-12-07", T));                // no time
    EXPECT_FALSE(FDateTime::ParseIso8601("2026-12-07T13:45:09", T));       // no Z
    EXPECT_FALSE(FDateTime::ParseIso8601("2026-12-07T13:45:09+01:00", T));  // offsets not supported
    EXPECT_FALSE(FDateTime::ParseIso8601("2026-12-07 13:45:09Z", T));      // space instead of T
    EXPECT_FALSE(FDateTime::ParseIso8601("2026-13-07T13:45:09Z", T));      // month 13
    EXPECT_FALSE(FDateTime::ParseIso8601("2023-02-29T00:00:00Z", T));      // not a leap year
    EXPECT_FALSE(FDateTime::ParseIso8601("2026-12-07T24:00:00Z", T));      // hour 24
    EXPECT_FALSE(FDateTime::ParseIso8601("2026-12-07T13:45:09.12Z", T));   // needs 3 fraction digits
    EXPECT_FALSE(FDateTime::ParseIso8601("2026-12-07T13:45:09Zjunk", T));  // trailing text
    EXPECT_FALSE(FDateTime::ParseIso8601("26-12-07T13:45:09Z", T));        // short year
    EXPECT_FALSE(FDateTime::ParseIso8601("2026-1x-07T13:45:09Z", T));      // letter in a number
    EXPECT_EQ(T, Before);
}

TEST(DateTime, UtcNowIsPlausible) {
    const FDateTime A = FDateTime::UtcNow();
    const FDateTime B = FDateTime::UtcNow();
    EXPECT_GE(A.GetYear(), 2024);
    EXPECT_LE(A.GetYear(), 9999);
    EXPECT_GE(B, A);
    EXPECT_GT(A.ToUnixTimestamp(), 1700000000);
}

TEST(DateTime, HashAndMapKey) {
    EXPECT_EQ(GetTypeHash(FDateTime(2026, 1, 1)), GetTypeHash(FDateTime(2026, 1, 1)));
    EXPECT_NE(GetTypeHash(FDateTime(2026, 1, 1)), GetTypeHash(FDateTime(2026, 1, 2)));
    TMap<FDateTime, int32> Map;
    Map.Add(FDateTime(2026, 12, 7), 7);
    ASSERT_NE(Map.Find(FDateTime(2026, 12, 7)), nullptr);
    EXPECT_EQ(*Map.Find(FDateTime(2026, 12, 7)), 7);
}

TEST(DateTime, ConstexprUsable) {
    constexpr FDateTime T = FDateTime::FromUnixTimestamp(946684800);
    static_assert(T.GetYear() == 2000 && T.GetMonth() == 1 && T.GetDay() == 1, "constexpr date");
    static_assert(T.GetDayOfWeek() == EDayOfWeek::Saturday, "constexpr weekday");
    SUCCEED();
}
