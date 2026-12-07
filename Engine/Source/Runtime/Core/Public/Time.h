#pragma once

#include <chrono>

#include "Assert.h"
#include "Containers/LString.h"
#include "CoreTypes.h"
#include "Templates/TypeHash.h"

/** Monotonic clock for measuring durations (never jumps when the user changes the wall clock). */
struct FPlatformTime {
    /** Seconds since an arbitrary fixed start (process-local). Use differences only. */
    static double Seconds() {
        using Clock = std::chrono::steady_clock;
        static const Clock::time_point Start = Clock::now();
        return std::chrono::duration<double>(Clock::now() - Start).count();
    }
};

/**
 * Length of time as a signed number of ticks (1 tick = 100 nanoseconds), range about +-29000 years.
 */
struct FTimespan {
    static constexpr int64 TicksPerMillisecond = 10000;
    static constexpr int64 TicksPerSecond = 10000000;
    static constexpr int64 TicksPerMinute = 60 * TicksPerSecond;
    static constexpr int64 TicksPerHour = 60 * TicksPerMinute;
    static constexpr int64 TicksPerDay = 24 * TicksPerHour;

    int64 Ticks = 0;

    constexpr FTimespan() = default;
    constexpr explicit FTimespan(int64 InTicks) : Ticks(InTicks) {}
    constexpr FTimespan(int32 Days, int32 Hours, int32 Minutes, int32 Seconds, int32 Milliseconds = 0)
        : Ticks(Days * TicksPerDay + Hours * TicksPerHour + Minutes * TicksPerMinute +
                Seconds * TicksPerSecond + Milliseconds * TicksPerMillisecond) {}

    /** Rounds to the nearest tick. */
    static constexpr FTimespan FromSeconds(double Seconds) { return FromUnits(Seconds, TicksPerSecond); }
    static constexpr FTimespan FromMilliseconds(double Ms) { return FromUnits(Ms, TicksPerMillisecond); }
    static constexpr FTimespan FromMinutes(double Minutes) { return FromUnits(Minutes, TicksPerMinute); }
    static constexpr FTimespan FromHours(double Hours) { return FromUnits(Hours, TicksPerHour); }
    static constexpr FTimespan FromDays(double Days) { return FromUnits(Days, TicksPerDay); }

    static constexpr FTimespan Zero() { return FTimespan(0); }

    /** Whole days (truncated toward zero). */
    constexpr int32 GetDays() const { return static_cast<int32>(Ticks / TicksPerDay); }
    /** Components below are remainders: hours 0..23, minutes and seconds 0..59, milliseconds 0..999. */
    constexpr int32 GetHours() const { return static_cast<int32>((Ticks / TicksPerHour) % 24); }
    constexpr int32 GetMinutes() const { return static_cast<int32>((Ticks / TicksPerMinute) % 60); }
    constexpr int32 GetSeconds() const { return static_cast<int32>((Ticks / TicksPerSecond) % 60); }
    constexpr int32 GetMilliseconds() const {
        return static_cast<int32>((Ticks / TicksPerMillisecond) % 1000);
    }

    constexpr double GetTotalDays() const { return static_cast<double>(Ticks) / TicksPerDay; }
    constexpr double GetTotalHours() const { return static_cast<double>(Ticks) / TicksPerHour; }
    constexpr double GetTotalMinutes() const { return static_cast<double>(Ticks) / TicksPerMinute; }
    constexpr double GetTotalSeconds() const { return static_cast<double>(Ticks) / TicksPerSecond; }
    constexpr double GetTotalMilliseconds() const {
        return static_cast<double>(Ticks) / TicksPerMillisecond;
    }

    constexpr FTimespan GetAbs() const { return FTimespan(Ticks < 0 ? -Ticks : Ticks); }

