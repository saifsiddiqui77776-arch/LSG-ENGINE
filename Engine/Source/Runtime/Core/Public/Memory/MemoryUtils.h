#pragma once

#include <cstddef>
#include <cstdint>

#include "CoreTypes.h"

/** Small helpers for alignment arithmetic. Alignments must be powers of two. */
struct FMemoryUtil {
    /** Alignment used when the caller does not ask for one (fits NEON vectors and max_align_t). */
    static constexpr size_t DefaultAlignment = 16;

    static constexpr bool IsPowerOfTwo(size_t Value) {
        return Value != 0 && (Value & (Value - 1)) == 0;
    }

    /** Rounds Value up to the next multiple of Alignment. Does not check for overflow. */
    static constexpr size_t AlignUp(size_t Value, size_t Alignment) {
        return (Value + (Alignment - 1)) & ~(Alignment - 1);
    }

    static constexpr bool IsSizeAligned(size_t Value, size_t Alignment) {
        return (Value & (Alignment - 1)) == 0;
    }

    static bool IsPointerAligned(const void* Pointer, size_t Alignment) {
        return (reinterpret_cast<std::uintptr_t>(Pointer) & (Alignment - 1)) == 0;
    }
};
