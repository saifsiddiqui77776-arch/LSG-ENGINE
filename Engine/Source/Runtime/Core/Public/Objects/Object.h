#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <type_traits>
#include <unordered_set>
#include <unordered_map>
#include <utility>
#include <vector>

#include "CoreTypes.h"
#include "Guid.h"
#include "Name.h"
#include "Templates/SmartPointers.h"

class FObjectRegistry;
struct FBinaryObjectArchive;
class LClass;

enum class EObjectFlags : uint32 {
    None = 0,
    Public = 1u << 0,
    Standalone = 1u << 1,
    Transient = 1u << 2,
    Transactional = 1u << 3,
    PendingKill = 1u << 4,
    Rooted = 1u << 5,
    ClassDefaultObject = 1u << 6,
};

constexpr EObjectFlags operator|(EObjectFlags A, EObjectFlags B) {
    return static_cast<EObjectFlags>(static_cast<uint32>(A) | static_cast<uint32>(B));
}
constexpr EObjectFlags operator&(EObjectFlags A, EObjectFlags B) {
    return static_cast<EObjectFlags>(static_cast<uint32>(A) & static_cast<uint32>(B));
}
constexpr EObjectFlags operator~(EObjectFlags A) {
    return static_cast<EObjectFlags>(~static_cast<uint32>(A));
}

/** Base identity and containment for every reflected runtime object. */
class LObject {
public:
    LObject() = default;
    virtual ~LObject() = default;

    /** Most derived reflected class of this object. Never null. */
    /**
     * Defined inline on purpose: LObject must have no out-of-line virtual function (no "key
     * function"), otherwise its vtable and typeinfo would only be emitted by Object.cpp, which is
     * built with -fno-rtti, and RTTI-enabled code (tests, tools) fails to link.
     */
    virtual const LClass* GetClass() const { return StaticClass(); }
    /** Class description of LObject itself (registered on first use). */
    static const LClass* StaticClass();
    /** True when this object's class is Class or derives from it. */
    bool IsA(const LClass* Class) const;
    template <typename T>
    bool IsA() const {
        return IsA(T::StaticClass());
    }
    LObject(const LObject&) = delete;
    LObject& operator=(const LObject&) = delete;

    const FGuid& GetObjectGuid() const { return ObjectGuid; }
    LName GetName() const { return ObjectName; }
    LObject* GetOuter() const { return Outer; }
    EObjectFlags GetFlags() const { return Flags; }
    bool HasAnyFlags(EObjectFlags InFlags) const {
        return static_cast<uint32>(Flags & InFlags) != 0;
    }
    bool HasAllFlags(EObjectFlags InFlags) const {
        return (static_cast<uint32>(Flags & InFlags) == static_cast<uint32>(InFlags));
    }
    LString GetPathName() const;
    LString GetNameString() const { return ObjectName.ToString(); }

    /** Before editing, ask the scoped handler to capture this Transactional object's old state.
     * False means no capture (no handler, ineligible object, reentry, or handler failure).
     * Game-thread only. Caller cancels registry GC before changing references/roots as usual.
     * Does not dirty packages, mutate values, deduplicate records or retain objects for GC.
     */
    bool Modify();

    void SetFlags(EObjectFlags InFlags) {
        Flags = Flags | InFlags;
    }
    void ClearFlags(EObjectFlags InFlags) {
        Flags = Flags & ~InFlags;
    }

protected:
    void SetObjectName(LName InName) { ObjectName = InName; }
    void SetObjectOuter(LObject* InOuter) { Outer = InOuter; }

private:
    friend class FObjectRegistry;
    friend struct FBinaryObjectArchive;
    friend class LClass;
    template <typename T> friend class TWeakObjectPtr;
    // Allocated only when someone takes a weak reference (game thread).
    mutable std::shared_ptr<const uint8> Lifetime;
    void InitializeObject(LName InName, LObject* InOuter, EObjectFlags InFlags) {
        ObjectName = InName;
        Outer = InOuter;
        Flags = InFlags;
    }

