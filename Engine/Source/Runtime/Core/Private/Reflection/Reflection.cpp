#include "Reflection/Reflection.h"

namespace {
bool IsValidLayout(int32 Size, int32 Alignment) {
    return Size > 0 && Alignment > 0 && (Alignment & (Alignment - 1)) == 0;
}
}  // namespace

FReflectionRegistry& FReflectionRegistry::Get() {
    static FReflectionRegistry* Instance = new FReflectionRegistry();
    return *Instance;
}

bool FReflectionRegistry::IsRegisteredLocked(const LStruct* Type) const {
    if (Type == nullptr) {
        return false;
    }
    const auto It = StructByName.find(Type->GetName().GetComparisonIndex());
    return It != StructByName.end() && It->second == Type;
}

LEnum* FReflectionRegistry::RegisterEnum(LName Name, bool bIsFlags) {
    std::lock_guard<std::mutex> Lock(Mutex);
    if (Name.IsNone() || EnumByName.find(Name.GetComparisonIndex()) != EnumByName.end()) {
        return nullptr;
    }
    TUniquePtr<LEnum> Created = MakeUnique<LEnum>(Name, bIsFlags);
    LEnum* Raw = Created.get();
    EnumByName.emplace(Name.GetComparisonIndex(), Raw);
    Enums.push_back(std::move(Created));
    return Raw;
}

LStruct* FReflectionRegistry::RegisterStruct(LName Name, int32 Size, int32 Alignment, const LStruct* Super,
                                             const FStructOps& Ops) {
    std::lock_guard<std::mutex> Lock(Mutex);
    if (Name.IsNone() || !IsValidLayout(Size, Alignment)) {
        return nullptr;
    }
    if (StructByName.find(Name.GetComparisonIndex()) != StructByName.end()) {
        return nullptr;
    }
    if (Super != nullptr && (!IsRegisteredLocked(Super) || Super->IsClass() || Size < Super->GetStructureSize())) {
        return nullptr;
    }
    TUniquePtr<LStruct> Created = MakeUnique<LStruct>(Name, Size, Alignment, Super, Ops);
    LStruct* Raw = Created.get();
    StructByName.emplace(Name.GetComparisonIndex(), Raw);
    Structs.push_back(std::move(Created));
    return Raw;
}

LClass* FReflectionRegistry::RegisterClass(LName Name, int32 Size, int32 Alignment, const LClass* Super) {
    std::lock_guard<std::mutex> Lock(Mutex);
    if (Name.IsNone() || !IsValidLayout(Size, Alignment)) {
        return nullptr;
    }
    if (StructByName.find(Name.GetComparisonIndex()) != StructByName.end()) {
        return nullptr;
    }
    if (Super != nullptr && (!IsRegisteredLocked(Super) || Size < Super->GetStructureSize())) {
        return nullptr;
    }
    TUniquePtr<LClass> Created = MakeUnique<LClass>(Name, Size, Alignment, Super);
    LClass* Raw = Created.get();
    StructByName.emplace(Name.GetComparisonIndex(), Raw);
    Structs.push_back(std::move(Created));
    return Raw;
}

LEnum* FReflectionRegistry::FindEnum(LName Name) const {
    std::lock_guard<std::mutex> Lock(Mutex);
    const auto It = EnumByName.find(Name.GetComparisonIndex());
    return It == EnumByName.end() ? nullptr : It->second;
}

LStruct* FReflectionRegistry::FindStruct(LName Name) const {
    std::lock_guard<std::mutex> Lock(Mutex);
    const auto It = StructByName.find(Name.GetComparisonIndex());
    if (It == StructByName.end() || It->second->IsClass()) {
        return nullptr;
    }
    return It->second;
}

LClass* FReflectionRegistry::FindClass(LName Name) const {
    std::lock_guard<std::mutex> Lock(Mutex);
    const auto It = StructByName.find(Name.GetComparisonIndex());
    if (It == StructByName.end() || !It->second->IsClass()) {
        return nullptr;
    }
    return static_cast<LClass*>(It->second);
}

int32 FReflectionRegistry::NumEnums() const {
    std::lock_guard<std::mutex> Lock(Mutex);
    return static_cast<int32>(Enums.size());
}

int32 FReflectionRegistry::NumStructs() const {
    std::lock_guard<std::mutex> Lock(Mutex);
    int32 Count = 0;
    for (const TUniquePtr<LStruct>& Type : Structs) {
        if (!Type->IsClass()) {
            ++Count;
        }
    }
    return Count;
}

int32 FReflectionRegistry::NumClasses() const {
    std::lock_guard<std::mutex> Lock(Mutex);
    int32 Count = 0;
    for (const TUniquePtr<LStruct>& Type : Structs) {
        if (Type->IsClass()) {
            ++Count;
        }
    }
    return Count;
}

std::vector<const LClass*> FReflectionRegistry::GetClassesDerivedFrom(const LClass* Base) const {
    std::vector<const LClass*> Result;
    if (Base == nullptr) {
        return Result;
    }
    std::lock_guard<std::mutex> Lock(Mutex);
    for (const TUniquePtr<LStruct>& Type : Structs) {
        if (Type->IsClass() && Type.get() != Base && Type->IsChildOf(Base)) {
            Result.push_back(static_cast<const LClass*>(Type.get()));
        }
    }
    return Result;
}

void FReflectionRegistry::Clear() {
    std::lock_guard<std::mutex> Lock(Mutex);
    StructByName.clear();
    EnumByName.clear();
    Structs.clear();
    Enums.clear();
}
