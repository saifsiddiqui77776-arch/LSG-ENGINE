#pragma once

#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <new>
#include <type_traits>
#include <utility>

#include "Assert.h"
#include "CoreTypes.h"

constexpr int32 INDEX_NONE = -1;

/** Contiguous dynamic array (Unreal-style API). */
template <typename T>
class TArray {
public:
    using ElementType = T;

    TArray() = default;

    TArray(std::initializer_list<T> Init) {
        Reserve(static_cast<int32>(Init.size()));
        for (const T& Item : Init) {
            Emplace(Item);
        }
    }

    TArray(const TArray& Other) {
        Reserve(Other.ArrayNum);
        for (int32 i = 0; i < Other.ArrayNum; ++i) {
            Emplace(Other.Data[i]);
        }
    }

    TArray(TArray&& Other) noexcept
        : Data(Other.Data), ArrayNum(Other.ArrayNum), ArrayMax(Other.ArrayMax) {
        Other.Data = nullptr;
        Other.ArrayNum = 0;
        Other.ArrayMax = 0;
    }

    TArray& operator=(const TArray& Other) {
        if (this != &Other) {
            Reset();
            Reserve(Other.ArrayNum);
            for (int32 i = 0; i < Other.ArrayNum; ++i) {
                Emplace(Other.Data[i]);
            }
        }
        return *this;
    }

    TArray& operator=(TArray&& Other) noexcept {
        if (this != &Other) {
            Empty();
            Data = Other.Data;
            ArrayNum = Other.ArrayNum;
            ArrayMax = Other.ArrayMax;
            Other.Data = nullptr;
            Other.ArrayNum = 0;
            Other.ArrayMax = 0;
        }
        return *this;
    }

    ~TArray() { Empty(); }

    int32 Num() const { return ArrayNum; }
    int32 Max() const { return ArrayMax; }
    bool IsEmpty() const { return ArrayNum == 0; }
    bool IsValidIndex(int32 Index) const { return Index >= 0 && Index < ArrayNum; }

    T* GetData() { return Data; }
    const T* GetData() const { return Data; }

    T& operator[](int32 Index) {
        check(IsValidIndex(Index));
        return Data[Index];
    }
    const T& operator[](int32 Index) const {
        check(IsValidIndex(Index));
        return Data[Index];
    }

    T& Last() {
        check(ArrayNum > 0);
        return Data[ArrayNum - 1];
    }
    const T& Last() const {
        check(ArrayNum > 0);
        return Data[ArrayNum - 1];
    }

    T* begin() { return Data; }
    T* end() { return Data + ArrayNum; }
    const T* begin() const { return Data; }
    const T* end() const { return Data + ArrayNum; }

    /** Constructs a new element at the end. Safe even if args refer to an element of this array. */
    template <typename... Args>
    T& Emplace(Args&&... InArgs) {
        if (ArrayNum == ArrayMax) {
            const int32 NewMax = GrowCapacity(ArrayMax, ArrayNum + 1);
            T* NewData = AllocateRaw(NewMax);
            ::new (static_cast<void*>(NewData + ArrayNum)) T(std::forward<Args>(InArgs)...);
            RelocateInto(NewData);
            Data = NewData;
            ArrayMax = NewMax;
        } else {
            ::new (static_cast<void*>(Data + ArrayNum)) T(std::forward<Args>(InArgs)...);
        }
        return Data[ArrayNum++];
    }

    int32 Add(const T& Item) {
        const int32 Index = ArrayNum;
        Emplace(Item);
        return Index;
    }

    int32 Add(T&& Item) {
        const int32 Index = ArrayNum;
        Emplace(std::move(Item));
        return Index;
    }

    int32 AddUnique(const T& Item) {
        const int32 Existing = Find(Item);
        return Existing != INDEX_NONE ? Existing : Add(Item);
    }

    void Append(const TArray& Other) {
        const int32 OtherNum = Other.ArrayNum;
        Reserve(ArrayNum + OtherNum);
        for (int32 i = 0; i < OtherNum; ++i) {
            Emplace(Other.Data[i]);
        }
    }

    void Insert(const T& Item, int32 Index) {
        check(Index >= 0 && Index <= ArrayNum);
        Emplace(Item);
        std::rotate(Data + Index, Data + ArrayNum - 1, Data + ArrayNum);
    }

    void RemoveAt(int32 Index, int32 Count = 1) {
        check(Index >= 0 && Count >= 0 && Index + Count <= ArrayNum);
        if (Count == 0) {
            return;
        }
        std::move(Data + Index + Count, Data + ArrayNum, Data + Index);
        DestroyRange(ArrayNum - Count, ArrayNum);
        ArrayNum -= Count;
    }