    FGuid ObjectGuid = FGuid::NewGuid();
    LName ObjectName;
    LObject* Outer = nullptr;  // non-owning; registry controls object lifetime
    EObjectFlags Flags = EObjectFlags::None;
};

/** Package is a named top-level containment object. */
class LPackage final : public LObject {
public:
    static const LClass* StaticClass();
    const LClass* GetClass() const override { return StaticClass(); }
};

/** Owns objects, enforces unique sibling names and provides path lookup and game-thread GC. */
class FObjectRegistry {
public:
    FObjectRegistry() = default;
    ~FObjectRegistry();
    FObjectRegistry(const FObjectRegistry&) = delete;
    FObjectRegistry& operator=(const FObjectRegistry&) = delete;

    template <typename T, typename... TArgs>
    T* NewObject(LObject* Outer, LName Name, EObjectFlags Flags, TArgs&&... Args) {
        static_assert(std::is_base_of_v<LObject, T>, "T must derive from LObject");
        TUniquePtr<T> Object = MakeUnique<T>(std::forward<TArgs>(Args)...);
        T* Raw = Object.get();
        std::lock_guard<std::mutex> Lock(Mutex);
        const LName UniqueName = MakeUniqueNameLocked(Outer, Name);
        Raw->InitializeObject(UniqueName, Outer, Flags);
        const std::string Path(*Raw->GetPathName());
        CancelCollectionLocked();
        Objects.emplace(Path, std::move(Object));
        return Raw;
    }

    template <typename T, typename... TArgs>
        requires ((!std::is_same_v<std::remove_cvref_t<TArgs>, EObjectFlags>) && ...)
    T* NewObject(LObject* Outer, LName Name, TArgs&&... Args) {
        return NewObject<T>(Outer, Name, EObjectFlags::None, std::forward<TArgs>(Args)...);
    }

    LObject* FindObject(const LString& Path) const;
    bool RenameObject(LObject& Object, LName NewName);
    bool DestroyObject(const LString& Path);
    std::size_t Num() const;
    void Clear();

    /** Game-thread safe point. Starts/resumes a cycle; true means it finished (or was empty).
     * Only Rooted objects seed marking. Reflected strong references and Outer retain local targets;
     * an outer does not retain its children. Weak/soft references do not retain objects.
     * Budget counts objects scanned, traced or swept; a single object's fields are visited together,
     * so this is not a time limit. A zero budget does no object work.
     * Keep the graph quiescent between steps: cancel before editing roots/links or accessing garbage.
     * Creating, renaming, destroying or clearing objects cancels automatically. Cancellation cannot
     * restore objects already swept. External owners (other registries, class defaults, raw pointers)
     * must root their targets here; foreign objects are not traced. Destructors run under the registry
     * lock: they must not reenter it or dereference other garbage. Children precede local outers.
     */
    bool CollectGarbageStep(std::size_t ObjectBudget);
    /** Discards pending GC work; call before changing flags or reflected object references. */
    void CancelGarbageCollection();

    /** Counted external GC roots. Game-thread owner must release before registry destruction.
     * Retained objects (or their outers) cannot be explicitly destroyed. Clear invalidates all. */
    bool RetainObject(LObject& Object);
    void ReleaseObject(LObject& Object);

private:
    friend struct FBinaryObjectArchive;
    LName MakeUniqueNameLocked(LObject* Outer, LName RequestedName) const;
    std::string MakePath(const LObject& Object, LName Name) const;

    mutable std::mutex Mutex;
    // Descending paths put every child before its outer during incremental sweep.
    using FObjectMap = std::map<std::string, TUniquePtr<LObject>, std::greater<>>;
    FObjectMap Objects;
    std::unordered_map<LObject*, std::size_t> RetainedObjects;
    enum class ECollectionPhase { Idle, Roots, Mark, Sweep };
    ECollectionPhase CollectionPhase = ECollectionPhase::Idle;
    FObjectMap::iterator Cursor{};
    std::unordered_set<LObject*> Unmarked;
    std::vector<LObject*> MarkStack;
    void CancelCollectionLocked();
    mutable uint64 NextGeneratedName = 1;
};
