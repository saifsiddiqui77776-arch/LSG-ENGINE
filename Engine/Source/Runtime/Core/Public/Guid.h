#pragma once

#include <cstdio>
#include <random>

#include "Containers/LString.h"
#include "CoreTypes.h"
#include "Templates/TypeHash.h"

/**
 * 128-bit globally unique id. Text form is lowercase "xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx"
 * (the 32 hex digits are A, B, C, D in order, 8 digits each). The all-zero guid is invalid.
 */
struct FGuid {
    uint32 A = 0;
    uint32 B = 0;
    uint32 C = 0;
    uint32 D = 0;

    constexpr FGuid() = default;
    constexpr FGuid(uint32 InA, uint32 InB, uint32 InC, uint32 InD) : A(InA), B(InB), C(InC), D(InD) {}

    /** Random (version 4) guid from a per-thread generator seeded by the OS. */
    static FGuid NewGuid() {
        thread_local std::mt19937_64 Generator{std::random_device{}()};
        const uint64 Hi = Generator();
        const uint64 Lo = Generator();
        FGuid Result(static_cast<uint32>(Hi >> 32), static_cast<uint32>(Hi),
                     static_cast<uint32>(Lo >> 32), static_cast<uint32>(Lo));
        Result.B = (Result.B & 0xFFFF0FFFu) | 0x00004000u;  // version 4
        Result.C = (Result.C & 0x3FFFFFFFu) | 0x80000000u;  // RFC 4122 variant
        return Result;
    }

    constexpr bool IsValid() const { return (A | B | C | D) != 0; }

    void Invalidate() { *this = FGuid(); }

    friend constexpr bool operator==(const FGuid& X, const FGuid& Y) {
        return X.A == Y.A && X.B == Y.B && X.C == Y.C && X.D == Y.D;
    }
    friend constexpr bool operator!=(const FGuid& X, const FGuid& Y) { return !(X == Y); }

    /** Total order (A, then B, C, D) so guids can be sorted. */
    friend constexpr bool operator<(const FGuid& X, const FGuid& Y) {
        if (X.A != Y.A) return X.A < Y.A;
        if (X.B != Y.B) return X.B < Y.B;
        if (X.C != Y.C) return X.C < Y.C;
        return X.D < Y.D;
    }

    /** 36 characters, lowercase, dashes after digits 8, 12, 16 and 20. */
    LString ToString() const {
        return LString::Printf("%08x-%04x-%04x-%04x-%04x%08x", A, B >> 16, B & 0xFFFFu, C >> 16,
                               C & 0xFFFFu, D);
    }

    /**
     * Parses the dashed 36-character form or 32 plain hex digits (any letter case).
     * Returns false and leaves Out untouched on any other input.
     */
    static bool Parse(const char* Text, FGuid& Out) {
        if (Text == nullptr) {
            return false;
        }
        uint32 Digits[32];
        int32 Count = 0;
        int32 Index = 0;
        bool bDashed = false;
        for (; Text[Index] != '\0'; ++Index) {
            const char Ch = Text[Index];
            if (Ch == '-') {
                // Dashes are only allowed in the canonical places, after 8, 12, 16 and 20 digits.
                if (!(Count == 8 || Count == 12 || Count == 16 || Count == 20)) {
                    return false;
                }
                bDashed = true;
                continue;
            }
            if (Count >= 32) {
                return false;
            }
            uint32 Value = 0;
            if (Ch >= '0' && Ch <= '9') {
                Value = static_cast<uint32>(Ch - '0');
            } else if (Ch >= 'a' && Ch <= 'f') {
                Value = static_cast<uint32>(Ch - 'a') + 10u;
            } else if (Ch >= 'A' && Ch <= 'F') {
                Value = static_cast<uint32>(Ch - 'A') + 10u;
            } else {
                return false;
            }
            Digits[Count++] = Value;
        }
        if (Count != 32) {
            return false;
        }
        if (bDashed && Index != 36) {
            return false;  // all four dashes are required in the dashed form
        }
        uint32 Words[4] = {0, 0, 0, 0};
        for (int32 I = 0; I < 32; ++I) {
            Words[I / 8] = (Words[I / 8] << 4) | Digits[I];
        }
        Out = FGuid(Words[0], Words[1], Words[2], Words[3]);
        return true;
    }

    static bool Parse(const LString& Text, FGuid& Out) { return Parse(*Text, Out); }
};

inline uint32 GetTypeHash(const FGuid& Guid) {
    return HashCombine(HashCombine(GetTypeHash(Guid.A), GetTypeHash(Guid.B)),
                       HashCombine(GetTypeHash(Guid.C), GetTypeHash(Guid.D)));
}