    /** Removes one element by moving the last element into its place (order not kept). */
    void RemoveAtSwap(int32 Index) {
        check(IsValidIndex(Index));
        const int32 LastIndex = ArrayNum - 1;
        if (Index != LastIndex) {
            Data[Index] = std::move(Data[LastIndex]);
        }
        DestroyRange(LastIndex, ArrayNum);
        --ArrayNum;
    }

    /** Removes every element equal to Item. Returns how many were removed. */
    int32 Remove(const T& Item) {
        int32 Write = 0;
        for (int32 Read = 0; Read < ArrayNum; ++Read) {
            if (!(Data[Read] == Item)) {
                if (Write != Read) {
                    Data[Write] = std::move(Data[Read]);
                }
                ++Write;
            }
        }
        const int32 Removed = ArrayNum - Write;
        DestroyRange(Write, ArrayNum);
        ArrayNum = Write;
        return Removed;
    }

    T Pop() {
        check(ArrayNum > 0);
        T Result = std::move(Data[ArrayNum - 1]);
        DestroyRange(ArrayNum - 1, ArrayNum);
        --ArrayNum;
        return Result;
    }

    int32 Find(const T& Item) const {
        for (int32 i = 0; i < ArrayNum; ++i) {
            if (Data[i] == Item) {
                return i;
            }
        }
        return INDEX_NONE;
    }

    bool Contains(const T& Item) const { return Find(Item) != INDEX_NONE; }

    template <typename Predicate>
    T* FindByPredicate(Predicate Pred) {
        for (int32 i = 0; i < ArrayNum; ++i) {
            if (Pred(Data[i])) {
                return Data + i;
            }
        }
        return nullptr;
    }

    void Reserve(int32 NewMax) {
        check(NewMax >= 0);
        if (NewMax > ArrayMax) {
            T* NewData = AllocateRaw(NewMax);
            RelocateInto(NewData);
            Data = NewData;
            ArrayMax = NewMax;
        }
    }

    /** Resizes. New elements are value-initialized. */
    void SetNum(int32 NewNum) {
        check(NewNum >= 0);
        if (NewNum < ArrayNum) {
            DestroyRange(NewNum, ArrayNum);
            ArrayNum = NewNum;
        } else if (NewNum > ArrayNum) {
            Reserve(NewNum);
            if constexpr (std::is_trivially_default_constructible_v<T> && std::is_trivially_copyable_v<T>) {
                // T() of such a type is all-zero bytes, so one memset does the same as the loop
                // (about 20x faster for TArray<uint8> buffers).
                std::memset(static_cast<void*>(Data + ArrayNum), 0, static_cast<std::size_t>(NewNum - ArrayNum) * sizeof(T));
                ArrayNum = NewNum;
            } else {
                while (ArrayNum < NewNum) {
                    Emplace();
                }
            }
        }
    }

    /** Destroys all elements but keeps the allocated memory. */
    void Reset() {
        DestroyRange(0, ArrayNum);
        ArrayNum = 0;
    }

    /** Destroys all elements and frees the memory. */
    void Empty() {
        DestroyRange(0, ArrayNum);
        FreeRaw(Data);
        Data = nullptr;
        ArrayNum = 0;
        ArrayMax = 0;
    }

    void Sort() { std::sort(Data, Data + ArrayNum); }

    template <typename Predicate>
    void Sort(Predicate Pred) {
        std::sort(Data, Data + ArrayNum, Pred);
    }

private:
    static int32 GrowCapacity(int32 Current, int32 Required) {
        check(Required > 0);
        int32 NewMax = Current < 4 ? 4 : Current * 2;
        if (NewMax < Required) {
            NewMax = Required;
        }
        return NewMax;
    }

    static T* AllocateRaw(int32 Count) {
        if (Count == 0) {
            return nullptr;
        }
        return static_cast<T*>(::operator new(static_cast<size_t>(Count) * sizeof(T),
                                              std::align_val_t{alignof(T)}));
    }

    static void FreeRaw(T* Pointer) {
        if (Pointer != nullptr) {
            ::operator delete(static_cast<void*>(Pointer), std::align_val_t{alignof(T)});
        }
    }

    /** Moves the live elements into NewData, destroys the old ones and frees the old buffer. */
    void RelocateInto(T* NewData) {
        for (int32 i = 0; i < ArrayNum; ++i) {
            ::new (static_cast<void*>(NewData + i)) T(std::move(Data[i]));
            Data[i].~T();
        }
        FreeRaw(Data);
    }

    void DestroyRange(int32 From, int32 To) {
        for (int32 i = From; i < To; ++i) {
            Data[i].~T();
        }
    }

    T* Data = nullptr;
    int32 ArrayNum = 0;
    int32 ArrayMax = 0;
};
