#include "Objects/Object.h"

#include <string>

#include "Reflection/Reflection.h"
#include "Reflection/ReflectionMacros.h"

const LClass* LObject::StaticClass() {
    static const LClass* Cached =
        LSG::Reflection::RegisterNativeClass<LObject>("LObject", nullptr, nullptr);
    return Cached;
}

const LClass* LPackage::StaticClass() {
    static const LClass* Cached =
        LSG::Reflection::RegisterNativeClass<LPackage>("LPackage", LObject::StaticClass(), nullptr);
    return Cached;
}

bool LObject::IsA(const LClass* Class) const {
    const LClass* Mine = GetClass();
    return Class != nullptr && Mine != nullptr && Mine->IsChildOf(Class);
}

namespace {
LSG::Reflection::FNativeRegistration GRegisterLObject([] { (void)LObject::StaticClass(); });
LSG::Reflection::FNativeRegistration GRegisterLPackage([] { (void)LPackage::StaticClass(); });
}  // namespace

FObjectRegistry::~FObjectRegistry() {
    Clear();
}

LString LObject::GetPathName() const {
    if (Outer == nullptr) {
        return ObjectName.ToString();
    }
    return Outer->GetPathName() + "." + ObjectName.ToString();
}

std::string FObjectRegistry::MakePath(const LObject& Object, LName Name) const {
    if (Object.GetOuter() == nullptr) {
        return std::string(*Name.ToString());
    }
    return std::string(*Object.GetOuter()->GetPathName()) + "." + *Name.ToString();
}

LName FObjectRegistry::MakeUniqueNameLocked(LObject* Outer, LName RequestedName) const {
    const LName BaseName = RequestedName.IsNone() ? LName("Object") : RequestedName;
    LName Candidate = BaseName;
    auto IsTaken = [this, Outer](LName Name) {
        const std::string Prefix = Outer != nullptr ? std::string(*Outer->GetPathName()) + "." : "";
        return Objects.find(Prefix + *Name.ToString()) != Objects.end();
    };
    if (!IsTaken(Candidate)) {
        return Candidate;
    }
    uint64 Suffix = NextGeneratedName;
    do {
        Candidate = LName(LString::Printf("%s_%llu", *BaseName.ToString(),
                                          static_cast<unsigned long long>(Suffix++)));
    } while (IsTaken(Candidate));
    NextGeneratedName = Suffix;
    return Candidate;
}

LObject* FObjectRegistry::FindObject(const LString& Path) const {
    std::lock_guard<std::mutex> Lock(Mutex);
    const auto It = Objects.find(*Path);
    return It == Objects.end() ? nullptr : It->second.get();
}

bool FObjectRegistry::RenameObject(LObject& Object, LName NewName) {
    if (NewName.IsNone()) {
        return false;
    }
    std::lock_guard<std::mutex> Lock(Mutex);
    const std::string OldPath(*Object.GetPathName());
    const auto It = Objects.find(OldPath);
    if (It == Objects.end() || It->second.get() != &Object) {
        return false;
    }
    const std::string NewPath = MakePath(Object, NewName);
    if (NewPath != OldPath && Objects.find(NewPath) != Objects.end()) {
        return false;
    }
    Object.SetObjectName(NewName);
    CancelCollectionLocked();
    FObjectMap Reindexed;
    for (auto& Entry : Objects) {
        Reindexed.emplace(std::string(*Entry.second->GetPathName()), std::move(Entry.second));
    }
    Objects.swap(Reindexed);
    return true;
}

