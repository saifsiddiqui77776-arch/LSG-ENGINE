#pragma once

#include <cstddef>
#include <new>
#include <type_traits>
#include <utility>

#include "Assert.h"
#include "Containers/Array.h"
#include "CoreTypes.h"

/**
 * Array with stable indices. Removing an element leaves a hole and puts the slot on a free
 * list; the next Add reuses the most recently freed slot. Indices of other elements never
 * change. Iteration skips holes.
 */
template <typename T>
class TSparseArray {
    struct FSlot {
        union {
            alignas(T) unsigned char Bytes[sizeof(T)];
            int32 NextFree;
        };
        bool bAllocated;
    };

public:
    using ElementType = T;

    /** Forward iterator over allocated slots only. */
    template <bool bConst>
    class TIteratorBase {
    public:
        using ArrayType = std::conditional_t<bConst, const TSparseArray, TSparseArray>;
        using ReferenceType = std::conditional_t<bConst, const T&, T&>;
        using PointerType = std::conditional_t<bConst, const T*, T*>;

        TIteratorBase(ArrayType* InArray, int32 InIndex) : Array(InArray), Index(InIndex) {
            SkipFree();
        }

        ReferenceType operator*() const { return *Array->ElementPtr(Index); }
        PointerType operator->() const { return Array->ElementPtr(Index); }

        TIteratorBase& operator++() {
            ++Index;
            SkipFree();
            return *this;
        }

        int32 GetIndex() const { return Index; }
        bool operator==(const TIteratorBase& Other) const { return Index == Other.Index; }
        bool operator!=(const TIteratorBase& Other) const { return Index != Other.Index; }

    private:
        void SkipFree() {
            while (Index < Array->NumSlots && !Array->Slots[Index].bAllocated) {
                ++Index;
            }
        }

        ArrayType* Array;
        int32 Index;
    };

    TSparseArray() = default;

    TSparseArray(const TSparseArray& Other) { CopyFrom(Other); }

    TSparseArray(TSparseArray&& Other) noexcept { MoveFrom(Other); }

    TSparseArray& operator=(const TSparseArray& Other) {
        if (this != &Other) {
            Empty();
            CopyFrom(Other);
        }
        return *this;
    }

    TSparseArray& operator=(TSparseArray&& Other) noexcept {
        if (this != &Other) {
            Empty();
            MoveFrom(Other);
        }
        return *this;
    }

    ~TSparseArray() { Empty(); }

    /** Number of live elements. */
    int32 Num() const { return NumAllocated; }
    bool IsEmpty() const { return NumAllocated == 0; }
    /** One past the highest slot index ever handed out (live elements plus holes). */
    int32 GetMaxIndex() const { return NumSlots; }
    /** Number of slots that fit without reallocating. */
    int32 Max() const { return Capacity; }

    bool IsValidIndex(int32 Index) const {
        return Index >= 0 && Index < NumSlots && Slots[Index].bAllocated;
    }

    T& operator[](int32 Index) {
        check(IsValidIndex(Index));
        return *ElementPtr(Index);
    }

    const T& operator[](int32 Index) const {
        check(IsValidIndex(Index));
        return *ElementPtr(Index);
    }

    /** Adds an element and returns its stable index. Safe even if Item lives in this array. */
    int32 Add(const T& Item) { return Emplace(Item); }
    int32 Add(T&& Item) { return Emplace(std::move(Item)); }

    template <typename... Args>
    int32 Emplace(Args&&... InArgs) {
        int32 Index = INDEX_NONE;
        if (FreeListHead != INDEX_NONE) {
            Index = FreeListHead;
            const int32 Next = Slots[Index].NextFree;
            ::new (static_cast<void*>(Slots[Index].Bytes)) T(std::forward<Args>(InArgs)...);
            FreeListHead = Next;
        } else if (NumSlots < Capacity) {
            Index = NumSlots++;
            ::new (static_cast<void*>(Slots[Index].Bytes)) T(std::forward<Args>(InArgs)...);
        } else {
            // Construct the new element in the new buffer BEFORE moving the old ones, so
            // arguments that reference elements of this array stay valid.
            const int32 NewCapacity = GrowCapacity(Capacity);
            FSlot* NewSlots = AllocateSlots(NewCapacity);
            Index = NumSlots;
            ::new (static_cast<void*>(NewSlots[Index].Bytes)) T(std::forward<Args>(InArgs)...);
            RelocateInto(NewSlots, NewCapacity);
            ++NumSlots;
        }
        Slots[Index].bAllocated = true;
        ++NumAllocated;
        return Index;
    }

