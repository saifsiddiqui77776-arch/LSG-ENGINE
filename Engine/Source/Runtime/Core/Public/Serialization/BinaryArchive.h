#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <span>
#include <type_traits>

#include "Containers/Array.h"
#include "Containers/LString.h"
#include "Guid.h"
#include "Math/Color.h"
#include "Math/Quat.h"
#include "Math/Vector2D.h"
#include "Name.h"

class LObject;
class LStruct;

/** Bounds for one archive operation. Allocation accounting is shared by all nested readers. */
struct FArchiveLimits {
    uint32 MaxBytes = 64u * 1024u * 1024u;
    uint64 MaxAllocationBytes = 128ull * 1024ull * 1024ull;
    uint32 MaxStringBytes = 1024u * 1024u;
    uint32 MaxArrayElements = 1024u * 1024u;
    uint32 MaxObjects = 100000;
    uint32 MaxProperties = 65536;
    uint32 MaxDepth = 64;
};

/** Per-operation state; the first failure wins. Reference IDs are local to one saved graph. */
struct FBinaryArchiveContext {
    explicit FBinaryArchiveContext(const FArchiveLimits& InLimits = {}) : Limits(InLimits) {}
    FArchiveLimits Limits;
    LString Error;
    std::function<bool(const LObject*, uint32&)> SaveReference;
    std::function<LObject*(uint32)> LoadReference;

    bool Fail(const char* Message) {
        if (Error.IsEmpty()) { Error = Message; }
        return false;
    }
    bool Allocate(uint64 Bytes) {
        if (Bytes > Limits.MaxAllocationBytes || AllocatedBytes > Limits.MaxAllocationBytes - Bytes) {
            return Fail("Archive allocation limit exceeded");
        }
        AllocatedBytes += Bytes;
        return true;
    }

private:
    uint64 AllocatedBytes = 0;
};

/** Portable, bounded little-endian writer. No C++ layout, padding or pointer bytes reach disk. */
class FBinaryWriter {
public:
    explicit FBinaryWriter(FBinaryArchiveContext& InContext, uint32 InDepth = 0)
        : Context(InContext), Depth(InDepth) {
        if (Depth > Context.Limits.MaxDepth) { Fail("Archive nesting limit exceeded"); }
    }
    bool IsOk() const { return Context.Error.IsEmpty(); }
    bool Fail(const char* Message) { return Context.Fail(Message); }
    FBinaryArchiveContext& GetContext() const { return Context; }
    uint32 GetDepth() const { return Depth; }
    const TArray<uint8>& GetData() const { return Data; }
    TArray<uint8> TakeData() { return std::move(Data); }

    bool WriteBytes(std::span<const uint8> Bytes);
    template <typename T> requires(std::is_integral_v<T> && !std::is_same_v<T, bool>)
    bool Write(T Value) {
        using U = std::make_unsigned_t<T>;
        const U Bits = std::bit_cast<U>(Value);
        uint8 Bytes[sizeof(T)];
        for (std::size_t Index = 0; Index < sizeof(T); ++Index) {
            Bytes[Index] = static_cast<uint8>(Bits >> (Index * 8));
        }
        return WriteBytes(Bytes);
    }
    bool Write(bool Value) { return Write(static_cast<uint8>(Value ? 1 : 0)); }
    bool Write(float Value) { return Write(std::bit_cast<uint32>(Value)); }
    bool Write(double Value) { return Write(std::bit_cast<uint64>(Value)); }
    bool Write(const LString& Value);
    bool Write(LName Value) { return Write(Value.ToString()); }
    bool Write(const FGuid& Value) { return WriteValues(Value.A, Value.B, Value.C, Value.D); }
    bool Write(const FVector& Value) { return WriteValues(Value.X, Value.Y, Value.Z); }
    bool Write(const FVector2D& Value) { return WriteValues(Value.X, Value.Y); }
    bool Write(const FRotator& Value) { return WriteValues(Value.Pitch, Value.Yaw, Value.Roll); }
    bool Write(const FQuat& Value) { return WriteValues(Value.X, Value.Y, Value.Z, Value.W); }
    bool Write(const FColor& Value) { return WriteValues(Value.R, Value.G, Value.B, Value.A); }
    bool Write(const FLinearColor& Value) { return WriteValues(Value.R, Value.G, Value.B, Value.A); }