bool FObjectRegistry::DestroyObject(const LString& Path) {
    std::lock_guard<std::mutex> Lock(Mutex);
    const std::string Prefix = std::string(*Path) + ".";
    const auto It = Objects.find(*Path);
    if (It == Objects.end()) {
        return false;
    }
    for (const auto& [Object, Count] : RetainedObjects) {
        (void)Count;
        for (const LObject* Ancestor = Object; Ancestor; Ancestor = Ancestor->GetOuter()) {
            if (Ancestor == It->second.get()) return false;
        }
    }
    CancelCollectionLocked();
    for (auto Child = Objects.begin(); Child != Objects.end();) {
        if (Child->first.compare(0, Prefix.size(), Prefix) == 0) {
            Child = Objects.erase(Child);
        } else {
            ++Child;
        }
    }
    Objects.erase(It);
    return true;
}

std::size_t FObjectRegistry::Num() const {
    std::lock_guard<std::mutex> Lock(Mutex);
    return Objects.size();
}

void FObjectRegistry::Clear() {
    std::lock_guard<std::mutex> Lock(Mutex);
    CancelCollectionLocked();
    RetainedObjects.clear();
    // Map destruction order is unspecified; erase explicitly to keep outers alive for their children.
    while (!Objects.empty()) {
        Objects.erase(Objects.begin());
    }
}

void FObjectRegistry::CancelCollectionLocked() {
    CollectionPhase = ECollectionPhase::Idle;
    Cursor = Objects.end();
    MarkStack.clear();
    Unmarked.clear();
}

void FObjectRegistry::CancelGarbageCollection() {
    std::lock_guard<std::mutex> Lock(Mutex);
    CancelCollectionLocked();
}

bool FObjectRegistry::RetainObject(LObject& Object) {
    std::lock_guard<std::mutex> Lock(Mutex);
    const auto It = Objects.find(*Object.GetPathName());
    if (It == Objects.end() || It->second.get() != &Object || Object.HasAnyFlags(EObjectFlags::PendingKill)) return false;
    CancelCollectionLocked();
    ++RetainedObjects[&Object];
    return true;
}

void FObjectRegistry::ReleaseObject(LObject& Object) {
    std::lock_guard<std::mutex> Lock(Mutex);
    const auto It = RetainedObjects.find(&Object);
    if (It == RetainedObjects.end()) return;
    CancelCollectionLocked();
    if (--It->second == 0) RetainedObjects.erase(It);
}

bool FObjectRegistry::CollectGarbageStep(std::size_t ObjectBudget) {
    std::lock_guard<std::mutex> Lock(Mutex);
    if (CollectionPhase == ECollectionPhase::Idle) {
        if (Objects.empty()) {
            return true;
        }
        Cursor = Objects.begin();
        CollectionPhase = ECollectionPhase::Roots;
    }
    // Membership is tested before following an edge: pointers outside this registry are never traced.
    auto Mark = [this](LObject* Target) {
        if (Unmarked.erase(Target) != 0) {
            MarkStack.push_back(Target);
        }
    };
    while (ObjectBudget > 0) {
        if (CollectionPhase == ECollectionPhase::Roots) {
            LObject* Object = Cursor->second.get();
            if (Object->HasAnyFlags(EObjectFlags::Rooted) || RetainedObjects.contains(Object)) {
                MarkStack.push_back(Object);
            } else {
                Unmarked.insert(Object);
            }
            if (++Cursor == Objects.end()) {
                CollectionPhase = ECollectionPhase::Mark;
            }
        } else if (CollectionPhase == ECollectionPhase::Mark) {
            if (MarkStack.empty()) {
                Cursor = Objects.begin();
                CollectionPhase = ECollectionPhase::Sweep;
                continue;
            }
            LObject* Object = MarkStack.back();
            MarkStack.pop_back();
            Mark(Object->GetOuter());
            Object->GetClass()->VisitObjectReferences(Object, Mark);
        } else {
            if (Unmarked.erase(Cursor->second.get()) != 0) {
                Cursor = Objects.erase(Cursor);
            } else {
                ++Cursor;
            }
            if (Cursor == Objects.end()) {
                CancelCollectionLocked();
                return true;
            }
        }
        --ObjectBudget;
    }
    return false;
}