    /** Destroys the element at Index and leaves a hole. */
    void RemoveAt(int32 Index) {
        check(IsValidIndex(Index));
        ElementPtr(Index)->~T();
        Slots[Index].bAllocated = false;
        Slots[Index].NextFree = FreeListHead;
        FreeListHead = Index;
        --NumAllocated;
    }

    /** Destroys all elements but keeps the memory. */
    void Reset() {
        DestroyElements();
        NumSlots = 0;
        NumAllocated = 0;
        FreeListHead = INDEX_NONE;
    }

    /** Destroys all elements and frees the memory. */
    void Empty() {
        Reset();
        FreeSlots(Slots);
        Slots = nullptr;
        Capacity = 0;
    }

    void Reserve(int32 NewMax) {
        if (NewMax > Capacity) {
            RelocateInto(AllocateSlots(NewMax), NewMax);
        }
    }

    TIteratorBase<false> begin() { return TIteratorBase<false>(this, 0); }
    TIteratorBase<false> end() { return TIteratorBase<false>(this, NumSlots); }
    TIteratorBase<true> begin() const { return TIteratorBase<true>(this, 0); }
    TIteratorBase<true> end() const { return TIteratorBase<true>(this, NumSlots); }

private:
    T* ElementPtr(int32 Index) {
        return std::launder(reinterpret_cast<T*>(Slots[Index].Bytes));
    }

    const T* ElementPtr(int32 Index) const {
        return std::launder(reinterpret_cast<const T*>(Slots[Index].Bytes));
    }

    static int32 GrowCapacity(int32 Current) {
        check(Current <= 0x3fffffff);
        return Current < 4 ? 4 : Current * 2;
    }

    static FSlot* AllocateSlots(int32 Count) {
        check(Count > 0);
        return static_cast<FSlot*>(::operator new(
            sizeof(FSlot) * static_cast<std::size_t>(Count), std::align_val_t(alignof(FSlot))));
    }

    static void FreeSlots(FSlot* Pointer) {
        if (Pointer != nullptr) {
            ::operator delete(Pointer, std::align_val_t(alignof(FSlot)));
        }
    }

    /** Moves slots [0, NumSlots) into NewSlots, frees the old buffer and adopts the new one. */
    void RelocateInto(FSlot* NewSlots, int32 NewCapacity) {
        for (int32 I = 0; I < NumSlots; ++I) {
            if (Slots[I].bAllocated) {
                ::new (static_cast<void*>(NewSlots[I].Bytes)) T(std::move(*ElementPtr(I)));
                ElementPtr(I)->~T();
                NewSlots[I].bAllocated = true;
            } else {
                NewSlots[I].NextFree = Slots[I].NextFree;
                NewSlots[I].bAllocated = false;
            }
        }
        FreeSlots(Slots);
        Slots = NewSlots;
        Capacity = NewCapacity;
    }

    void DestroyElements() {
        if constexpr (!std::is_trivially_destructible_v<T>) {
            for (int32 I = 0; I < NumSlots; ++I) {
                if (Slots[I].bAllocated) {
                    ElementPtr(I)->~T();
                }
            }
        }
    }

    /** Requires this array to be empty with no memory. */
    void CopyFrom(const TSparseArray& Other) {
        if (Other.NumSlots > 0) {
            Slots = AllocateSlots(Other.NumSlots);
            Capacity = Other.NumSlots;
            for (int32 I = 0; I < Other.NumSlots; ++I) {
                if (Other.Slots[I].bAllocated) {
                    ::new (static_cast<void*>(Slots[I].Bytes)) T(*Other.ElementPtr(I));
                    Slots[I].bAllocated = true;
                } else {
                    Slots[I].NextFree = Other.Slots[I].NextFree;
                    Slots[I].bAllocated = false;
                }
            }
        }
        NumSlots = Other.NumSlots;
        NumAllocated = Other.NumAllocated;
        FreeListHead = Other.FreeListHead;
    }

    /** Requires this array to be empty with no memory. */
    void MoveFrom(TSparseArray& Other) {
        Slots = Other.Slots;
        NumSlots = Other.NumSlots;
        Capacity = Other.Capacity;
        NumAllocated = Other.NumAllocated;
        FreeListHead = Other.FreeListHead;
        Other.Slots = nullptr;
        Other.NumSlots = 0;
        Other.Capacity = 0;
        Other.NumAllocated = 0;
        Other.FreeListHead = INDEX_NONE;
    }

    FSlot* Slots = nullptr;
    int32 NumSlots = 0;
    int32 Capacity = 0;
    int32 NumAllocated = 0;
    int32 FreeListHead = INDEX_NONE;
};
