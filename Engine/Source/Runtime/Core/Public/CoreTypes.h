#pragma once

#include <cstddef>
#include <cstdint>

using int8 = std::int8_t;
using uint8 = std::uint8_t;
using int16 = std::int16_t;
using uint16 = std::uint16_t;
using int32 = std::int32_t;
using uint32 = std::uint32_t;
using int64 = std::int64_t;
using uint64 = std::uint64_t;

static_assert(sizeof(int8) == 1 && sizeof(uint8) == 1, "8-bit types");
static_assert(sizeof(int16) == 2 && sizeof(uint16) == 2, "16-bit types");
static_assert(sizeof(int32) == 4 && sizeof(uint32) == 4, "32-bit types");
static_assert(sizeof(int64) == 8 && sizeof(uint64) == 8, "64-bit types");

#if defined(__GNUC__) || defined(__clang__)
#define LSG_LIKELY(x) __builtin_expect(!!(x), 1)
#define LSG_UNLIKELY(x) __builtin_expect(!!(x), 0)
#define LSG_FORCEINLINE inline __attribute__((always_inline))
#define LSG_PRINTF_FORMAT(FormatIndex, ArgsIndex) \
    __attribute__((format(printf, FormatIndex, ArgsIndex)))
#else
#define LSG_LIKELY(x) (!!(x))
#define LSG_UNLIKELY(x) (!!(x))
#define LSG_FORCEINLINE inline
#define LSG_PRINTF_FORMAT(FormatIndex, ArgsIndex)
#endif
