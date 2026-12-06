#pragma once

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>

#include "Assert.h"
#include "Containers/Array.h"
#include "CoreTypes.h"
#include "Templates/TypeHash.h"

/** Case rule for string comparison and search. */
enum class ESearchCase : uint8 { CaseSensitive, IgnoreCase };

/**
 * Dynamic string. Storage is UTF-8 bytes; Len() counts bytes, not code points.
 * Case folding (ToLower/ToUpper/IgnoreCase) is ASCII-only for now.
 */
class LString {
public:
    LString() = default;
    LString(const char* Str) : Data(Str != nullptr ? Str : "") {}
    LString(const char* Str, int32 InLen) {
        check(InLen >= 0);
        if (Str != nullptr && InLen > 0) {
            Data.assign(Str, static_cast<std::size_t>(InLen));
        }
    }

    /** printf-style formatting. */
    static LString Printf(const char* Format, ...) LSG_PRINTF_FORMAT(1, 2) {
        va_list Args;
        va_start(Args, Format);
        va_list ArgsCopy;
        va_copy(ArgsCopy, Args);
        const int Needed = std::vsnprintf(nullptr, 0, Format, Args);
        va_end(Args);
        LString Result;
        if (Needed > 0) {
            Result.Data.resize(static_cast<std::size_t>(Needed));
            std::vsnprintf(&Result.Data[0], static_cast<std::size_t>(Needed) + 1, Format,
                           ArgsCopy);
        }
        va_end(ArgsCopy);
        return Result;
    }

    static LString FromInt(int64 Value) { return Printf("%lld", static_cast<long long>(Value)); }

    int32 Len() const { return static_cast<int32>(Data.size()); }
    bool IsEmpty() const { return Data.empty(); }

    /** Null-terminated view of the contents (valid until the string changes). */
    const char* operator*() const { return Data.c_str(); }

    char operator[](int32 Index) const {
        check(Index >= 0 && Index < Len());
        return Data[static_cast<std::size_t>(Index)];
    }

    void Reset() { Data.clear(); }

    LString& operator+=(const LString& Other) {
        Data += Other.Data;
        return *this;
    }
    LString& operator+=(const char* Str) {
        if (Str != nullptr) {
            Data += Str;
        }
        return *this;
    }
    LString& operator+=(char Ch) {
        Data.push_back(Ch);
        return *this;
    }

    friend LString operator+(LString Lhs, const LString& Rhs) {
        Lhs += Rhs;
        return Lhs;
    }
    friend LString operator+(LString Lhs, const char* Rhs) {
        Lhs += Rhs;
        return Lhs;
    }

    friend bool operator==(const LString& A, const LString& B) { return A.Data == B.Data; }
    friend bool operator!=(const LString& A, const LString& B) { return A.Data != B.Data; }
    friend bool operator<(const LString& A, const LString& B) { return A.Data < B.Data; }

    bool Equals(const LString& Other, ESearchCase Case = ESearchCase::CaseSensitive) const {
        if (Case == ESearchCase::CaseSensitive) {
            return Data == Other.Data;
        }
        if (Data.size() != Other.Data.size()) {
            return false;
        }
        for (std::size_t I = 0; I < Data.size(); ++I) {
            if (FoldChar(Data[I]) != FoldChar(Other.Data[I])) {
                return false;
            }
        }
        return true;
    }

    /** Index of the first match at or after StartPos, or INDEX_NONE. */
    int32 Find(const LString& Sub, ESearchCase Case = ESearchCase::CaseSensitive,
               int32 StartPos = 0) const {
        if (StartPos < 0 || StartPos > Len()) {
            return INDEX_NONE;
        }
        if (Case == ESearchCase::CaseSensitive) {
            const std::size_t Pos = Data.find(Sub.Data, static_cast<std::size_t>(StartPos));
            return Pos == std::string::npos ? INDEX_NONE : static_cast<int32>(Pos);
        }
        const std::string Hay = Lowered(Data);
        const std::string Needle = Lowered(Sub.Data);
        const std::size_t Pos = Hay.find(Needle, static_cast<std::size_t>(StartPos));
        return Pos == std::string::npos ? INDEX_NONE : static_cast<int32>(Pos);
    }

    bool Contains(const LString& Sub, ESearchCase Case = ESearchCase::CaseSensitive) const {
        return Find(Sub, Case) != INDEX_NONE;
    }