    constexpr FTimespan operator+(FTimespan O) const { return FTimespan(Ticks + O.Ticks); }
    constexpr FTimespan operator-(FTimespan O) const { return FTimespan(Ticks - O.Ticks); }
    constexpr FTimespan operator-() const { return FTimespan(-Ticks); }
    constexpr FTimespan operator*(double Scale) const {
        return FromUnits(static_cast<double>(Ticks) * Scale, 1);
    }
    constexpr FTimespan operator/(double Divisor) const {
        return FromUnits(static_cast<double>(Ticks) / Divisor, 1);
    }
    FTimespan& operator+=(FTimespan O) {
        Ticks += O.Ticks;
        return *this;
    }
    FTimespan& operator-=(FTimespan O) {
        Ticks -= O.Ticks;
        return *this;
    }

    constexpr bool operator==(const FTimespan&) const = default;
    constexpr auto operator<=>(const FTimespan&) const = default;

    /** "[-]d.hh:mm:ss.fff", for example "1.02:03:04.500". */
    LString ToString() const {
        const FTimespan Abs = GetAbs();
        return LString::Printf("%s%d.%02d:%02d:%02d.%03d", Ticks < 0 ? "-" : "", Abs.GetDays(),
                               Abs.GetHours(), Abs.GetMinutes(), Abs.GetSeconds(),
                               Abs.GetMilliseconds());
    }

private:
    static constexpr FTimespan FromUnits(double Value, int64 TicksPerUnit) {
        const double Scaled = Value * static_cast<double>(TicksPerUnit);
        return FTimespan(static_cast<int64>(Scaled >= 0.0 ? Scaled + 0.5 : Scaled - 0.5));
    }
};

inline uint32 GetTypeHash(const FTimespan& T) { return GetTypeHash(T.Ticks); }

enum class EDayOfWeek : uint8 { Sunday, Monday, Tuesday, Wednesday, Thursday, Friday, Saturday };

/**
 * Point in time (UTC, proleptic Gregorian calendar) as ticks since 0001-01-01 00:00:00.
 * Valid years are 1 to 9999. There is no time zone handling here; always UTC.
 */
struct FDateTime {
    /** Ticks at 1970-01-01 00:00:00. */
    static constexpr int64 UnixEpochTicks = 621355968000000000LL;

    int64 Ticks = 0;

    constexpr FDateTime() = default;
    constexpr explicit FDateTime(int64 InTicks) : Ticks(InTicks) {}

    /** The date must be valid (see Validate); an invalid date is a fatal error. */
    FDateTime(int32 Year, int32 Month, int32 Day, int32 Hour = 0, int32 Minute = 0, int32 Second = 0,
              int32 Millisecond = 0) {
        check(Validate(Year, Month, Day, Hour, Minute, Second, Millisecond));
        Ticks = DaysBeforeYear(Year) * FTimespan::TicksPerDay +
                static_cast<int64>(DaysBeforeMonth(Year, Month) + Day - 1) * FTimespan::TicksPerDay +
                Hour * FTimespan::TicksPerHour + Minute * FTimespan::TicksPerMinute +
                Second * FTimespan::TicksPerSecond + Millisecond * FTimespan::TicksPerMillisecond;
    }

    static constexpr bool IsLeapYear(int32 Year) {
        return (Year % 4 == 0) && ((Year % 100 != 0) || (Year % 400 == 0));
    }

    /** Month is 1..12. Returns 0 for an invalid month. */
    static constexpr int32 DaysInMonth(int32 Year, int32 Month) {
        constexpr int32 Days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        if (Month < 1 || Month > 12) {
            return 0;
        }
        return (Month == 2 && IsLeapYear(Year)) ? 29 : Days[Month - 1];
    }

    static constexpr int32 DaysInYear(int32 Year) { return IsLeapYear(Year) ? 366 : 365; }

    static constexpr bool Validate(int32 Year, int32 Month, int32 Day, int32 Hour, int32 Minute,
                                   int32 Second, int32 Millisecond) {
        return Year >= 1 && Year <= 9999 && Month >= 1 && Month <= 12 && Day >= 1 &&
               Day <= DaysInMonth(Year, Month) && Hour >= 0 && Hour <= 23 && Minute >= 0 &&
               Minute <= 59 && Second >= 0 && Second <= 59 && Millisecond >= 0 && Millisecond <= 999;
    }

