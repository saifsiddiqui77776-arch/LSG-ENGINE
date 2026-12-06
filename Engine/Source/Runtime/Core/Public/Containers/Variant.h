#pragma once

#include <algorithm>
#include <cstddef>
#include <new>
#include <tuple>
#include <type_traits>
#include <utility>

#include "Assert.h"
#include "CoreTypes.h"

/** Tag used to construct a TVariant alternative in place: TVariant<A, B> V(TInPlaceType<B>(), ...). */
template <typename T>
struct TInPlaceType {};

/** How many times T appears in Ts. */
template <typename T, typename... Ts>
inline constexpr int32 TVariantCount = (0 + ... + (std::is_same_v<T, Ts> ? 1 : 0));

/** Index of the first occurrence of T in Ts, or -1. */
template <typename T, typename... Ts>
constexpr int32 TVariantIndexOf() {
    constexpr bool Matches[] = {std::is_same_v<T, Ts>...};
    for (int32 I = 0; I < static_cast<int32>(sizeof...(Ts)); ++I) {
        if (Matches[I]) {
            return I;
        }
    }
    return -1;
}

template <typename... Ts>
struct TVariantTypesAreUnique : std::true_type {};

template <typename T, typename... Rest>
struct TVariantTypesAreUnique<T, Rest...>
    : std::bool_constant<(TVariantCount<T, Rest...> == 0) && TVariantTypesAreUnique<Rest...>::value> {};

/**
 * Type-safe union holding exactly one of the listed (unique, non-reference) types. A default
 * constructed variant holds a default constructed first alternative. Built without exceptions
 * or RTTI: Get<T>() checks the active type with check(), TryGet<T>() returns nullptr instead.
 */
template <typename... Ts>
class TVariant {
    static_assert(sizeof...(Ts) > 0, "TVariant needs at least one type");
    static_assert(TVariantTypesAreUnique<Ts...>::value, "TVariant types must be unique");
    static_assert((!std::is_reference_v<Ts> && ...), "TVariant cannot hold references");

    using FirstType = std::tuple_element_t<0, std::tuple<Ts...>>;

    template <typename T>
    static constexpr bool bIsAlternative = TVariantCount<T, Ts...> == 1;

    static constexpr std::size_t MaxSize = std::max({sizeof(Ts)...});

public:
    TVariant() {
        static_assert(std::is_default_constructible_v<FirstType>,
                      "the first TVariant type must be default constructible");
        Construct<FirstType>();
    }

    /** Implicit conversion from a value whose type is exactly one of the alternatives. */
    template <typename U, std::enable_if_t<bIsAlternative<std::decay_t<U>>, int> = 0>
    TVariant(U&& Value) {
        Construct<std::decay_t<U>>(std::forward<U>(Value));
    }

    template <typename T, typename... Args>
    explicit TVariant(TInPlaceType<T>, Args&&... InArgs) {
        static_assert(bIsAlternative<T>, "T is not an alternative of this TVariant");
        Construct<T>(std::forward<Args>(InArgs)...);
    }

    TVariant(const TVariant& Other) { CopyConstructFrom(Other); }

    TVariant(TVariant&& Other) noexcept { MoveConstructFrom(Other); }

    TVariant& operator=(const TVariant& Other) {
        if (this != &Other) {
            Destroy();
            CopyConstructFrom(Other);
        }
        return *this;
    }

    TVariant& operator=(TVariant&& Other) noexcept {
        if (this != &Other) {
            Destroy();
            MoveConstructFrom(Other);
        }
        return *this;
    }

    template <typename U, std::enable_if_t<bIsAlternative<std::decay_t<U>>, int> = 0>
    TVariant& operator=(U&& Value) {
        Emplace<std::decay_t<U>>(std::forward<U>(Value));
        return *this;
    }

    ~TVariant() { Destroy(); }

    /** Zero based position of the active type in the type list. */
    int32 GetIndex() const { return Index; }

    template <typename T>
    bool IsType() const {
        static_assert(bIsAlternative<T>, "T is not an alternative of this TVariant");
        return Index == TVariantIndexOf<T, Ts...>();
    }

    /** Replaces the held value with a new T built from InArgs. Args may refer to the old value. */
    template <typename T, typename... Args>
    T& Emplace(Args&&... InArgs) {
        static_assert(bIsAlternative<T>, "T is not an alternative of this TVariant");
        T Temp(std::forward<Args>(InArgs)...);
        Destroy();
        Construct<T>(std::move(Temp));
        return *Ptr<T>();
    }

