#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

#include "CoreTypes.h"

/** Final avalanche step of MurmurHash3: spreads bits so low bits suit bucket masks. */
constexpr uint32 MixHash32(uint32 H) {
    H ^= H >> 16;
    H *= 0x85ebca6bu;
    H ^= H >> 13;
    H *= 0xc2b2ae35u;
    H ^= H >> 16;
    return H;
}

/** FNV-1a over a byte range. */
inline uint32 HashBytes(const void* Data, std::size_t Size, uint32 Seed = 2166136261u) {
    const uint8* Bytes = static_cast<const uint8*>(Data);
    uint32 H = Seed;
    for (std::size_t I = 0; I < Size; ++I) {
        H ^= Bytes[I];
        H *= 16777619u;
    }
    return H;
}

/** FNV-1a over a null-terminated string (hashes characters, not the pointer). */
inline uint32 HashCString(const char* Str) {
    uint32 H = 2166136261u;
    if (Str == nullptr) {
        return H;
    }
    for (; *Str != '\0'; ++Str) {
        H ^= static_cast<uint8>(*Str);
        H *= 16777619u;
    }
    return H;
}

/** Order-dependent combine of two hashes. */
constexpr uint32 HashCombine(uint32 A, uint32 B) {
    return A ^ (B + 0x9e3779b9u + (A << 6) + (A >> 2));
}

/** Integers, bool and char types. Mixed so the low bits are well distributed. */
template <typename T, std::enable_if_t<std::is_integral_v<T>, int> = 0>
constexpr uint32 GetTypeHash(T Value) {
    if constexpr (sizeof(T) <= sizeof(uint32)) {
        return MixHash32(static_cast<uint32>(Value));
    } else {
        const uint64 Wide = static_cast<uint64>(Value);
        return MixHash32(HashCombine(static_cast<uint32>(Wide), static_cast<uint32>(Wide >> 32)));
    }
}

/** Enums hash like their underlying integer type. */
template <typename T, std::enable_if_t<std::is_enum_v<T>, int> = 0>
constexpr uint32 GetTypeHash(T Value) {
    return GetTypeHash(static_cast<std::underlying_type_t<T>>(Value));
}

/** Floats hash their bit pattern; -0.0 and 0.0 hash the same because they compare equal. */
inline uint32 GetTypeHash(float Value) {
    if (Value == 0.0f) {
        Value = 0.0f;
    }
    uint32 Bits = 0;
    std::memcpy(&Bits, &Value, sizeof(Bits));
    return GetTypeHash(Bits);
}

inline uint32 GetTypeHash(double Value) {
    if (Value == 0.0) {
        Value = 0.0;
    }
    uint64 Bits = 0;
    std::memcpy(&Bits, &Value, sizeof(Bits));
    return GetTypeHash(Bits);
}

/** Pointers hash the address, not the pointee. */
template <typename T>
inline uint32 GetTypeHash(const T* Ptr) {
    return GetTypeHash(reinterpret_cast<std::uintptr_t>(Ptr));
}

inline uint32 GetTypeHash(std::nullptr_t) {
    return 0;
}
