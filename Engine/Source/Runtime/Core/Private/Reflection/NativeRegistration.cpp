#include "Reflection/ReflectionMacros.h"

namespace LSG::Reflection {

namespace {
FNativeRegistration* GHead = nullptr;  // constant-initialized: safe before any dynamic init
}  // namespace

FNativeRegistration::FNativeRegistration(void (*InFn)()) : Fn(InFn), Next(GHead) {
    GHead = this;
}

void ProcessPendingNativeRegistrations() {
    for (FNativeRegistration* It = GHead; It != nullptr; It = It->Next) {
        if (It->Fn != nullptr) {
            It->Fn();
        }
    }
}

const LEnum* RegisterNativeEnum(const char* Name, bool bIsFlags, std::initializer_list<FNativeEnumEntry> Entries) {
    LEnum* Created = FReflectionRegistry::Get().RegisterEnum(LName(Name), bIsFlags);
    check(Created != nullptr);  // duplicate enum name
    for (const FNativeEnumEntry& Entry : Entries) {
        const LString Display = Entry.DisplayName != nullptr ? LString(Entry.DisplayName) : LString();
        const bool bAdded = Created->AddEntry(LName(Entry.Name), Entry.Value, Display);
        check(bAdded);  // duplicate entry name, or negative value in a flags enum
    }
    return Created;
}

void SetMeta(FProperty* Property, const char* Key, const char* Value) {
    if (Property != nullptr) {
        Property->SetMetaData(LName(Key), LString(Value));
    }
}

}  // namespace LSG::Reflection
