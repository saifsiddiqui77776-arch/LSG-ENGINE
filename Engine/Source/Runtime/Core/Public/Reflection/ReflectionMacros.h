#pragma once

#include <cstddef>
#include <initializer_list>
#include <memory>
#include <type_traits>
#include <utility>

#include "Assert.h"
#include "Containers/Array.h"
#include "Containers/LString.h"
#include "CoreTypes.h"
#include "Name.h"
#include "Objects/Object.h"
#include "Reflection/Reflection.h"
#include "Templates/SmartPointers.h"

/**
 * Marker macros read by HeaderTool (Phase 4.3b). They expand to nothing in normal compilation.
 *   LCLASS(...)  LSTRUCT(...)  LENUM(...)  LPROPERTY(...)  LFUNCTION(...)
 */
#define LCLASS(...)
#define LSTRUCT(...)
#define LENUM(...)
#define LPROPERTY(...)
#define LFUNCTION(...)

/**
 * Specialize this for every reflected enum (HeaderTool generates it). Returns the LEnum,
 * registering it on first use.
 */
template <typename TEnum>
const LEnum* StaticEnum();

namespace LSG::Reflection {

template <typename T>
inline constexpr bool bDependentFalse = false;

struct FNativeEnumEntry {
    const char* Name;
    int64 Value;
    const char* DisplayName;  // may be nullptr
};

/** Registers an enum in the global registry. Fatal on a duplicate enum or entry name. */
const LEnum* RegisterNativeEnum(const char* Name, bool bIsFlags, std::initializer_list<FNativeEnumEntry> Entries);

/** Sets metadata on a property; does nothing when Property is null. */
void SetMeta(FProperty* Property, const char* Key, const char* Value);

/**
 * Byte offset of a member inside its class, without needing an instance (works for abstract
 * classes and private members when called from a static member function of the class).
 * Only members declared in TOwner itself, no bit-fields.
 */
template <typename TOwner, typename TMember>
int32 MemberOffsetOf(TMember TOwner::*Member) {
    alignas(TOwner) static const unsigned char Storage[sizeof(TOwner)] = {};
    const void* Raw = Storage;
    const TOwner* Fake = static_cast<const TOwner*>(Raw);
    const unsigned char* MemberAddress = reinterpret_cast<const unsigned char*>(std::addressof(Fake->*Member));
    return static_cast<int32>(MemberAddress - Storage);
}

/** True when TPropertyTraits<T> exists (numbers, bool, LString, LName, math types). */
template <typename T>
concept CValueProperty = requires { TPropertyTraits<T>::Type; };

template <typename T>
struct TNativeArrayInfo {
    static constexpr bool bIsArray = false;
};
template <typename E>
struct TNativeArrayInfo<TArray<E>> {
    static constexpr bool bIsArray = true;
    using Element = E;
};

/**
 * Builds the right property for a C++ member type: value types, enums (need StaticEnum<T>),
 * TArray of those, LObject-derived pointers (need T::StaticClass) and structs (need
 * T::StaticStruct). Anything else fails to compile.
 */
template <typename T>
TUniquePtr<FProperty> MakeNativeProperty(LName Name, int32 Offset, EPropertyFlags Flags) {
    if constexpr (CValueProperty<T>) {
        return MakeUnique<TValueProperty<T>>(Name, Offset, Flags);
    } else if constexpr (std::is_enum_v<T>) {
        using TUnderlying = std::underlying_type_t<T>;
        return MakeUnique<FEnumProperty>(Name, Offset, static_cast<int32>(sizeof(TUnderlying)),
                                         std::is_signed_v<TUnderlying>, StaticEnum<T>(), Flags);
    } else if constexpr (TNativeArrayInfo<T>::bIsArray) {
        using TElement = typename TNativeArrayInfo<T>::Element;
        TUniquePtr<FProperty> Inner = MakeNativeProperty<TElement>(LName("Inner"), 0, EPropertyFlags::None);
        return MakeUnique<TArrayProperty<TElement>>(Name, Offset, std::move(Inner), Flags);
    } else if constexpr (std::is_pointer_v<T>) {
        using TPointee = std::remove_cv_t<std::remove_pointer_t<T>>;
        static_assert(std::is_base_of_v<LObject, TPointee>, "Only LObject-derived pointers can be reflected");
        return MakeUnique<FObjectProperty>(Name, Offset, TPointee::StaticClass(), Flags);
    } else if constexpr (requires { T::StaticStruct(); }) {
        return MakeUnique<FStructProperty>(Name, Offset, T::StaticStruct(), Flags);
    } else {
        static_assert(bDependentFalse<T>, "Unsupported property type: add LENUM/LSTRUCT/LCLASS support for it");
        return nullptr;
    }
}

/** Adds a property whose type is deduced from the member. Returns nullptr when Owner rejects it. */
template <typename T>
FProperty* AddNativeProperty(LStruct& Owner, const char* Name, int32 Offset,
                             EPropertyFlags Flags = EPropertyFlags::None) {
    return Owner.AddProperty(MakeNativeProperty<T>(LName(Name), Offset, Flags));
}

/** Registers class T in the global registry (factory included when T is creatable) and reflects it. */
template <typename T>
const LClass* RegisterNativeClass(const char* Name, const LClass* Super, void (*Reflect)(LClass&)) {
    static_assert(std::is_base_of_v<LObject, T>, "T must derive from LObject");
    LClass* Created = FReflectionRegistry::Get().RegisterClassOf<T>(LName(Name), Super);
    check(Created != nullptr);  // duplicate class name, or Super not registered
    if (Reflect != nullptr) {
        Reflect(*Created);
    }
    return Created;
}

/** Registers plain struct T (default ctor, copy and operator== are used when available). */
template <typename T>
const LStruct* RegisterNativeStruct(const char* Name, const LStruct* Super, void (*Reflect)(LStruct&)) {
    LStruct* Created = FReflectionRegistry::Get().RegisterStruct(
        LName(Name), static_cast<int32>(sizeof(T)), static_cast<int32>(alignof(T)), Super, FStructOps::For<T>());
    check(Created != nullptr);
    if (Reflect != nullptr) {
        Reflect(*Created);
    }
    return Created;
}

/**
 * Static-initialization hook: LSG_IMPLEMENT_CLASS creates one of these per class. They only
 * form a list (safe at any static-init order); nothing is registered until
 * ProcessPendingNativeRegistrations() runs. Note: in a static library an object file that
 * nothing references is dropped by the linker, so engine modules must call StaticClass()
 * explicitly (a per-module register function comes with 4.3b).
 */
class FNativeRegistration {
public:
    explicit FNativeRegistration(void (*InFn)());
    FNativeRegistration(const FNativeRegistration&) = delete;
    FNativeRegistration& operator=(const FNativeRegistration&) = delete;

private:
    friend void ProcessPendingNativeRegistrations();
    void (*Fn)();
    FNativeRegistration* Next;
};

/** Registers every class that was linked in. Safe to call many times. Game thread, after startup. */
void ProcessPendingNativeRegistrations();

}  // namespace LSG::Reflection

