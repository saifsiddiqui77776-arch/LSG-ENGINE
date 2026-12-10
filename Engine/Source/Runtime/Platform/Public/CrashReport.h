#pragma once

#include <cstddef>
#include <cstdint>

/** Bounded, allocation-free text builders used from native signal handlers.
 * Every function tolerates a null buffer, a zero size and truncation; the
 * result is always null-terminated when Size is non-zero. */
namespace CrashReport {

namespace Detail {

inline void AppendChar(char*& Cursor, char* End, char Value) {
    if (Cursor < End) *Cursor++ = Value;
}

inline void AppendText(char*& Cursor, char* End, const char* Text) {
    if (Text == nullptr) return;
    while (*Text != '\0') AppendChar(Cursor, End, *Text++);
}

inline void AppendUnsigned(char*& Cursor, char* End, std::uint64_t Value) {
    char Digits[20];
    int Count = 0;
    do {
        Digits[Count++] = static_cast<char>('0' + Value % 10);
        Value /= 10;
    } while (Value != 0);
    while (Count > 0) AppendChar(Cursor, End, Digits[--Count]);
}

inline void AppendSigned(char*& Cursor, char* End, std::int64_t Value) {
    if (Value < 0) {
        AppendChar(Cursor, End, '-');
        // Negating INT64_MIN is undefined; shift first and add the missing one.
        const std::uint64_t Magnitude = static_cast<std::uint64_t>(-(Value + 1)) + 1;
        AppendUnsigned(Cursor, End, Magnitude);
    } else {
        AppendUnsigned(Cursor, End, static_cast<std::uint64_t>(Value));
    }
}

inline void AppendHex(char*& Cursor, char* End, std::uintptr_t Value) {
    constexpr int DigitCount = sizeof(std::uintptr_t) * 2;
    for (int Index = DigitCount - 1; Index >= 0; --Index) {
        const unsigned Nibble = static_cast<unsigned>((Value >> (Index * 4)) & 0xfu);
        AppendChar(Cursor, End,
                   static_cast<char>(Nibble < 10 ? '0' + Nibble : 'a' + (Nibble - 10)));
    }
}

inline char* Begin(char* Out, std::size_t Size) {
    if (Out == nullptr || Size == 0) return nullptr;
    return Out;
}

}  // namespace Detail

/** "signal=11 code=1 pid=123 tid=456 addr=0x0000000000001234\n" */
inline void FormatHeader(char* Out, std::size_t Size, int Signal, int Code,
                         std::uintptr_t Address, std::int64_t Pid, std::int64_t Tid) {
    char* Cursor = Detail::Begin(Out, Size);
    if (Cursor == nullptr) return;
    char* End = Out + Size - 1;
    Detail::AppendText(Cursor, End, "signal=");
    Detail::AppendSigned(Cursor, End, Signal);
    Detail::AppendText(Cursor, End, " code=");
    Detail::AppendSigned(Cursor, End, Code);
    Detail::AppendText(Cursor, End, " pid=");
    Detail::AppendSigned(Cursor, End, Pid);
    Detail::AppendText(Cursor, End, " tid=");
    Detail::AppendSigned(Cursor, End, Tid);
    Detail::AppendText(Cursor, End, " addr=0x");
    Detail::AppendHex(Cursor, End, Address);
    Detail::AppendText(Cursor, End, "\n");
    *Cursor = '\0';
}

/** "  0x0000000000000abc\n" */
inline void FormatFrame(char* Out, std::size_t Size, std::uintptr_t Frame) {
    char* Cursor = Detail::Begin(Out, Size);
    if (Cursor == nullptr) return;
    char* End = Out + Size - 1;
    Detail::AppendText(Cursor, End, "  0x");
    Detail::AppendHex(Cursor, End, Frame);
    Detail::AppendText(Cursor, End, "\n");
    *Cursor = '\0';
}

/** Joins one relative path below a folder: "Dir/Relative". */
inline void FormatPath(char* Out, std::size_t Size, const char* Directory,
                       const char* Relative) {
    char* Cursor = Detail::Begin(Out, Size);
    if (Cursor == nullptr) return;
    char* End = Out + Size - 1;
    Detail::AppendText(Cursor, End, Directory);
    if (Directory != nullptr && Directory[0] != '\0') Detail::AppendChar(Cursor, End, '/');
    Detail::AppendText(Cursor, End, Relative);
    *Cursor = '\0';
}

}  // namespace CrashReport