    template <typename T>
    T& Get() {
        check(IsType<T>());
        return *Ptr<T>();
    }

    template <typename T>
    const T& Get() const {
        check(IsType<T>());
        return *Ptr<T>();
    }

    /** Pointer to the held T, or nullptr if another type is active. */
    template <typename T>
    T* TryGet() {
        return IsType<T>() ? Ptr<T>() : nullptr;
    }

    template <typename T>
    const T* TryGet() const {
        return IsType<T>() ? Ptr<T>() : nullptr;
    }

    /** Calls Vis with the active value. Vis must accept every alternative and return the same type. */
    template <typename Visitor>
    auto Visit(Visitor&& Vis) -> std::invoke_result_t<Visitor&, FirstType&> {
        using R = std::invoke_result_t<Visitor&, FirstType&>;
        using V = std::remove_reference_t<Visitor>;
        using FnType = R (*)(V&, void*);
        static constexpr FnType Table[] = {&VisitCall<R, V, Ts>...};
        return Table[Index](Vis, static_cast<void*>(Storage));
    }

    template <typename Visitor>
    auto Visit(Visitor&& Vis) const -> std::invoke_result_t<Visitor&, const FirstType&> {
        using R = std::invoke_result_t<Visitor&, const FirstType&>;
        using V = std::remove_reference_t<Visitor>;
        using FnType = R (*)(V&, const void*);
        static constexpr FnType Table[] = {&VisitCallConst<R, V, Ts>...};
        return Table[Index](Vis, static_cast<const void*>(Storage));
    }

    /** Equal when the same type is active and the values compare equal (needs operator== on all types). */
    bool operator==(const TVariant& Other) const {
        if (Index != Other.Index) {
            return false;
        }
        using FnType = bool (*)(const void*, const void*);
        static constexpr FnType Table[] = {&EqualImpl<Ts>...};
        return Table[Index](Storage, Other.Storage);
    }

private:
    template <typename T>
    T* Ptr() {
        return std::launder(reinterpret_cast<T*>(Storage));
    }

    template <typename T>
    const T* Ptr() const {
        return std::launder(reinterpret_cast<const T*>(Storage));
    }

    template <typename T, typename... Args>
    void Construct(Args&&... InArgs) {
        ::new (static_cast<void*>(Storage)) T(std::forward<Args>(InArgs)...);
        Index = TVariantIndexOf<T, Ts...>();
    }

    template <typename T>
    static void DestroyImpl(void* Data) {
        std::launder(static_cast<T*>(Data))->~T();
    }

    template <typename T>
    static void CopyImpl(void* Dst, const void* Src) {
        ::new (Dst) T(*std::launder(static_cast<const T*>(Src)));
    }

    template <typename T>
    static void MoveImpl(void* Dst, void* Src) {
        ::new (Dst) T(std::move(*std::launder(static_cast<T*>(Src))));
    }

    template <typename T>
    static bool EqualImpl(const void* A, const void* B) {
        return *std::launder(static_cast<const T*>(A)) == *std::launder(static_cast<const T*>(B));
    }

    template <typename R, typename V, typename T>
    static R VisitCall(V& Vis, void* Data) {
        return Vis(*std::launder(static_cast<T*>(Data)));
    }

    template <typename R, typename V, typename T>
    static R VisitCallConst(V& Vis, const void* Data) {
        return Vis(*std::launder(static_cast<const T*>(Data)));
    }

    void Destroy() {
        if constexpr (!(std::is_trivially_destructible_v<Ts> && ...)) {
            using FnType = void (*)(void*);
            static constexpr FnType Table[] = {&DestroyImpl<Ts>...};
            Table[Index](static_cast<void*>(Storage));
        }
    }

    void CopyConstructFrom(const TVariant& Other) {
        using FnType = void (*)(void*, const void*);
        static constexpr FnType Table[] = {&CopyImpl<Ts>...};
        Table[Other.Index](static_cast<void*>(Storage), static_cast<const void*>(Other.Storage));
        Index = Other.Index;
    }

    void MoveConstructFrom(TVariant& Other) {
        using FnType = void (*)(void*, void*);
        static constexpr FnType Table[] = {&MoveImpl<Ts>...};
        Table[Other.Index](static_cast<void*>(Storage), static_cast<void*>(Other.Storage));
        Index = Other.Index;
    }

    alignas(Ts...) unsigned char Storage[MaxSize];
    int32 Index = 0;
};
