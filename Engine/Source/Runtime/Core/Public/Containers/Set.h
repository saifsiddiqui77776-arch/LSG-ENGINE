#pragma once

#include <initializer_list>
#include <type_traits>
#include <utility>

#include "Assert.h"
#include "Containers/Array.h"
#include "Containers/SparseArray.h"
#include "CoreTypes.h"
#include "Templates/TypeHash.h"

/**
 * Describes how a TSet finds the key inside an element. The default treats the element itself
 * as the key and hashes it with GetTypeHash (found by ADL, so custom types only need a
 * GetTypeHash overload next to the type, plus operator==).
 */
template <typename T>
struct TDefaultKeyFuncs {
    using KeyType = T;
    static const KeyType& GetKey(const T& Element) { return Element; }
    static bool Matches(const KeyType& A, const KeyType& B) { return A == B; }
    static uint32 GetKeyHash(const KeyType& Key) { return GetTypeHash(Key); }
};

/**
 * Hash set with chained buckets on top of TSparseArray. Elements keep a stable id (their
 * sparse-array index) until removed. Adding an element whose key already exists replaces the
 * stored element. Iteration order is unspecified. Do not change an element's key through an
 * iterator or Find().
 */
template <typename T, typename KeyFuncs = TDefaultKeyFuncs<T>>
class TSet {
public:
    using ElementType = T;
    using KeyType = typename KeyFuncs::KeyType;

private:
    struct FElement {
        template <typename U>
        FElement(U&& InValue, uint32 InHashValue)
            : Value(std::forward<U>(InValue)), HashValue(InHashValue), HashNext(INDEX_NONE) {}

        T Value;
        uint32 HashValue;
        int32 HashNext;
    };

    using TElements = TSparseArray<FElement>;

    static constexpr int32 MinBucketCount = 8;
    static constexpr int32 MaxBucketCount = 0x40000000;

public:
    template <bool bConst>
    class TIteratorBase {
        using InnerIterator = decltype(
            std::declval<std::conditional_t<bConst, const TElements&, TElements&>>().begin());

    public:
        using ReferenceType = std::conditional_t<bConst, const T&, T&>;
        using PointerType = std::conditional_t<bConst, const T*, T*>;

        explicit TIteratorBase(InnerIterator InInner) : Inner(InInner) {}

        ReferenceType operator*() const { return Inner->Value; }
        PointerType operator->() const { return &Inner->Value; }

        TIteratorBase& operator++() {
            ++Inner;
            return *this;
        }

        int32 GetIndex() const { return Inner.GetIndex(); }
        bool operator==(const TIteratorBase& Other) const { return Inner == Other.Inner; }
        bool operator!=(const TIteratorBase& Other) const { return Inner != Other.Inner; }

    private:
        InnerIterator Inner;
    };

    TSet() = default;

    TSet(std::initializer_list<T> Init) {
        Reserve(static_cast<int32>(Init.size()));
        for (const T& Item : Init) {
            Add(Item);
        }
    }

    TSet(const TSet&) = default;
    TSet& operator=(const TSet&) = default;

    TSet(TSet&& Other) noexcept
        : Elements(std::move(Other.Elements)), Buckets(std::move(Other.Buckets)) {
        Other.Buckets.Reset();
    }

    TSet& operator=(TSet&& Other) noexcept {
        if (this != &Other) {
            Elements = std::move(Other.Elements);
            Buckets = std::move(Other.Buckets);
            Other.Buckets.Reset();
        }
        return *this;
    }

    ~TSet() = default;

    int32 Num() const { return Elements.Num(); }
    bool IsEmpty() const { return Elements.IsEmpty(); }

    /** Adds Item, or replaces the stored element with the same key. Returns its stable id. */
    int32 Add(const T& Item, bool* bIsAlreadyInSet = nullptr) {
        // Copy first: Item may live inside this set and be moved by a rehash or growth.
        return AddInternal(T(Item), bIsAlreadyInSet);
    }

    int32 Add(T&& Item, bool* bIsAlreadyInSet = nullptr) {
        return AddInternal(std::move(Item), bIsAlreadyInSet);
    }

    template <typename... Args>
    int32 Emplace(Args&&... InArgs) {
        return AddInternal(T(std::forward<Args>(InArgs)...), nullptr);
    }

    /** Removes the element with this key. Returns how many were removed (0 or 1). */
    int32 Remove(const KeyType& Key) {
        if (Buckets.Num() == 0) {
            return 0;
        }
        const uint32 Hash = KeyFuncs::GetKeyHash(Key);
        int32* Link = &Buckets[BucketIndex(Hash)];
        while (*Link != INDEX_NONE) {
            FElement& Element = Elements[*Link];
            if (Element.HashValue == Hash && KeyFuncs::Matches(KeyFuncs::GetKey(Element.Value), Key)) {
                const int32 Removed = *Link;
                *Link = Element.HashNext;
                Elements.RemoveAt(Removed);
                return 1;
            }
            Link = &Element.HashNext;
        }
        return 0;
    }

