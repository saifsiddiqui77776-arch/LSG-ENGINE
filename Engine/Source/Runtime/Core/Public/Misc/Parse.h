#pragma once

#include <cerrno>
#include <cmath>
#include <cstdlib>

#include "Containers/Array.h"
#include "Containers/LString.h"
#include "CoreTypes.h"

/**
 * Small text-to-value helpers shared by the config, console and command-line code.
 * All functions are strict: the whole text (ignoring surrounding spaces) must be the value.
 * Number parsing uses the C locale rules of strtoll/strtod.
 */
struct FParse {
    /** Accepts true/false, yes/no, on/off and 1/0 in any case. */
    static bool Bool(const LString& Text, bool& Out) {
        const LString Value = Text.TrimStartAndEnd();
        if (Value.Equals("true", ESearchCase::IgnoreCase) || Value.Equals("yes", ESearchCase::IgnoreCase) ||
            Value.Equals("on", ESearchCase::IgnoreCase) || Value == "1") {
            Out = true;
            return true;
        }
        if (Value.Equals("false", ESearchCase::IgnoreCase) || Value.Equals("no", ESearchCase::IgnoreCase) ||
            Value.Equals("off", ESearchCase::IgnoreCase) || Value == "0") {
            Out = false;
            return true;
        }
        return false;
    }

    /** Decimal integer with optional sign, or 0x-prefixed hex. Fails on overflow. */
    static bool Int64(const LString& Text, int64& Out) {
        const LString Value = Text.TrimStartAndEnd();
        if (Value.IsEmpty()) {
            return false;
        }
        const char* Begin = *Value;
        int Base = 10;
        const char* Digits = Begin;
        if (*Digits == '+' || *Digits == '-') {
            ++Digits;
        }
        if (Digits[0] == '0' && (Digits[1] == 'x' || Digits[1] == 'X')) {
            Base = 16;
        }
        errno = 0;
        char* End = nullptr;
        const long long Parsed = std::strtoll(Begin, &End, Base);
        if (End == Begin || *End != '\0' || errno == ERANGE) {
            return false;
        }
        Out = static_cast<int64>(Parsed);
        return true;
    }

    static bool Int32(const LString& Text, int32& Out) {
        int64 Wide = 0;
        if (!Int64(Text, Wide) || Wide < INT32_MIN || Wide > INT32_MAX) {
            return false;
        }
        Out = static_cast<int32>(Wide);
        return true;
    }

    /** Finite decimal number (also accepts exponent form). Rejects nan and inf. */
    static bool Double(const LString& Text, double& Out) {
        const LString Value = Text.TrimStartAndEnd();
        if (Value.IsEmpty()) {
            return false;
        }
        errno = 0;
        char* End = nullptr;
        const double Parsed = std::strtod(*Value, &End);
        if (End == *Value || *End != '\0' || !std::isfinite(Parsed)) {
            return false;
        }
        Out = Parsed;
        return true;
    }

    /**
     * Splits a line into tokens separated by spaces or tabs. A double quote starts and ends a
     * quoted section (spaces inside are kept, the quotes are removed), also in the middle of a
     * token: -Cmds="a b" gives the token -Cmds=a b. Inside quotes \" and \\ are escapes.
     * An empty pair of quotes gives an empty token. An unterminated quote runs to the end.
     */
    static TArray<LString> Tokenize(const LString& Line) {
        TArray<LString> Tokens;
        LString Current;
        bool bHasToken = false;
        bool bInQuotes = false;
        const int32 Length = Line.Len();
        for (int32 Index = 0; Index < Length; ++Index) {
            const char Ch = Line[Index];
            if (bInQuotes) {
                if (Ch == '\\' && Index + 1 < Length && (Line[Index + 1] == '"' || Line[Index + 1] == '\\')) {
                    Current += Line[Index + 1];
                    ++Index;
                } else if (Ch == '"') {
                    bInQuotes = false;
                } else {
                    Current += Ch;
                }
                continue;
            }
            if (Ch == '"') {
                bInQuotes = true;
                bHasToken = true;
            } else if (Ch == ' ' || Ch == '\t' || Ch == '\r' || Ch == '\n') {
                if (bHasToken) {
                    Tokens.Add(Current);
                    Current.Reset();
                    bHasToken = false;
                }
            } else {
                Current += Ch;
                bHasToken = true;
            }
        }
        if (bHasToken) {
            Tokens.Add(Current);
        }
        return Tokens;
    }
};
