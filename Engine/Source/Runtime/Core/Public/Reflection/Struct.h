#pragma once

#include <cstring>
#include <new>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include "Containers/LString.h"
#include "CoreTypes.h"
#include "Name.h"
#include "Objects/Object.h"
#include "Reflection/Property.h"
#include "Templates/SmartPointers.h"

/**
 * Optional lifecycle functions for a whole struct. When a function is missing, LStruct
 * falls back to doing the work property by property (which ignores unregistered members).
 */
struct FStructOps {
    void (*Construct)(void* Dest) = nullptr;
    void (*Destruct)(void* Dest) = nullptr;
    void (*Copy)(void* Dest, const void* Src) = nullptr;
    bool (*Identical)(const void* A, const void* B) = nullptr;

    /** Ops built from T's default constructor, destructor, copy assignment and operator== (if any). */
    template <typename T>
    static FStructOps For() {
        FStructOps Ops;
        Ops.Construct = [](void* Dest) { ::new (Dest) T(); };
        Ops.Destruct = [](void* Dest) { static_cast<T*>(Dest)->~T(); };
        Ops.Copy = [](void* Dest, const void* Src) { *static_cast<T*>(Dest) = *static_cast<const T*>(Src); };
        if constexpr (requires(const T& A, const T& B) { A == B; }) {
            Ops.Identical = [](const void* A, const void* B) {
                return static_cast<bool>(*static_cast<const T*>(A) == *static_cast<const T*>(B));
            };
        }
        return Ops;
    }
};

/**
 * Runtime description of a C++ struct (or the base of LClass): size, alignment, optional
 * super struct and an ordered list of properties. Derived structs list only their own
 * properties; lookups and iteration can include the super chain (super properties first).
 * Build it once at startup, then only read it.
 */
class LStruct : public LObject {
public:
    LStruct(LName InName, int32 InSize, int32 InAlignment, const LStruct* InSuper,
            const FStructOps& InOps = FStructOps())
        : LStruct(InName, InSize, InAlignment, InSuper, InOps, false) {}
    ~LStruct() override = default;

    const LStruct* GetSuperStruct() const { return SuperStruct; }
    int32 GetStructureSize() const { return StructureSize; }
    int32 GetMinAlignment() const { return MinAlignment; }
    const FStructOps& GetOps() const { return Ops; }
    /** True for LClass. */
    bool IsClass() const { return bIsClass; }
    /** True when Other is this struct or one of its super structs. */
    bool IsChildOf(const LStruct* Other) const;

    /**
     * Takes ownership. Returns nullptr (and frees the property) when it is null, has no name,
     * repeats a name from this struct or its supers, or does not fit: offset must be >= 0,
     * offset + size <= struct size and offset must be a multiple of the property alignment.
     */
    FProperty* AddProperty(TUniquePtr<FProperty> Property);

    int32 NumOwnProperties() const { return static_cast<int32>(Properties.size()); }
    const FProperty* GetOwnProperty(int32 Index) const {
        return (Index >= 0 && Index < NumOwnProperties()) ? Properties[static_cast<std::size_t>(Index)].get()
                                                          : nullptr;
    }
    int32 NumProperties(bool bIncludeSuper = true) const;
    const FProperty* FindProperty(LName Name, bool bIncludeSuper = true) const;

    /** Calls Func(const FProperty&) for every property, super struct first. */
    template <typename TFunc>
    void ForEachProperty(TFunc&& Func, bool bIncludeSuper = true) const {
        if (bIncludeSuper && SuperStruct != nullptr) {
            SuperStruct->ForEachProperty(Func, true);
        }
        for (const TUniquePtr<FProperty>& Property : Properties) {
            Func(*Property);
        }
    }

    // ----- Instance helpers (Instance points to raw memory of GetStructureSize() bytes) -----

    /** Enumerates direct reflected edges, including inherited members and inline containers. */
    void VisitObjectReferences(const void* Instance, const FProperty::FReferenceVisitor& Visit) const;

