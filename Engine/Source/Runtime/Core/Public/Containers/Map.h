#pragma once

#include <initializer_list>
#include <utility>

#include "Assert.h"
#include "Containers/Array.h"
#include "Containers/Set.h"
#include "CoreTypes.h"
#include "Templates/TypeHash.h"

/** Key/value pair stored by TMap. The key must not change while the pair is inside a map. */
template <typename KeyT, typename ValueT>
struct TPair {
    using KeyType = KeyT;
    using ValueType = ValueT;

    template <typename InKey, typename InValue>
    TPair(InKey&& InKeyArg, InValue&& InValueArg)
        : Key(std::forward<InKey>(InKeyArg)), Value(std::forward<InValue>(InValueArg)) {}

    KeyT Key;
    ValueT Value;
};

/** Makes a TSet of pairs hash and compare by Key only. */
template <typename KeyT, typename ValueT>
struct TPairKeyFuncs {
    using KeyType = KeyT;
    static const KeyT& GetKey(const TPair<KeyT, ValueT>& Pair) { return Pair.Key; }
    static bool Matches(const KeyT& A, const KeyT& B) { return A == B; }
    static uint32 GetKeyHash(const KeyT& Key) { return GetTypeHash(Key); }
};

/**
 * Hash map built on TSet. Adding an existing key replaces its value. Iteration yields
 * TPair<Key, Value> in unspecified order. Pointers and references returned by Find()/Add()
 * are invalidated by any later Add() or Remove().
 */
template <typename KeyT, typename ValueT>
class TMap {
public:
    using KeyType = KeyT;
    using ValueType = ValueT;
    using PairType = TPair<KeyT, ValueT>;

private:
    using TPairSet = TSet<PairType, TPairKeyFuncs<KeyT, ValueT>>;

public:
    TMap() = default;

    TMap(std::initializer_list<PairType> Init) {
        Pairs.Reserve(static_cast<int32>(Init.size()));
        for (const PairType& Pair : Init) {
            Add(Pair.Key, Pair.Value);
        }
    }

    int32 Num() const { return Pairs.Num(); }
    bool IsEmpty() const { return Pairs.IsEmpty(); }

    /** Adds the pair, or replaces the value of an existing key. Returns the stored value. */
    template <typename InKey, typename InValue>
    ValueT& Add(InKey&& Key, InValue&& Value) {
        const int32 Id = Pairs.Emplace(std::forward<InKey>(Key), std::forward<InValue>(Value));
        return Pairs[Id].Value;
    }

    ValueT* Find(const KeyT& Key) {
        PairType* Pair = Pairs.Find(Key);
        return Pair == nullptr ? nullptr : &Pair->Value;
    }

    const ValueT* Find(const KeyT& Key) const {
        const PairType* Pair = Pairs.Find(Key);
        return Pair == nullptr ? nullptr : &Pair->Value;
    }

    /** Returns the value for Key, adding a default-constructed one first if missing. */
    ValueT& FindOrAdd(const KeyT& Key) {
        if (ValueT* Existing = Find(Key)) {
            return *Existing;
        }
        return Add(Key, ValueT());
    }

    /** Like Find() but the key must exist. */
    ValueT& FindChecked(const KeyT& Key) {
        ValueT* Found = Find(Key);
        check(Found != nullptr);
        return *Found;
    }

    const ValueT& FindChecked(const KeyT& Key) const {
        const ValueT* Found = Find(Key);
        check(Found != nullptr);
        return *Found;
    }

    /** Copy of the value, or a default-constructed one if the key is missing. */
    ValueT FindRef(const KeyT& Key) const {
        const ValueT* Found = Find(Key);
        if (Found == nullptr) {
            return ValueT();
        }
        return *Found;
    }

    bool Contains(const KeyT& Key) const { return Pairs.Contains(Key); }

    /** Removes the pair with this key. Returns how many were removed (0 or 1). */
    int32 Remove(const KeyT& Key) { return Pairs.Remove(Key); }

    /** Moves the value out into OutValue and removes the pair. Returns false if missing. */
    bool RemoveAndCopyValue(const KeyT& Key, ValueT& OutValue) {
        PairType* Pair = Pairs.Find(Key);
        if (Pair == nullptr) {
            return false;
        }
        OutValue = std::move(Pair->Value);
        Pairs.Remove(Key);
        return true;
    }

    void Reset() { Pairs.Reset(); }
    void Empty() { Pairs.Empty(); }
    void Reserve(int32 Number) { Pairs.Reserve(Number); }

    TArray<KeyT> GetKeys() const {
        TArray<KeyT> Result;
        Result.Reserve(Num());
        for (const PairType& Pair : Pairs) {
            Result.Add(Pair.Key);
        }
        return Result;
    }

    TArray<ValueT> GetValues() const {
        TArray<ValueT> Result;
        Result.Reserve(Num());
        for (const PairType& Pair : Pairs) {
            Result.Add(Pair.Value);
        }
        return Result;
    }

    auto begin() { return Pairs.begin(); }
    auto end() { return Pairs.end(); }
    auto begin() const { return Pairs.begin(); }
    auto end() const { return Pairs.end(); }

private:
    TPairSet Pairs;
};