    bool StartsWith(const LString& Prefix, ESearchCase Case = ESearchCase::CaseSensitive) const {
        if (Prefix.Len() > Len()) {
            return false;
        }
        return Left(Prefix.Len()).Equals(Prefix, Case);
    }

    bool EndsWith(const LString& Suffix, ESearchCase Case = ESearchCase::CaseSensitive) const {
        if (Suffix.Len() > Len()) {
            return false;
        }
        return Right(Suffix.Len()).Equals(Suffix, Case);
    }

    /** First Count bytes (clamped). */
    LString Left(int32 Count) const { return Mid(0, Count); }

    /** Last Count bytes (clamped). */
    LString Right(int32 Count) const {
        if (Count <= 0) {
            return LString();
        }
        if (Count >= Len()) {
            return *this;
        }
        return Mid(Len() - Count, Count);
    }

    /** Substring starting at Start with at most Count bytes (both clamped). */
    LString Mid(int32 Start, int32 Count = INDEX_NONE) const {
        if (Start < 0) {
            Start = 0;
        }
        if (Start >= Len() || Count == 0) {
            return LString();
        }
        const int32 Available = Len() - Start;
        if (Count < 0 || Count > Available) {
            Count = Available;
        }
        return LString(Data.c_str() + Start, Count);
    }

    LString ToLower() const {
        LString Result(*this);
        for (char& Ch : Result.Data) {
            if (Ch >= 'A' && Ch <= 'Z') {
                Ch = static_cast<char>(Ch - 'A' + 'a');
            }
        }
        return Result;
    }

    LString ToUpper() const {
        LString Result(*this);
        for (char& Ch : Result.Data) {
            if (Ch >= 'a' && Ch <= 'z') {
                Ch = static_cast<char>(Ch - 'a' + 'A');
            }
        }
        return Result;
    }

    /** Removes leading and trailing ASCII whitespace. */
    LString TrimStartAndEnd() const {
        std::size_t Begin = 0;
        std::size_t End = Data.size();
        while (Begin < End && IsSpace(Data[Begin])) {
            ++Begin;
        }
        while (End > Begin && IsSpace(Data[End - 1])) {
            --End;
        }
        return LString(Data.c_str() + Begin, static_cast<int32>(End - Begin));
    }

    /** Replaces every non-overlapping occurrence of From (case-sensitive). */
    LString Replace(const LString& From, const LString& To) const {
        if (From.IsEmpty()) {
            return *this;
        }
        LString Result;
        std::size_t Pos = 0;
        while (true) {
            const std::size_t Hit = Data.find(From.Data, Pos);
            if (Hit == std::string::npos) {
                Result.Data.append(Data, Pos, std::string::npos);
                break;
            }
            Result.Data.append(Data, Pos, Hit - Pos);
            Result.Data += To.Data;
            Pos = Hit + From.Data.size();
        }
        return Result;
    }

    /** Splits on Delimiter; keeps empty pieces. An empty string gives one empty piece. */
    TArray<LString> Split(const LString& Delimiter) const {
        TArray<LString> Parts;
        if (Delimiter.IsEmpty()) {
            Parts.Add(*this);
            return Parts;
        }
        std::size_t Pos = 0;
        while (true) {
            const std::size_t Hit = Data.find(Delimiter.Data, Pos);
            if (Hit == std::string::npos) {
                Parts.Add(LString(Data.c_str() + Pos, static_cast<int32>(Data.size() - Pos)));
                break;
            }
            Parts.Add(LString(Data.c_str() + Pos, static_cast<int32>(Hit - Pos)));
            Pos = Hit + Delimiter.Data.size();
        }
        return Parts;
    }

    uint32 GetHash() const { return HashBytes(Data.data(), Data.size()); }

private:
    static bool IsSpace(char Ch) {
        return Ch == ' ' || Ch == '\t' || Ch == '\n' || Ch == '\r' || Ch == '\f' || Ch == '\v';
    }
    static char FoldChar(char Ch) {
        return (Ch >= 'A' && Ch <= 'Z') ? static_cast<char>(Ch - 'A' + 'a') : Ch;
    }
    static std::string Lowered(const std::string& In) {
        std::string Out(In);
        for (char& Ch : Out) {
            Ch = FoldChar(Ch);
        }
        return Out;
    }

    std::string Data;
};

inline uint32 GetTypeHash(const LString& Str) {
    return Str.GetHash();
}
