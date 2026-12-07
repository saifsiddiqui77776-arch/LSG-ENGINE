#pragma once

#include <new>
#include <type_traits>
#include <utility>

#include "CoreTypes.h"
#include "Memory/LMalloc.h"
#include "Memory/MemoryUtils.h"

/**
 * Bump allocator over one fixed block of memory. Allocation is a pointer increment; there is
 * no per-allocation free. Memory comes back all at once with Reset(), or up to a saved point
 * with Mark()/Rewind(). Good for temporary data with a clear scope (one task, one import).
 *
 * - Alloc returns nullptr when the block is full or Size is 0; it never grows.
 * - Objects made with New/NewArray must be trivially destructible: no destructor ever runs.
 * - Not thread-safe; use one allocator per thread.
 */
class FLinearAllocator {
public:
    /** Allocates a block of InCapacity bytes from the active LMalloc and owns it. */
    explicit FLinearAllocator(size_t InCapacity);

    /** Uses memory owned by the caller, which must outlive this object. Nothing is freed. */
    FLinearAllocator(void* InBuffer, size_t InCapacity);

    ~FLinearAllocator();

    FLinearAllocator(const FLinearAllocator&) = delete;
    FLinearAllocator& operator=(const FLinearAllocator&) = delete;

    /** Uninitialized memory aligned to Alignment (power of two), or nullptr. */
    void* Alloc(size_t Size, size_t Alignment = FMemoryUtil::DefaultAlignment);

    /** Constructs one T in the block. Returns nullptr when out of space. */
    template <typename T, typename... Args>
    T* New(Args&&... InArgs) {
        static_assert(std::is_trivially_destructible_v<T>,
                      "FLinearAllocator never runs destructors");
        void* Memory = Alloc(sizeof(T), alignof(T));
        return Memory != nullptr ? ::new (Memory) T(std::forward<Args>(InArgs)...) : nullptr;
    }

    /** Value-initializes Count objects of type T. Returns nullptr for Count 0 or no space. */
    template <typename T>
    T* NewArray(size_t Count) {
        static_assert(std::is_trivially_destructible_v<T>,
                      "FLinearAllocator never runs destructors");
        if (Count == 0 || Count > MaxBytes() / sizeof(T)) {
            return nullptr;
        }
        void* Memory = Alloc(sizeof(T) * Count, alignof(T));
        if (Memory == nullptr) {
            return nullptr;
        }
        T* Items = static_cast<T*>(Memory);
        for (size_t Index = 0; Index < Count; ++Index) {
            ::new (static_cast<void*>(Items + Index)) T();
        }
        return Items;
    }

    /** Current position; pass it to Rewind to free everything allocated after it. */
    size_t Mark() const { return Offset; }
    /** Frees everything allocated after Marker (a value from Mark() taken earlier). */
    void Rewind(size_t Marker);
    /** Frees everything. The peak is kept. */
    void Reset() { Offset = 0; }

    size_t GetCapacity() const { return Capacity; }
    size_t GetUsed() const { return Offset; }
    size_t GetRemaining() const { return Capacity - Offset; }
    /** Highest GetUsed() reached since construction. */
    size_t GetPeakUsed() const { return Peak; }

    /** True when Pointer lies inside the block. */
    bool Owns(const void* Pointer) const;

private:
    static constexpr size_t MaxBytes() { return ~static_cast<size_t>(0); }

    LMalloc* Source = nullptr;
    uint8* Buffer = nullptr;
    size_t Capacity = 0;
    size_t Offset = 0;
    size_t Peak = 0;
    bool bOwnsBuffer = false;
};