    /** Current wall-clock time in UTC. */
    static FDateTime UtcNow() {
        const auto Since = std::chrono::system_clock::now().time_since_epoch();
        const int64 Micros = std::chrono::duration_cast<std::chrono::microseconds>(Since).count();
        return FDateTime(UnixEpochTicks + Micros * 10);
    }

    static constexpr FDateTime FromUnixTimestamp(int64 Seconds) {
        return FDateTime(UnixEpochTicks + Seconds * FTimespan::TicksPerSecond);
    }

    /** Whole seconds since 1970-01-01 (rounded toward the past for earlier dates). */
    constexpr int64 ToUnixTimestamp() const {
        const int64 Delta = Ticks - UnixEpochTicks;
        int64 Seconds = Delta / FTimespan::TicksPerSecond;
        if (Delta % FTimespan::TicksPerSecond < 0) {
            --Seconds;
        }
        return Seconds;
    }

    /** Fills Year (1..9999), Month (1..12) and Day (1..31). */
    constexpr void GetDate(int32& OutYear, int32& OutMonth, int32& OutDay) const {
        int64 N = Ticks / FTimespan::TicksPerDay;  // days since 0001-01-01
        const int64 Y400 = N / 146097;
        N -= Y400 * 146097;
        int64 Y100 = N / 36524;
        if (Y100 == 4) {
            Y100 = 3;
        }
        N -= Y100 * 36524;
        const int64 Y4 = N / 1461;
        N -= Y4 * 1461;
        int64 Y1 = N / 365;
        if (Y1 == 4) {
            Y1 = 3;
        }
        N -= Y1 * 365;
        OutYear = static_cast<int32>(Y400 * 400 + Y100 * 100 + Y4 * 4 + Y1 + 1);
        int32 Month = 1;
        int32 Remaining = static_cast<int32>(N);  // 0-based day of the year
        while (Remaining >= DaysInMonth(OutYear, Month)) {
            Remaining -= DaysInMonth(OutYear, Month);
            ++Month;
        }
        OutMonth = Month;
        OutDay = Remaining + 1;
    }

    constexpr int32 GetYear() const {
        int32 Y = 0, M = 0, D = 0;
        GetDate(Y, M, D);
        return Y;
    }
    constexpr int32 GetMonth() const {
        int32 Y = 0, M = 0, D = 0;
        GetDate(Y, M, D);
        return M;
    }
    constexpr int32 GetDay() const {
        int32 Y = 0, M = 0, D = 0;
        GetDate(Y, M, D);
        return D;
    }
    constexpr int32 GetHour() const { return static_cast<int32>((Ticks / FTimespan::TicksPerHour) % 24); }
    constexpr int32 GetMinute() const { return static_cast<int32>((Ticks / FTimespan::TicksPerMinute) % 60); }
    constexpr int32 GetSecond() const { return static_cast<int32>((Ticks / FTimespan::TicksPerSecond) % 60); }
    constexpr int32 GetMillisecond() const {
        return static_cast<int32>((Ticks / FTimespan::TicksPerMillisecond) % 1000);
    }

    /** 1..366 */
    constexpr int32 GetDayOfYear() const {
        int32 Y = 0, M = 0, D = 0;
        GetDate(Y, M, D);
        return DaysBeforeMonth(Y, M) + D;
    }

    constexpr EDayOfWeek GetDayOfWeek() const {
        // 0001-01-01 was a Monday in the proleptic Gregorian calendar.
        const int64 Days = Ticks / FTimespan::TicksPerDay;
        return static_cast<EDayOfWeek>((Days + 1) % 7);
    }

    constexpr FTimespan GetTimeOfDay() const { return FTimespan(Ticks % FTimespan::TicksPerDay); }

    /** Same day at 00:00:00. */
    constexpr FDateTime GetDateOnly() const {
        return FDateTime(Ticks - Ticks % FTimespan::TicksPerDay);
    }

