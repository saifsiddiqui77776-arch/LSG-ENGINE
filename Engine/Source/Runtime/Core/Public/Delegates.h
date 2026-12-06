#pragma once

#include <atomic>
#include <functional>
#include <type_traits>
#include <utility>

#include "Assert.h"
#include "Containers/Array.h"
#include "CoreTypes.h"
#include "Templates/SmartPointers.h"

/** Opaque id returned by TMulticastDelegate::Add*. Default-constructed handles are invalid. */
class FDelegateHandle {
public:
    FDelegateHandle() = default;

    bool IsValid() const { return Id != 0; }
    void Reset() { Id = 0; }

    friend bool operator==(FDelegateHandle A, FDelegateHandle B) { return A.Id == B.Id; }
    friend bool operator!=(FDelegateHandle A, FDelegateHandle B) { return A.Id != B.Id; }

    /** New process-unique handle (thread-safe). */
    static FDelegateHandle Generate() {
        static std::atomic<uint64> Counter{0};
        FDelegateHandle Handle;
        Handle.Id = Counter.fetch_add(1, std::memory_order_relaxed) + 1;
        return Handle;
    }

private:
    uint64 Id = 0;
};

/**
 * Single-cast delegate: holds at most one bound callable.
 * Bound callables must be copyable. Not thread-safe (game thread only).
 * BindSP holds the object weakly; once it is gone the call does nothing
 * (non-void signatures return a value-initialized result).
 */
template <typename Signature>
class TDelegate;

template <typename Ret, typename... Args>
class TDelegate<Ret(Args...)> {
public:
    template <typename Functor>
    void BindLambda(Functor&& InFunctor) {
        Func = std::forward<Functor>(InFunctor);
    }

    void BindStatic(Ret (*InFunction)(Args...)) {
        check(InFunction != nullptr);
        Func = InFunction;
    }

    template <typename UserClass>
    void BindRaw(UserClass* InObject, Ret (UserClass::*InMethod)(Args...)) {
        check(InObject != nullptr && InMethod != nullptr);
        Func = [InObject, InMethod](Args... InArgs) -> Ret {
            return (InObject->*InMethod)(std::forward<Args>(InArgs)...);
        };
    }

    template <typename UserClass>
    void BindRaw(const UserClass* InObject, Ret (UserClass::*InMethod)(Args...) const) {
        check(InObject != nullptr && InMethod != nullptr);
        Func = [InObject, InMethod](Args... InArgs) -> Ret {
            return (InObject->*InMethod)(std::forward<Args>(InArgs)...);
        };
    }

    template <typename UserClass>
    void BindSP(const TSharedPtr<UserClass>& InObject, Ret (UserClass::*InMethod)(Args...)) {
        check(InObject != nullptr && InMethod != nullptr);
        TWeakPtr<UserClass> Weak = InObject;
        Func = [Weak, InMethod](Args... InArgs) -> Ret {
            TSharedPtr<UserClass> Pinned = Weak.lock();
            if constexpr (std::is_void_v<Ret>) {
                if (Pinned) {
                    ((*Pinned).*InMethod)(std::forward<Args>(InArgs)...);
                }
            } else {
                if (Pinned) {
                    return ((*Pinned).*InMethod)(std::forward<Args>(InArgs)...);
                }
                return Ret{};
            }
        };
    }

    void Unbind() { Func = nullptr; }
    bool IsBound() const { return static_cast<bool>(Func); }

    /** Calls the bound function. Fatal if nothing is bound. */
    Ret Execute(Args... InArgs) const {
        check(IsBound());
        return Func(std::forward<Args>(InArgs)...);
    }

    /** Calls the bound function if there is one. Only for void signatures. */
    bool ExecuteIfBound(Args... InArgs) const {
        static_assert(std::is_void_v<Ret>, "ExecuteIfBound needs a void delegate");
        if (!IsBound()) {
            return false;
        }
        Func(std::forward<Args>(InArgs)...);
        return true;
    }

private:
    std::function<Ret(Args...)> Func;
};

/**
 * Multicast delegate (void return). Listeners run in the order they were added.
 * Safe to Add/Remove/Clear from inside a listener during Broadcast:
 *  - listeners added during a broadcast first run on the next broadcast,
 *  - a listener removed during a broadcast does not run later in that broadcast.
 * Bound callables must be copyable. Not copyable itself, not thread-safe.
 * Destroying the delegate from inside its own broadcast is not allowed.
 */
template <typename Signature>
class TMulticastDelegate;

template <typename... Args>
class TMulticastDelegate<void(Args...)> {
public:
    TMulticastDelegate() = default;
    TMulticastDelegate(const TMulticastDelegate&) = delete;
    TMulticastDelegate& operator=(const TMulticastDelegate&) = delete;
    TMulticastDelegate(TMulticastDelegate&&) = default;
    TMulticastDelegate& operator=(TMulticastDelegate&&) = default;

    template <typename Functor>
    FDelegateHandle AddLambda(Functor&& InFunctor) {
        return AddEntry(nullptr, std::function<void(Args...)>(std::forward<Functor>(InFunctor)));
    }

    FDelegateHandle AddStatic(void (*InFunction)(Args...)) {
        check(InFunction != nullptr);
        return AddEntry(nullptr, std::function<void(Args...)>(InFunction));
    }