    /** Constructs a default instance in raw memory. For classes use LClass::NewInstance instead. */
    void InitializeStruct(void* Instance) const;
    void DestroyStruct(void* Instance) const;
    void CopyStruct(void* Dest, const void* Src) const;
    bool CompareStruct(const void* A, const void* B) const;

    /** "(Prop=Value,Prop2=Value2)" with every property, super struct first. */
    LString ExportText(const void* Instance) const;
    /**
     * Parses text in the ExportText format. Missing properties keep their value. Unknown names or
     * bad values fail the whole import and leave the instance untouched.
     */
    bool ImportText(void* Instance, const LString& Text,
                    const FPropertyTextContext& Context = FPropertyTextContext()) const;

protected:
    LStruct(LName InName, int32 InSize, int32 InAlignment, const LStruct* InSuper, const FStructOps& InOps,
            bool bInIsClass);

private:
    const LStruct* SuperStruct;
    int32 StructureSize;
    int32 MinAlignment;
    FStructOps Ops;
    bool bIsClass;
    std::vector<TUniquePtr<FProperty>> Properties;
    std::unordered_map<int32, const FProperty*> PropertyByName;
};

/** Creates one object of a class inside an FObjectRegistry. */
using FClassFactoryFn = LObject* (*)(FObjectRegistry& Registry, LObject* Outer, LName Name,
                                     EObjectFlags Flags);

/** Runtime description of an LObject-derived C++ class. */
class LClass final : public LStruct {
public:
    LClass(LName InName, int32 InSize, int32 InAlignment, const LClass* InSuperClass)
        : LStruct(InName, InSize, InAlignment, InSuperClass, FStructOps(), true),
          SuperClass(InSuperClass) {}

    const LClass* GetSuperClass() const { return SuperClass; }

    void AddFunctionName(LName Name) { FunctionNames.push_back(Name); }
    bool HasFunction(LName Name) const {
        for (const LName& Candidate : FunctionNames) {
            if (Candidate == Name) { return true; }
        }
        return SuperClass && SuperClass->HasFunction(Name);
    }

    /** Makes the class instantiable with T's default constructor. T is the C++ type of this class. */
    template <typename T>
    void SetFactory() {
        static_assert(std::is_base_of_v<LObject, T>, "T must derive from LObject");
        static_assert(std::is_default_constructible_v<T>, "T needs a default constructor");
        Factory = [](FObjectRegistry& Registry, LObject* Outer, LName Name, EObjectFlags Flags) -> LObject* {
            return Registry.NewObject<T>(Outer, Name, Flags);
        };
        CreateDefault = []() -> TUniquePtr<LObject> { return MakeUnique<T>(); };
        DefaultObject.reset();
    }

    /** Abstract classes (no factory) cannot be instantiated. */
    bool IsAbstract() const { return Factory == nullptr; }

    /** Game thread: one template owned by this descriptor; abstract classes have none. */
    LObject* GetDefaultObject() const {
        if (!DefaultObject && CreateDefault) {
            DefaultObject = CreateDefault();
            DefaultObject->InitializeObject(LName(LString::Printf("Default__%s", *GetNameString())), nullptr,
                                            EObjectFlags::ClassDefaultObject | EObjectFlags::Rooted);
        }
        return DefaultObject.get();
    }

    /** The registry owns the new object. Returns nullptr for an abstract class. */
    LObject* NewInstance(FObjectRegistry& Registry, LObject* Outer, LName Name,
                         EObjectFlags Flags = EObjectFlags::None) const {
        const LObject* Defaults = GetDefaultObject();
        if (!Defaults) { return nullptr; }
        LObject* Instance = Factory(Registry, Outer, Name, Flags);
        ForEachProperty([&](const FProperty& Property) { Property.CopyFromContainer(Instance, Defaults); });
        return Instance;
    }

private:
    const LClass* SuperClass;
    std::vector<LName> FunctionNames;
    FClassFactoryFn Factory = nullptr;
    TUniquePtr<LObject> (*CreateDefault)() = nullptr;
    mutable TUniquePtr<LObject> DefaultObject;
};
