#include "Reflection/Struct.h"

#include <cstring>
#include <new>
#include <string>
#include <vector>

LStruct::LStruct(LName InName, int32 InSize, int32 InAlignment, const LStruct* InSuper,
                 const FStructOps& InOps, bool bInIsClass)
    : SuperStruct(InSuper),
      StructureSize(InSize),
      MinAlignment(InAlignment),
      Ops(InOps),
      bIsClass(bInIsClass) {
    SetObjectName(InName);
}

void LStruct::VisitObjectReferences(const void* Instance, const FProperty::FReferenceVisitor& Visit) const {
    ForEachProperty([&](const FProperty& Property) {
        Property.VisitObjectReferences(Property.ContainerPtrToValuePtr(Instance), Visit);
    });
}

void FStructProperty::VisitObjectReferences(const void* Value, const FReferenceVisitor& Visit) const {
    Struct->VisitObjectReferences(Value, Visit);
}

bool LStruct::IsChildOf(const LStruct* Other) const {
    if (Other == nullptr) {
        return false;
    }
    for (const LStruct* Current = this; Current != nullptr; Current = Current->SuperStruct) {
        if (Current == Other) {
            return true;
        }
    }
    return false;
}

FProperty* LStruct::AddProperty(TUniquePtr<FProperty> Property) {
    if (!Property || Property->GetName().IsNone()) {
        return nullptr;
    }
    if (FindProperty(Property->GetName(), true) != nullptr) {
        return nullptr;
    }
    const int64 Offset = Property->GetOffset();
    const int64 Size = Property->GetSize();
    const int64 Alignment = Property->GetAlignment();
    if (Offset < 0 || Size <= 0 || Alignment <= 0 || Offset + Size > StructureSize ||
        (Offset % Alignment) != 0) {
        return nullptr;
    }
    FProperty* Raw = Property.get();
    Raw->Owner = this;
    PropertyByName.emplace(Raw->GetName().GetComparisonIndex(), Raw);
    Properties.push_back(std::move(Property));
    return Raw;
}

int32 LStruct::NumProperties(bool bIncludeSuper) const {
    int32 Count = NumOwnProperties();
    if (bIncludeSuper && SuperStruct != nullptr) {
        Count += SuperStruct->NumProperties(true);
    }
    return Count;
}

const FProperty* LStruct::FindProperty(LName Name, bool bIncludeSuper) const {
    for (const LStruct* Current = this; Current != nullptr;
         Current = bIncludeSuper ? Current->SuperStruct : nullptr) {
        const auto It = Current->PropertyByName.find(Name.GetComparisonIndex());
        if (It != Current->PropertyByName.end()) {
            return It->second;
        }
    }
    return nullptr;
}

void LStruct::InitializeStruct(void* Instance) const {
    if (Ops.Construct != nullptr) {
        Ops.Construct(Instance);
        return;
    }
    std::memset(Instance, 0, static_cast<std::size_t>(StructureSize));
    ForEachProperty([Instance](const FProperty& Property) {
        Property.InitializeValue(Property.ContainerPtrToValuePtr(Instance));
    });
}

void LStruct::DestroyStruct(void* Instance) const {
    if (Ops.Destruct != nullptr) {
        Ops.Destruct(Instance);
        return;
    }
    ForEachProperty([Instance](const FProperty& Property) {
        Property.DestroyValue(Property.ContainerPtrToValuePtr(Instance));
    });
}

void LStruct::CopyStruct(void* Dest, const void* Src) const {
    if (Ops.Copy != nullptr) {
        Ops.Copy(Dest, Src);
        return;
    }
    ForEachProperty([Dest, Src](const FProperty& Property) { Property.CopyFromContainer(Dest, Src); });
}

bool LStruct::CompareStruct(const void* A, const void* B) const {
    if (Ops.Identical != nullptr) {
        return Ops.Identical(A, B);
    }
    bool bIdentical = true;
    ForEachProperty([A, B, &bIdentical](const FProperty& Property) {
        if (bIdentical && !Property.IdenticalInContainers(A, B)) {
            bIdentical = false;
        }
    });
    return bIdentical;
}

LString LStruct::ExportText(const void* Instance) const {
    std::string Out = "(";
    bool bFirst = true;
    ForEachProperty([&Out, &bFirst, Instance](const FProperty& Property) {
        if (!bFirst) {
            Out += ",";
        }
        bFirst = false;
        Out += *Property.GetName().ToString();
        Out += "=";
        Out += Property.ValueToText(Property.ContainerPtrToValuePtr(Instance));
    });
    Out += ")";
    return LString(Out.c_str());
}

bool LStruct::ImportText(void* Instance, const LString& Text, const FPropertyTextContext& Context) const {
    std::string Content;
    std::vector<std::string> Parts;
    if (!LSG::ReflectionText::StripParens(std::string(*Text), Content) ||
        !LSG::ReflectionText::SplitTopLevel(Content, Parts)) {
        return false;
    }

    // Work on a scratch copy so a failed import leaves the real instance untouched.
    const std::align_val_t Alignment{static_cast<std::size_t>(MinAlignment)};
    void* Scratch = ::operator new(static_cast<std::size_t>(StructureSize), Alignment);
    InitializeStruct(Scratch);
    CopyStruct(Scratch, Instance);

    bool bOk = true;
    for (const std::string& Part : Parts) {
        std::string Key;
        std::string Value;
        if (!LSG::ReflectionText::SplitKeyValue(Part, Key, Value)) {
            bOk = false;
            break;
        }
        const FProperty* Property = FindProperty(LName(Key.c_str()), true);
        if (Property == nullptr ||
            !Property->ValueFromText(Property->ContainerPtrToValuePtr(Scratch), Value, Context)) {
            bOk = false;
            break;
        }
    }
    if (bOk) {
        CopyStruct(Instance, Scratch);
    }
    DestroyStruct(Scratch);
    ::operator delete(Scratch, Alignment);
    return bOk;
}