    /** Length-prefixed payload; children share errors and limits. */
    bool WriteBlock(const FBinaryWriter& Block);
    /** Tagged, length-delimited reflected fields, including inherited fields; skips Transient. */
    bool WriteStruct(const LStruct& Type, const void* Instance);

private:
    template <typename... T> bool WriteValues(const T&... Values) { return (Write(Values) && ...); }
    FBinaryArchiveContext& Context;
    uint32 Depth;
    TArray<uint8> Data;
};

/** Non-owning bounded reader. Callers retain input storage; a failed read returns false. */
class FBinaryReader {
public:
    FBinaryReader(FBinaryArchiveContext& InContext, std::span<const uint8> InData, uint32 InDepth = 0)
        : Context(InContext), Depth(InDepth), Data(InData) {
        if (Depth > Context.Limits.MaxDepth) { Fail("Archive nesting limit exceeded"); }
        if (Data.size() > Context.Limits.MaxBytes) { Fail("Archive byte limit exceeded"); }
    }
    bool IsOk() const { return Context.Error.IsEmpty(); }
    bool Fail(const char* Message) { return Context.Fail(Message); }
    FBinaryArchiveContext& GetContext() const { return Context; }
    uint32 GetDepth() const { return Depth; }
    std::size_t Remaining() const { return Data.size() - Position; }
    bool AtEnd() const { return IsOk() && Remaining() == 0; }

    bool ReadBytes(std::size_t Size, std::span<const uint8>& Out);
    template <typename T> requires(std::is_integral_v<T> && !std::is_same_v<T, bool>)
    bool Read(T& Value) {
        std::span<const uint8> Bytes;
        if (!ReadBytes(sizeof(T), Bytes)) { return false; }
        using U = std::make_unsigned_t<T>;
        U Bits = 0;
        for (std::size_t Index = 0; Index < sizeof(T); ++Index) {
            Bits = static_cast<U>(Bits | (static_cast<U>(Bytes[Index]) << (Index * 8)));
        }
        Value = std::bit_cast<T>(Bits);
        return true;
    }
    bool Read(bool& Value);
    bool Read(float& Value) {
        uint32 Bits = 0;
        if (!Read(Bits)) { return false; }
        Value = std::bit_cast<float>(Bits);
        return true;
    }
    bool Read(double& Value) {
        uint64 Bits = 0;
        if (!Read(Bits)) { return false; }
        Value = std::bit_cast<double>(Bits);
        return true;
    }
    bool Read(LString& Value);
    /** Name bytes must contain no NUL; LString values can contain embedded NUL bytes. */
    bool Read(LName& Value);
    bool Read(FGuid& Value) { return ReadValues(Value.A, Value.B, Value.C, Value.D); }
    bool Read(FVector& Value) { return ReadValues(Value.X, Value.Y, Value.Z); }
    bool Read(FVector2D& Value) { return ReadValues(Value.X, Value.Y); }
    bool Read(FRotator& Value) { return ReadValues(Value.Pitch, Value.Yaw, Value.Roll); }
    bool Read(FQuat& Value) { return ReadValues(Value.X, Value.Y, Value.Z, Value.W); }
    bool Read(FColor& Value) { return ReadValues(Value.R, Value.G, Value.B, Value.A); }
    bool Read(FLinearColor& Value) { return ReadValues(Value.R, Value.G, Value.B, Value.A); }
    bool ReadBlock(std::span<const uint8>& Out);
    /** Missing fields retain defaults; unknown fields are skipped; incompatible known fields fail.
     * This low-level operation may partially modify Instance. Object-graph loading stages all data.
     */
    bool ReadStruct(const LStruct& Type, void* Instance);

private:
    template <typename... T> bool ReadValues(T&... Values) { return (Read(Values) && ...); }
    FBinaryArchiveContext& Context;
    uint32 Depth;
    std::span<const uint8> Data;
    std::size_t Position = 0;
};