    constexpr FDateTime operator+(FTimespan Span) const { return FDateTime(Ticks + Span.Ticks); }
    constexpr FDateTime operator-(FTimespan Span) const { return FDateTime(Ticks - Span.Ticks); }
    constexpr FTimespan operator-(FDateTime Other) const { return FTimespan(Ticks - Other.Ticks); }
    FDateTime& operator+=(FTimespan Span) {
        Ticks += Span.Ticks;
        return *this;
    }
    FDateTime& operator-=(FTimespan Span) {
        Ticks -= Span.Ticks;
        return *this;
    }

    constexpr bool operator==(const FDateTime&) const = default;
    constexpr auto operator<=>(const FDateTime&) const = default;

    /** "YYYY-MM-DD HH:MM:SS" */
    LString ToString() const {
        int32 Y = 0, M = 0, D = 0;
        GetDate(Y, M, D);
        return LString::Printf("%04d-%02d-%02d %02d:%02d:%02d", Y, M, D, GetHour(), GetMinute(), GetSecond());
    }

    /** "YYYY-MM-DDTHH:MM:SS.fffZ" */
    LString ToIso8601() const {
        int32 Y = 0, M = 0, D = 0;
        GetDate(Y, M, D);
        return LString::Printf("%04d-%02d-%02dT%02d:%02d:%02d.%03dZ", Y, M, D, GetHour(), GetMinute(),
                               GetSecond(), GetMillisecond());
    }

    /**
     * Parses "YYYY-MM-DDTHH:MM:SS.fffZ" or "YYYY-MM-DDTHH:MM:SSZ" (UTC only, exact digit counts).
     * Returns false and leaves Out untouched for anything else, including impossible dates.
     */
    static bool ParseIso8601(const char* Text, FDateTime& Out) {
        if (Text == nullptr) {
            return false;
        }
        int32 Fields[7] = {0, 0, 0, 0, 0, 0, 0};
        const int32 Digits[7] = {4, 2, 2, 2, 2, 2, 3};
        const char Separators[7] = {'-', '-', 'T', ':', ':', '\0', '\0'};
        int32 Pos = 0;
        for (int32 Field = 0; Field < 6; ++Field) {
            if (!ReadDigits(Text, Pos, Digits[Field], Fields[Field])) {
                return false;
            }
            if (Separators[Field] != '\0') {
                if (Text[Pos] != Separators[Field]) {
                    return false;
                }
                ++Pos;
            }
        }
        if (Text[Pos] == '.') {
            ++Pos;
            if (!ReadDigits(Text, Pos, Digits[6], Fields[6])) {
                return false;
            }
        }
        if (Text[Pos] != 'Z' || Text[Pos + 1] != '\0') {
            return false;
        }
        if (!Validate(Fields[0], Fields[1], Fields[2], Fields[3], Fields[4], Fields[5], Fields[6])) {
            return false;
        }
        Out = FDateTime(Fields[0], Fields[1], Fields[2], Fields[3], Fields[4], Fields[5], Fields[6]);
        return true;
    }

private:
    static constexpr int64 DaysBeforeYear(int32 Year) {
        const int64 Y = Year - 1;
        return Y * 365 + Y / 4 - Y / 100 + Y / 400;
    }

    /** Days in the year before the first day of Month (1..12). */
    static constexpr int32 DaysBeforeMonth(int32 Year, int32 Month) {
        int32 Total = 0;
        for (int32 M = 1; M < Month; ++M) {
            Total += DaysInMonth(Year, M);
        }
        return Total;
    }

    static bool ReadDigits(const char* Text, int32& Pos, int32 Count, int32& OutValue) {
        int32 Value = 0;
        for (int32 I = 0; I < Count; ++I) {
            const char Ch = Text[Pos + I];
            if (Ch < '0' || Ch > '9') {
                return false;
            }
            Value = Value * 10 + (Ch - '0');
        }
        Pos += Count;
        OutValue = Value;
        return true;
    }
};

inline uint32 GetTypeHash(const FDateTime& T) { return GetTypeHash(T.Ticks); }
