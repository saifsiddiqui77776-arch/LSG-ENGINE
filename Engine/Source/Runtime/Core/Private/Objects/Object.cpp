#include "Objects/Object.h"

#include <string>

#include "Reflection/Reflection.h"
#include "Reflection/ReflectionMacros.h"

const LClass* LObject::StaticClass() {
    static const LClass* Cached =
        LSG::Reflection::RegisterNativeClass<LObject>("LObject", nullptr, nullptr);
    return Cached;
}

const LClass* LObject::GetClass() const {
    return StaticClass();
}

bool LObject::IsA(const LClass* Class) const {
    const LClass* Mine = GetClass();
    return Class != nullptr && Mine != nullptr && Mine->IsChildOf(Class);
}

namespace {
LSG::Reflection::FNativeRegistration GRegisterLObject([] { (void)LObject::StaticClass(); });
}  // namespace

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
    std::unordered_map<std::string, TUniquePtr<LObject>> Reindexed;
    Reindexed.reserve(Objects.size());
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
    Objects.erase(It);
    for (auto Child = Objects.begin(); Child != Objects.end();) {
        if (Child->first.compare(0, Prefix.size(), Prefix) == 0) {
            Child = Objects.erase(Child);
        } else {
            ++Child;
        }
    }
    return true;
}

std::size_t FObjectRegistry::Num() const {
    std::lock_guard<std::mutex> Lock(Mutex);
    return Objects.size();
}

void FObjectRegistry::Clear() {
    std::lock_guard<std::mutex> Lock(Mutex);
    Objects.clear();
}
