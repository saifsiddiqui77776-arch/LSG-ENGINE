#pragma once

#include <cstddef>
#include <memory>
#include <mutex>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include "Containers/LString.h"
#include "CoreTypes.h"
#include "Name.h"
#include "Objects/Object.h"
#include "Reflection/Enum.h"
#include "Reflection/Property.h"
#include "Reflection/Struct.h"
#include "Templates/SmartPointers.h"

/**
 * Owns every reflected enum, struct and class. Names are unique per kind of type:
 * a struct and a class cannot share a name. All Register* functions return nullptr on bad
 * input (None or duplicate name, bad size/alignment, super type from somewhere else) so
 * callers and tests can handle it without aborting. Pointers stay valid until Clear().
 * Thread-safe. Get() is the process-wide registry (never destroyed); tests can use their own.
 */
class FReflectionRegistry {
public:
    FReflectionRegistry() = default;
    ~FReflectionRegistry() = default;
    FReflectionRegistry(const FReflectionRegistry&) = delete;
    FReflectionRegistry& operator=(const FReflectionRegistry&) = delete;

    static FReflectionRegistry& Get();

    LEnum* RegisterEnum(LName Name, bool bIsFlags = false);

    /** Super (if any) must be registered here and must not be larger than Size. */
    LStruct* RegisterStruct(LName Name, int32 Size, int32 Alignment, const LStruct* Super = nullptr,
                            const FStructOps& Ops = FStructOps());

    /** Abstract until SetFactory is called. Super (if any) must be registered here. */
    LClass* RegisterClass(LName Name, int32 Size, int32 Alignment, const LClass* Super = nullptr);

    /** RegisterClass with sizeof/alignof of T, plus a factory when T can be created. */
    template <typename T>
    LClass* RegisterClassOf(LName Name, const LClass* Super = nullptr) {
        static_assert(std::is_base_of_v<LObject, T>, "T must derive from LObject");
        LClass* Created =
            RegisterClass(Name, static_cast<int32>(sizeof(T)), static_cast<int32>(alignof(T)), Super);
        if constexpr (!std::is_abstract_v<T> && std::is_default_constructible_v<T>) {
            if (Created != nullptr) {
                Created->SetFactory<T>();
            }
        }
        return Created;
    }

    LEnum* FindEnum(LName Name) const;
    /** Plain structs only; classes are found with FindClass. */
    LStruct* FindStruct(LName Name) const;
    LClass* FindClass(LName Name) const;

    int32 NumEnums() const;
    int32 NumStructs() const;
    int32 NumClasses() const;

    /** All registered classes below Base (children, grandchildren, ...), in registration order. */
    std::vector<const LClass*> GetClassesDerivedFrom(const LClass* Base) const;

    /** Destroys everything. Every pointer handed out before becomes invalid. */
    void Clear();

private:
    bool IsRegisteredLocked(const LStruct* Type) const;

    mutable std::mutex Mutex;
    std::vector<TUniquePtr<LStruct>> Structs;  // structs and classes
    std::unordered_map<int32, LStruct*> StructByName;
    std::vector<TUniquePtr<LEnum>> Enums;
    std::unordered_map<int32, LEnum*> EnumByName;
};

/**
 * Byte offset of Member inside Instance. Works for any type (including ones with virtual
 * functions, where offsetof is not allowed). Pass a real object; the macros of Phase 4.3 will
 * generate these offsets for you.
 */
template <typename TOwner, typename TMember>
int32 MemberOffset(const TOwner& Instance, const TMember& Member) {
    return static_cast<int32>(reinterpret_cast<const uint8*>(std::addressof(Member)) -
                              reinterpret_cast<const uint8*>(std::addressof(Instance)));
}

/** Adds a number, bool, string, name or math-type property. Returns nullptr if Owner rejects it. */
template <typename T>
FProperty* AddValueProperty(LStruct& Owner, LName Name, int32 Offset,
                            EPropertyFlags Flags = EPropertyFlags::None) {
    return Owner.AddProperty(MakeUnique<TValueProperty<T>>(Name, Offset, Flags));
}

/** Adds a property for a C++ enum (enum class or plain enum) described by Enum. */
template <typename TEnum>
FProperty* AddEnumProperty(LStruct& Owner, LName Name, int32 Offset, const LEnum* Enum,
                           EPropertyFlags Flags = EPropertyFlags::None) {
    static_assert(std::is_enum_v<TEnum>, "TEnum must be an enum type");
    using TUnderlying = std::underlying_type_t<TEnum>;
    return Owner.AddProperty(MakeUnique<FEnumProperty>(Name, Offset, static_cast<int32>(sizeof(TUnderlying)),
                                                       std::is_signed_v<TUnderlying>, Enum, Flags));
}

/** Adds a struct stored inline. */
inline FProperty* AddStructProperty(LStruct& Owner, LName Name, int32 Offset, const LStruct* Struct,
                                    EPropertyFlags Flags = EPropertyFlags::None) {
    return Owner.AddProperty(MakeUnique<FStructProperty>(Name, Offset, Struct, Flags));
}

/** Adds an LObject* member. */
inline FProperty* AddObjectProperty(LStruct& Owner, LName Name, int32 Offset, const LClass* PropertyClass,
                                    EPropertyFlags Flags = EPropertyFlags::None) {
    return Owner.AddProperty(MakeUnique<FObjectProperty>(Name, Offset, PropertyClass, Flags));
}

/** Adds a TArray<T> member whose elements are described by Inner. */
template <typename T>
FProperty* AddArrayProperty(LStruct& Owner, LName Name, int32 Offset, TUniquePtr<FProperty> Inner,
                            EPropertyFlags Flags = EPropertyFlags::None) {
    if (!Inner) {
        return nullptr;
    }
    return Owner.AddProperty(MakeUnique<TArrayProperty<T>>(Name, Offset, std::move(Inner), Flags));
}

/** Adds a TArray<T> member where T is a value type (see AddValueProperty). */
template <typename T>
FProperty* AddValueArrayProperty(LStruct& Owner, LName Name, int32 Offset,
                                 EPropertyFlags Flags = EPropertyFlags::None) {
    return AddArrayProperty<T>(Owner, Name, Offset, MakeUnique<TValueProperty<T>>(LName("Inner"), 0, EPropertyFlags::None),
                               Flags);
}