    template <typename UserClass>
    FDelegateHandle AddRaw(UserClass* InObject, void (UserClass::*InMethod)(Args...)) {
        check(InObject != nullptr && InMethod != nullptr);
        return AddEntry(InObject, [InObject, InMethod](Args... InArgs) {
            (InObject->*InMethod)(InArgs...);
        });
    }

    /** Holds the object weakly; skipped while the object is gone. RemoveAll(Obj.get()) works. */
    template <typename UserClass>
    FDelegateHandle AddSP(const TSharedPtr<UserClass>& InObject,
                          void (UserClass::*InMethod)(Args...)) {
        check(InObject != nullptr && InMethod != nullptr);
        TWeakPtr<UserClass> Weak = InObject;
        return AddEntry(InObject.get(), [Weak, InMethod](Args... InArgs) {
            if (TSharedPtr<UserClass> Pinned = Weak.lock()) {
                ((*Pinned).*InMethod)(InArgs...);
            }
        });
    }

    /** Removes one listener. Returns false if the handle is invalid or already gone. */
    bool Remove(FDelegateHandle Handle) {
        if (!Handle.IsValid()) {
            return false;
        }
        for (FEntry& Entry : Pending) {
            if (Entry.Handle == Handle && !Entry.bDead) {
                Entry.bDead = true;
                return true;
            }
        }
        for (FEntry& Entry : Entries) {
            if (Entry.Handle == Handle && !Entry.bDead) {
                Entry.bDead = true;
                FlushIfIdle();
                return true;
            }
        }
        return false;
    }

    /** Removes every listener added with AddRaw/AddSP for this object. Returns how many. */
    int32 RemoveAll(const void* InOwner) {
        int32 Removed = 0;
        for (FEntry& Entry : Entries) {
            if (!Entry.bDead && Entry.Owner == InOwner && InOwner != nullptr) {
                Entry.bDead = true;
                ++Removed;
            }
        }
        for (FEntry& Entry : Pending) {
            if (!Entry.bDead && Entry.Owner == InOwner && InOwner != nullptr) {
                Entry.bDead = true;
                ++Removed;
            }
        }
        FlushIfIdle();
        return Removed;
    }

    void Clear() {
        for (FEntry& Entry : Entries) {
            Entry.bDead = true;
        }
        for (FEntry& Entry : Pending) {
            Entry.bDead = true;
        }
        FlushIfIdle();
    }

    bool IsBound() const { return GetNumBound() > 0; }

    int32 GetNumBound() const {
        int32 Count = 0;
        for (const FEntry& Entry : Entries) {
            Count += Entry.bDead ? 0 : 1;
        }
        for (const FEntry& Entry : Pending) {
            Count += Entry.bDead ? 0 : 1;
        }
        return Count;
    }

    void Broadcast(Args... InArgs) const {
        ++BroadcastDepth;
        const int32 Count = Entries.Num();
        for (int32 I = 0; I < Count; ++I) {
            if (!Entries[I].bDead) {
                Entries[I].Func(InArgs...);
            }
        }
        --BroadcastDepth;
        FlushIfIdle();
    }

private:
    struct FEntry {
        FEntry(FDelegateHandle InHandle, const void* InOwner, std::function<void(Args...)> InFunc)
            : Handle(InHandle), Owner(InOwner), Func(std::move(InFunc)) {}

        FDelegateHandle Handle;
        const void* Owner;
        bool bDead = false;
        std::function<void(Args...)> Func;
    };

    FDelegateHandle AddEntry(const void* InOwner, std::function<void(Args...)> InFunc) {
        const FDelegateHandle Handle = FDelegateHandle::Generate();
        if (BroadcastDepth > 0) {
            Pending.Emplace(Handle, InOwner, std::move(InFunc));
        } else {
            Entries.Emplace(Handle, InOwner, std::move(InFunc));
        }
        return Handle;
    }

    /** Outside of a broadcast: drops dead entries and moves pending ones into the live list. */
    void FlushIfIdle() const {
        if (BroadcastDepth > 0) {
            return;
        }
        for (int32 I = Entries.Num() - 1; I >= 0; --I) {
            if (Entries[I].bDead) {
                Entries.RemoveAt(I);
            }
        }
        for (FEntry& Entry : Pending) {
            if (!Entry.bDead) {
                Entries.Emplace(std::move(Entry));
            }
        }
        Pending.Reset();
    }

    mutable TArray<FEntry> Entries;
    mutable TArray<FEntry> Pending;
    mutable int32 BroadcastDepth = 0;
};

#define DECLARE_DELEGATE(Name) using Name = TDelegate<void()>
#define DECLARE_DELEGATE_OneParam(Name, P1) using Name = TDelegate<void(P1)>
#define DECLARE_DELEGATE_TwoParams(Name, P1, P2) using Name = TDelegate<void(P1, P2)>
#define DECLARE_DELEGATE_RetVal(Ret, Name) using Name = TDelegate<Ret()>
#define DECLARE_DELEGATE_RetVal_OneParam(Ret, Name, P1) using Name = TDelegate<Ret(P1)>

#define DECLARE_MULTICAST_DELEGATE(Name) using Name = TMulticastDelegate<void()>
#define DECLARE_MULTICAST_DELEGATE_OneParam(Name, P1) using Name = TMulticastDelegate<void(P1)>
#define DECLARE_MULTICAST_DELEGATE_TwoParams(Name, P1, P2) \
    using Name = TMulticastDelegate<void(P1, P2)>