// ----- Class macros (HeaderTool generates calls to these in 4.3b) -----

/** Inside the class body. Leaves the access level at public. */
#define LSG_DECLARE_CLASS(TClass, TSuper)                                  \
public:                                                                    \
    using ThisClass = TClass;                                              \
    using Super = TSuper;                                                  \
    static const LClass* StaticClass();                                    \
    const LClass* GetClass() const override { return StaticClass(); }      \
    static void LSG_ReflectProperties(LClass& Owner);

/** In a .cpp (same namespace as the class). Defines StaticClass() and auto-registration. */
#define LSG_IMPLEMENT_CLASS(TClass)                                                                 \
    const LClass* TClass::StaticClass() {                                                           \
        static const LClass* Cached = ::LSG::Reflection::RegisterNativeClass<TClass>(               \
            #TClass, Super::StaticClass(), &TClass::LSG_ReflectProperties);                         \
        return Cached;                                                                              \
    }                                                                                               \
    static ::LSG::Reflection::FNativeRegistration LSG_AutoRegister_##TClass([] { (void)TClass::StaticClass(); });

#define LSG_BEGIN_REFLECT(TClass) \
    void TClass::LSG_ReflectProperties(LClass& Owner) { \
        (void)Owner;
#define LSG_END_REFLECT() }

// ----- Struct macros -----

#define LSG_DECLARE_STRUCT(TStruct)                                  \
public:                                                              \
    using ThisClass = TStruct;                                       \
    static const LStruct* StaticStruct();                            \
    static void LSG_ReflectProperties(LStruct& Owner);

#define LSG_IMPLEMENT_STRUCT(TStruct)                                                                \
    const LStruct* TStruct::StaticStruct() {                                                         \
        static const LStruct* Cached = ::LSG::Reflection::RegisterNativeStruct<TStruct>(             \
            #TStruct, nullptr, &TStruct::LSG_ReflectProperties);                                     \
        return Cached;                                                                               \
    }

#define LSG_BEGIN_REFLECT_STRUCT(TStruct) \
    void TStruct::LSG_ReflectProperties(LStruct& Owner) { \
        (void)Owner;
#define LSG_END_REFLECT_STRUCT() }

// ----- Property and enum macros (use inside LSG_BEGIN_REFLECT*) -----

/** Adds Member of ThisClass; evaluates to the FProperty* (nullptr on failure). */
#define LSG_ADD_PROPERTY(Member, Flags)                                                             \
    ::LSG::Reflection::AddNativeProperty<decltype(ThisClass::Member)>(                              \
        Owner, #Member, ::LSG::Reflection::MemberOffsetOf(&ThisClass::Member), (Flags))

/** One entry for RegisterNativeEnum. */
#define LSG_ENUM_ENTRY(TEnum, Name) \
    ::LSG::Reflection::FNativeEnumEntry { #Name, static_cast<int64>(TEnum::Name), nullptr }
