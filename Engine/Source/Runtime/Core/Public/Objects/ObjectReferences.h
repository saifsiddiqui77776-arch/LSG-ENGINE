#pragma once

#include "Objects/Cast.h"

/** Non-owning identity reference. Read and destroy objects on the game thread. */
template <typename T = LObject>
class TWeakObjectPtr {
public:
    TWeakObjectPtr() = default;
    explicit TWeakObjectPtr(T* InObject) : Object(InObject) {
        if (Object) {
            if (!Object->Lifetime) { Object->Lifetime = std::make_shared<const uint8>(0); }
            Lifetime = Object->Lifetime;
        }
    }

    T* Get() const {
        if (!GetEvenIfPendingKill()) { return nullptr; }
        return Object->HasAnyFlags(EObjectFlags::PendingKill) ? nullptr : Object;
    }
    /** Lifetime-only lookup for releasing external retention after PendingKill is set. */
    T* GetEvenIfPendingKill() const { return Lifetime.expired() ? nullptr : Object; }

private:
    T* Object = nullptr;
    std::weak_ptr<const uint8> Lifetime;
};

/** Path reference, resolved in the supplied registry. Does not load or own the target. */
template <typename T = LObject>
class TSoftObjectPtr {
public:
    TSoftObjectPtr() = default;
    explicit TSoftObjectPtr(LString InPath) : Path(std::move(InPath)) {}
    explicit TSoftObjectPtr(const T* Object) : Path(Object ? Object->GetPathName() : LString()) {}

    const LString& GetPath() const { return Path; }
    T* Resolve(const FObjectRegistry& Registry) const {
        // An unreflected subclass inherits its parent's StaticClass and cannot be downcast safely.
        if constexpr (!std::is_same_v<T, LObject>) {
            static_assert(std::is_same_v<typename T::ThisClass, T>, "Soft targets must declare reflection");
        }
        LObject* Object = Registry.FindObject(Path);
        return Object && !Object->HasAnyFlags(EObjectFlags::PendingKill) ? Cast<T>(Object) : nullptr;
    }

private:
    LString Path;
};