    bool Contains(const KeyType& Key) const {
        return FindIndexByHash(KeyFuncs::GetKeyHash(Key), Key) != INDEX_NONE;
    }

    /** Stable id of the element with this key, or INDEX_NONE. */
    int32 FindId(const KeyType& Key) const {
        return FindIndexByHash(KeyFuncs::GetKeyHash(Key), Key);
    }

    T* Find(const KeyType& Key) {
        const int32 Index = FindIndexByHash(KeyFuncs::GetKeyHash(Key), Key);
        return Index == INDEX_NONE ? nullptr : &Elements[Index].Value;
    }

    const T* Find(const KeyType& Key) const {
        const int32 Index = FindIndexByHash(KeyFuncs::GetKeyHash(Key), Key);
        return Index == INDEX_NONE ? nullptr : &Elements[Index].Value;
    }

    bool IsValidId(int32 Id) const { return Elements.IsValidIndex(Id); }

    T& operator[](int32 Id) { return Elements[Id].Value; }
    const T& operator[](int32 Id) const { return Elements[Id].Value; }

    /** Removes all elements but keeps the memory. */
    void Reset() {
        Elements.Reset();
        Buckets.Reset();
    }

    /** Removes all elements and frees the memory. */
    void Empty() {
        Elements.Empty();
        Buckets.Empty();
    }

    /** Makes room for Number elements without further allocation. */
    void Reserve(int32 Number) {
        if (Number <= 0) {
            return;
        }
        Elements.Reserve(Number);
        const int32 Needed = BucketCountFor(Number);
        if (Needed > Buckets.Num()) {
            Rehash(Needed);
        }
    }

    /** Copies the elements into a TArray (order unspecified). */
    TArray<T> Array() const {
        TArray<T> Result;
        Result.Reserve(Num());
        for (const T& Item : *this) {
            Result.Add(Item);
        }
        return Result;
    }

    TIteratorBase<false> begin() { return TIteratorBase<false>(Elements.begin()); }
    TIteratorBase<false> end() { return TIteratorBase<false>(Elements.end()); }
    TIteratorBase<true> begin() const { return TIteratorBase<true>(Elements.begin()); }
    TIteratorBase<true> end() const { return TIteratorBase<true>(Elements.end()); }

private:
    static int32 BucketCountFor(int32 Number) {
        int32 Count = MinBucketCount;
        while (Count < Number) {
            check(Count < MaxBucketCount);
            Count *= 2;
        }
        return Count;
    }

    int32 BucketIndex(uint32 Hash) const {
        return static_cast<int32>(Hash & static_cast<uint32>(Buckets.Num() - 1));
    }

    int32 FindIndexByHash(uint32 Hash, const KeyType& Key) const {
        if (Buckets.Num() == 0) {
            return INDEX_NONE;
        }
        int32 Index = Buckets[BucketIndex(Hash)];
        while (Index != INDEX_NONE) {
            const FElement& Element = Elements[Index];
            if (Element.HashValue == Hash && KeyFuncs::Matches(KeyFuncs::GetKey(Element.Value), Key)) {
                return Index;
            }
            Index = Element.HashNext;
        }
        return INDEX_NONE;
    }

    void LinkElement(int32 Index) {
        FElement& Element = Elements[Index];
        int32& Head = Buckets[BucketIndex(Element.HashValue)];
        Element.HashNext = Head;
        Head = Index;
    }

    void Rehash(int32 NewBucketCount) {
        Buckets.Reset();
        Buckets.Reserve(NewBucketCount);
        for (int32 I = 0; I < NewBucketCount; ++I) {
            Buckets.Add(INDEX_NONE);
        }
        for (auto It = Elements.begin(); It != Elements.end(); ++It) {
            LinkElement(It.GetIndex());
        }
    }

    int32 AddInternal(T&& Value, bool* bIsAlreadyInSet) {
        const uint32 Hash = KeyFuncs::GetKeyHash(KeyFuncs::GetKey(Value));
        int32 Index = FindIndexByHash(Hash, KeyFuncs::GetKey(Value));
        if (Index != INDEX_NONE) {
            Elements[Index].Value = std::move(Value);
            if (bIsAlreadyInSet != nullptr) {
                *bIsAlreadyInSet = true;
            }
            return Index;
        }
        if (bIsAlreadyInSet != nullptr) {
            *bIsAlreadyInSet = false;
        }
        if (Buckets.Num() == 0) {
            Rehash(MinBucketCount);
        } else if (Elements.Num() >= Buckets.Num()) {
            check(Buckets.Num() < MaxBucketCount);
            Rehash(Buckets.Num() * 2);
        }
        Index = Elements.Emplace(std::move(Value), Hash);
        LinkElement(Index);
        return Index;
    }

    TElements Elements;
    TArray<int32> Buckets;
};
