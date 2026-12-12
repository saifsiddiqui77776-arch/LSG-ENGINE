#include "Transactions.h"
#include "Assert.h"
#include "Objects/ObjectReferences.h"
#include "Reflection/Struct.h"
#include <algorithm>
#include <new>
#include <thread>

namespace LSG::Editor {
namespace {
struct FRetention {
    FObjectRegistry& Registry;
    TWeakObjectPtr<> Object;
    FRetention(FObjectRegistry& InRegistry, LObject& InObject) : Registry(InRegistry), Object(&InObject) {}
    ~FRetention() { if (auto* Value = Object.GetEvenIfPendingKill()) Registry.ReleaseObject(*Value); }
};
struct FValueDeleter {
    const FProperty* Property;
    void operator()(void* Data) const {
        Property->DestroyValue(Data);
        ::operator delete(Data,std::align_val_t(std::max(static_cast<std::size_t>(Property->GetAlignment()),alignof(std::max_align_t))));
    }
};
struct FValue {
    const FProperty& Property;
    std::unique_ptr<void,FValueDeleter> Data;
    explicit FValue(const FProperty& P, const void* Object) : Property(P),
        Data(::operator new(static_cast<std::size_t>(P.GetSize()), std::align_val_t(std::max(static_cast<std::size_t>(P.GetAlignment()),alignof(std::max_align_t)))),FValueDeleter{&P}) {
        P.InitializeValue(Data.get()); P.CopyValuePtr(Data.get(), P.ContainerPtrToValuePtr(Object));
    }
};
struct FSnapshot {
    TWeakObjectPtr<> Object;
    std::vector<std::unique_ptr<FValue>> Values;
    std::vector<std::shared_ptr<FRetention>> Roots;
    std::size_t Bytes = 0;
    bool IsValid() const {
        if (!Object.Get()) return false;
        return std::all_of(Roots.begin(), Roots.end(), [](const auto& Root) { return Root->Object.Get() != nullptr; });
    }
    void Apply() const {
        for (const auto& V : Values) V->Property.CopyValuePtr(V->Property.ContainerPtrToValuePtr(Object.Get()), V->Data.get());
    }
    bool Equals(const FSnapshot& Other) const {
        for (std::size_t I = 0; I < Values.size(); ++I)
            if (!Values[I]->Property.ValuesIdentical(Values[I]->Data.get(), Other.Values[I]->Data.get())) return false;
        return true;
    }
};
struct FChange { FSnapshot Before, After; };
struct FEntry {
    std::string Label;
    std::vector<FChange> Changes;
    std::size_t Bytes = 0;
    uint64 BeforeId = 0, AfterId = 0;
};
}
struct FTransactionManager::FImpl {
    FObjectRegistry& Registry;
    std::thread::id Thread = std::this_thread::get_id();
    std::vector<FEntry> Entries;
    FEntry Pending;
    std::size_t Cursor = 0, MaxEntries, MaxBytes;
    uint64 State = 0, Saved = 0, Next = 0;
    unsigned Depth = 0, Revision = 0;
    bool bCanceled = false;
    void Check() const { check(Thread == std::this_thread::get_id()); }
    bool Snapshot(LObject& Object, FSnapshot& Out, std::size_t Budget) {
        Out.Object = TWeakObjectPtr<>(&Object);
        if (!Registry.RetainObject(Object)) return false;
        Out.Roots.push_back(std::make_shared<FRetention>(Registry, Object));
        bool bOk = true;
        Object.GetClass()->ForEachProperty([&](const FProperty& P) {
            if (!bOk) return;
            const auto Bytes = static_cast<std::size_t>(P.GetSize()) + P.ValueToText(P.ContainerPtrToValuePtr(&Object)).size();
            if (Bytes > Budget - std::min(Budget, Out.Bytes)) { bOk = false; return; }
            auto Value = std::make_unique<FValue>(P, &Object);
            P.VisitObjectReferences(Value->Data.get(), [&](LObject* Ref) {
                if (!bOk) return;
                if (!Registry.RetainObject(*Ref)) { bOk = false; return; }
                Out.Roots.push_back(std::make_shared<FRetention>(Registry, *Ref));
            });
            Out.Bytes += Bytes; Out.Values.push_back(std::move(Value));
        });
        return bOk;
    }
    bool Apply(const FEntry& Entry, bool bAfter) {
        for (const auto& Change : Entry.Changes) if (!(bAfter ? Change.After : Change.Before).IsValid()) return false;
        Registry.CancelGarbageCollection();
        for (const auto& Change : Entry.Changes) (bAfter ? Change.After : Change.Before).Apply();
        return true;
    }
};
FTransactionManager::FTransactionManager(FObjectRegistry& Registry, std::size_t MaxEntries, std::size_t MaxBytes)
    : Impl(std::make_unique<FImpl>(FImpl{Registry, std::this_thread::get_id(), {}, {}, 0,
          std::max(std::size_t(1), MaxEntries), std::max(std::size_t(1), MaxBytes)})) {}
FTransactionManager::~FTransactionManager() = default;
void FTransactionManager::Begin(std::string Label) {
    auto& I = *Impl; I.Check();
    if (I.Depth++ == 0) { I.Pending = {}; I.Pending.Label = Label.substr(0, 256); I.bCanceled = false; }
}
bool FTransactionManager::CaptureObject(LObject& Object) {
    auto& I = *Impl; I.Check();
    if (!I.Depth || I.bCanceled) return false;
    for (const auto& C : I.Pending.Changes) if (C.Before.Object.Get() == &Object) return true;
    FChange Change;
    if (!I.Snapshot(Object, Change.Before, I.MaxBytes - I.Pending.Bytes)) return false;
    I.Pending.Bytes += Change.Before.Bytes;
    I.Pending.Changes.push_back(std::move(Change)); return true;
}
void FTransactionManager::End(bool bCancel) {
    auto& I = *Impl; I.Check(); check(I.Depth > 0);
    I.bCanceled |= bCancel;
    if (--I.Depth) return;
    if (!I.bCanceled) for (auto& C : I.Pending.Changes) {
        auto* Object = C.Before.Object.Get();
        if (!Object || !I.Snapshot(*Object, C.After, I.MaxBytes - I.Pending.Bytes)) { I.bCanceled = true; break; }
        I.Pending.Bytes += C.After.Bytes;
    }
    if (I.bCanceled) { I.Apply(I.Pending, false); I.Pending = {}; ++I.Revision; return; }
    std::erase_if(I.Pending.Changes, [](const FChange& C) { return C.Before.Equals(C.After); });
    if (I.Pending.Changes.empty()) { I.Pending = {}; return; }
    I.Entries.erase(I.Entries.begin() + static_cast<std::ptrdiff_t>(I.Cursor), I.Entries.end());
    I.Pending.BeforeId = I.State; I.Pending.AfterId = I.State = ++I.Next;
    I.Entries.push_back(std::move(I.Pending)); I.Pending = {};
    std::size_t Total = 0; for (const auto& E : I.Entries) Total += E.Bytes;
    while (I.Entries.size() > I.MaxEntries || Total > I.MaxBytes) { Total -= I.Entries.front().Bytes; I.Entries.erase(I.Entries.begin()); }
    I.Cursor = I.Entries.size(); ++I.Revision;
}
bool FTransactionManager::CanUndo() const { Impl->Check(); return !Impl->Depth && Impl->Cursor > 0; }
bool FTransactionManager::CanRedo() const { Impl->Check(); return !Impl->Depth && Impl->Cursor < Impl->Entries.size(); }
bool FTransactionManager::Undo() {
    auto& I = *Impl; I.Check(); if (!CanUndo() || !I.Apply(I.Entries[I.Cursor - 1], false)) return false;
    I.State = I.Entries[--I.Cursor].BeforeId; ++I.Revision; return true;
}
bool FTransactionManager::Redo() {
    auto& I = *Impl; I.Check(); if (!CanRedo() || !I.Apply(I.Entries[I.Cursor], true)) return false;
    I.State = I.Entries[I.Cursor++].AfterId; ++I.Revision; return true;
}
bool FTransactionManager::IsDirty() const { Impl->Check(); return Impl->State != Impl->Saved; }
void FTransactionManager::MarkSaved() { Impl->Check(); Impl->Saved = Impl->State; ++Impl->Revision; }
void FTransactionManager::Clear() { auto& I = *Impl; I.Check(); check(!I.Depth); I.Entries.clear(); I.Cursor = 0; ++I.Revision; }
std::vector<std::string> FTransactionManager::GetHistory() const {
    Impl->Check(); std::vector<std::string> Result;
    for (const auto& E : Impl->Entries) Result.push_back(E.Label);
    return Result;
}
std::size_t FTransactionManager::GetCursor() const { Impl->Check(); return Impl->Cursor; }
unsigned FTransactionManager::GetRevision() const { Impl->Check(); return Impl->Revision; }
FScopedTransaction::FScopedTransaction(FTransactionManager& InManager, std::string Label)
    : Manager(InManager), Handler(&InManager) { Manager.Begin(std::move(Label)); }
FScopedTransaction::~FScopedTransaction() { Manager.End(bCanceled); }
} // namespace LSG::Editor
