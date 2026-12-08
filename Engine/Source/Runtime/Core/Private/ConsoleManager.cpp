#include "Console/ConsoleManager.h"

#include <algorithm>
#include <cmath>

#include "Assert.h"
#include "Logging.h"
#include "Misc/Parse.h"

namespace {

std::string LowerKey(const char* Name) {
    std::string Key(Name != nullptr ? Name : "");
    for (char& Ch : Key) {
        if (Ch >= 'A' && Ch <= 'Z') {
            Ch = static_cast<char>(Ch - 'A' + 'a');
        }
    }
    return Key;
}

void Emit(const FConsoleOutput& Output, const LString& Line) {
    if (Output) {
        Output(Line);
    }
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// FConsoleVariable
// ---------------------------------------------------------------------------------------------

FConsoleVariable::FConsoleVariable(const char* InName, EConsoleVariableType InType, const LString& DefaultValue,
                                   const char* InHelp, uint32 InFlags)
    : Name(InName), Help(InHelp != nullptr ? InHelp : ""), Type(InType), Flags(InFlags) {
    // Store the default in canonical form, so GetDefaultString matches what Set would produce.
    Store(DefaultValue);
    DefaultText = GetString();
    bRegistered = FConsoleManager::Get().RegisterVariable(this);
}

FConsoleVariable::~FConsoleVariable() {
    if (bRegistered) {
        FConsoleManager::Get().UnregisterVariable(this);
    }
}

bool FConsoleVariable::GetBool() const {
    switch (Type) {
        case EConsoleVariableType::Bool:
        case EConsoleVariableType::Int: return IntValue.load() != 0;
        case EConsoleVariableType::Float: return FloatValue.load() != 0.0;
        case EConsoleVariableType::String: {
            bool Parsed = false;
            return FParse::Bool(GetString(), Parsed) && Parsed;
        }
    }
    return false;
}

int32 FConsoleVariable::GetInt() const {
    switch (Type) {
        case EConsoleVariableType::Bool:
        case EConsoleVariableType::Int: return static_cast<int32>(IntValue.load());
        case EConsoleVariableType::Float: {
            const double Value = FloatValue.load();
            if (Value >= static_cast<double>(INT32_MAX)) {
                return INT32_MAX;
            }
            if (Value <= static_cast<double>(INT32_MIN)) {
                return INT32_MIN;
            }
            return static_cast<int32>(Value);
        }
        case EConsoleVariableType::String: {
            int32 Parsed = 0;
            return FParse::Int32(GetString(), Parsed) ? Parsed : 0;
        }
    }
    return 0;
}

float FConsoleVariable::GetFloat() const {
    switch (Type) {
        case EConsoleVariableType::Bool:
        case EConsoleVariableType::Int: return static_cast<float>(IntValue.load());
        case EConsoleVariableType::Float: return static_cast<float>(FloatValue.load());
        case EConsoleVariableType::String: {
            double Parsed = 0.0;
            return FParse::Double(GetString(), Parsed) ? static_cast<float>(Parsed) : 0.0f;
        }
    }
    return 0.0f;
}

LString FConsoleVariable::GetString() const {
    switch (Type) {
        case EConsoleVariableType::Bool: return LString(IntValue.load() != 0 ? "true" : "false");
        case EConsoleVariableType::Int: return LString::FromInt(IntValue.load());
        case EConsoleVariableType::Float: return LString::Printf("%.9g", FloatValue.load());
        case EConsoleVariableType::String: {
            std::lock_guard<std::mutex> Lock(StringMutex);
            return StringValue;
        }
    }
    return LString();
}

bool FConsoleVariable::CanSet(EConsoleSetBy By) const {
    if ((Flags & ECVF::ReadOnly) != 0 && By != EConsoleSetBy::Constructor) {
        return false;
    }
    return static_cast<uint8>(By) >= static_cast<uint8>(SetBy.load());
}

void FConsoleVariable::Store(const LString& Text) {
    switch (Type) {
        case EConsoleVariableType::Bool: {
            bool Parsed = false;
            FParse::Bool(Text, Parsed);
            IntValue.store(Parsed ? 1 : 0);
            break;
        }
        case EConsoleVariableType::Int: {
            int32 Parsed = 0;
            FParse::Int32(Text, Parsed);
            IntValue.store(Parsed);
            break;
        }
        case EConsoleVariableType::Float: {
            double Parsed = 0.0;
            FParse::Double(Text, Parsed);
            FloatValue.store(static_cast<double>(static_cast<float>(Parsed)));
            break;
        }
        case EConsoleVariableType::String: {
            std::lock_guard<std::mutex> Lock(StringMutex);
            StringValue = Text;
            break;
        }
    }
}

bool FConsoleVariable::Commit(const LString& Text, EConsoleSetBy By) {
    if (!CanSet(By)) {
        return false;
    }
    Store(Text);
    SetBy.store(By);
    if (OnChanged) {
        OnChanged(*this);
    }
    return true;
}

bool FConsoleVariable::Set(const LString& Text, EConsoleSetBy By) {
    switch (Type) {
        case EConsoleVariableType::Bool: {
            bool Parsed = false;
            if (!FParse::Bool(Text, Parsed)) {
                return false;
            }
            break;
        }
        case EConsoleVariableType::Int: {
            int32 Parsed = 0;
            if (!FParse::Int32(Text, Parsed)) {
                return false;
            }
            break;
        }
        case EConsoleVariableType::Float: {
            double Parsed = 0.0;
            if (!FParse::Double(Text, Parsed)) {
                return false;
            }
            break;
        }
        case EConsoleVariableType::String: break;
    }
    return Commit(Text, By);
}

bool FConsoleVariable::SetBool(bool Value, EConsoleSetBy By) {
    return Set(LString(Value ? "true" : "false"), By);
}

bool FConsoleVariable::SetInt(int32 Value, EConsoleSetBy By) {
    return Set(LString::FromInt(Value), By);
}

bool FConsoleVariable::SetFloat(float Value, EConsoleSetBy By) {
    if (!std::isfinite(Value)) {
        return false;
    }
    return Set(LString::Printf("%.9g", static_cast<double>(Value)), By);
}

void FConsoleVariable::ResetToDefault() {
    Store(DefaultText);
    SetBy.store(EConsoleSetBy::Constructor);
}

// ---------------------------------------------------------------------------------------------
// FConsoleCommand
// ---------------------------------------------------------------------------------------------

FConsoleCommand::FConsoleCommand(const char* InName, const char* InHelp, FHandler InHandler, uint32 InFlags)
    : Name(InName), Help(InHelp != nullptr ? InHelp : ""), Flags(InFlags), Handler(std::move(InHandler)) {
    bRegistered = FConsoleManager::Get().RegisterCommand(this);
}

FConsoleCommand::~FConsoleCommand() {
    if (bRegistered) {
        FConsoleManager::Get().UnregisterCommand(this);
    }
}

void FConsoleCommand::Run(const TArray<LString>& Args, const FConsoleOutput& Output) const {
    if (Handler) {
        Handler(Args, Output);
    }
}

// ---------------------------------------------------------------------------------------------
// FConsoleManager
// ---------------------------------------------------------------------------------------------

FConsoleManager& FConsoleManager::Get() {
    static FConsoleManager* Instance = new FConsoleManager();
    return *Instance;
}

bool FConsoleManager::RegisterVariable(FConsoleVariable* Variable) {
    const std::string Key = LowerKey(Variable->GetName());
    std::lock_guard<std::mutex> Lock(Mutex);
    if (Key.empty() || Variables.count(Key) != 0 || Commands.count(Key) != 0) {
        ensure(false && "console name already registered");
        return false;
    }
    Variables[Key] = Variable;
    return true;
}

void FConsoleManager::UnregisterVariable(FConsoleVariable* Variable) {
    const std::string Key = LowerKey(Variable->GetName());
    std::lock_guard<std::mutex> Lock(Mutex);
    const auto It = Variables.find(Key);
    if (It != Variables.end() && It->second == Variable) {
        Variables.erase(It);
    }
}

bool FConsoleManager::RegisterCommand(FConsoleCommand* Command) {
    const std::string Key = LowerKey(Command->GetName());
    std::lock_guard<std::mutex> Lock(Mutex);
    if (Key.empty() || Variables.count(Key) != 0 || Commands.count(Key) != 0) {
        ensure(false && "console name already registered");
        return false;
    }
    Commands[Key] = Command;
    return true;
}

void FConsoleManager::UnregisterCommand(FConsoleCommand* Command) {
    const std::string Key = LowerKey(Command->GetName());
    std::lock_guard<std::mutex> Lock(Mutex);
    const auto It = Commands.find(Key);
    if (It != Commands.end() && It->second == Command) {
        Commands.erase(It);
    }
}

FConsoleVariable* FConsoleManager::FindVariable(const char* Name) const {
    std::lock_guard<std::mutex> Lock(Mutex);
    const auto It = Variables.find(LowerKey(Name));
    return It == Variables.end() ? nullptr : It->second;
}

FConsoleCommand* FConsoleManager::FindCommand(const char* Name) const {
    std::lock_guard<std::mutex> Lock(Mutex);
    const auto It = Commands.find(LowerKey(Name));
    return It == Commands.end() ? nullptr : It->second;
}

int32 FConsoleManager::NumVariables() const {
    std::lock_guard<std::mutex> Lock(Mutex);
    return static_cast<int32>(Variables.size());
}

int32 FConsoleManager::NumCommands() const {
    std::lock_guard<std::mutex> Lock(Mutex);
    return static_cast<int32>(Commands.size());
}

TArray<LString> FConsoleManager::Complete(const LString& Prefix, bool bIncludeHidden) const {
    const std::string Lower = LowerKey(*Prefix);
    TArray<LString> Result;
    std::lock_guard<std::mutex> Lock(Mutex);
    for (const auto& Pair : Variables) {
        if (Pair.first.compare(0, Lower.size(), Lower) == 0 &&
            (bIncludeHidden || (Pair.second->GetFlags() & ECVF::Hidden) == 0)) {
            Result.Add(LString(Pair.second->GetName()));
        }
    }
    for (const auto& Pair : Commands) {
        if (Pair.first.compare(0, Lower.size(), Lower) == 0 &&
            (bIncludeHidden || (Pair.second->GetFlags() & ECVF::Hidden) == 0)) {
            Result.Add(LString(Pair.second->GetName()));
        }
    }
    Result.Sort([](const LString& A, const LString& B) { return LowerKey(*A) < LowerKey(*B); });
    return Result;
}

void FConsoleManager::ExecuteList(const LString& Prefix, const FConsoleOutput& Output) const {
    const TArray<LString> Names = Complete(Prefix);
    for (const LString& Name : Names) {
        if (const FConsoleVariable* Variable = FindVariable(*Name)) {
            Emit(Output, Name + " = " + Variable->GetString());
        } else {
            Emit(Output, Name + " (command)");
        }
    }
    Emit(Output, LString::Printf("%d names", Names.Num()));
}

void FConsoleManager::ExecuteHelp(const TArray<LString>& Args, const FConsoleOutput& Output) const {
    if (Args.Num() < 2) {
        Emit(Output, LString("Type a variable name to see its value, 'name value' to set it, 'list [prefix]' to list names."));
        return;
    }
    if (const FConsoleVariable* Variable = FindVariable(*Args[1])) {
        Emit(Output, LString(Variable->GetName()) + ": " + Variable->GetHelp());
    } else if (const FConsoleCommand* Command = FindCommand(*Args[1])) {
        Emit(Output, LString(Command->GetName()) + ": " + Command->GetHelp());
    } else {
        Emit(Output, "No help for '" + Args[1] + "'.");
    }
}

bool FConsoleManager::Execute(const LString& Line, const FConsoleOutput& Output, EConsoleSetBy By) {
    const TArray<LString> Tokens = FParse::Tokenize(Line);
    if (Tokens.IsEmpty()) {
        return false;
    }
    const LString& Name = Tokens[0];

    if (FConsoleVariable* Variable = FindVariable(*Name)) {
        if (Tokens.Num() == 1) {
            Emit(Output, LString(Variable->GetName()) + " = " + Variable->GetString() + " (default " +
                             Variable->GetDefaultString() + ")");
        } else if (Tokens[1] == "?") {
            Emit(Output, LString(Variable->GetName()) + ": " + Variable->GetHelp());
        } else {
            LString Value = Tokens[1];
            for (int32 Index = 2; Index < Tokens.Num(); ++Index) {
                Value += " " + Tokens[Index];
            }
            if (Variable->Set(Value, By)) {
                Emit(Output, LString(Variable->GetName()) + " = " + Variable->GetString());
            } else if ((Variable->GetFlags() & ECVF::ReadOnly) != 0) {
                Emit(Output, LString(Variable->GetName()) + " is read-only.");
            } else {
                Emit(Output, "Cannot set " + LString(Variable->GetName()) + " to '" + Value + "'.");
            }
        }
        return true;
    }
    if (const FConsoleCommand* Command = FindCommand(*Name)) {
        TArray<LString> Args;
        for (int32 Index = 1; Index < Tokens.Num(); ++Index) {
            Args.Add(Tokens[Index]);
        }
        Command->Run(Args, Output);
        return true;
    }
    if (Name.Equals("list", ESearchCase::IgnoreCase)) {
        ExecuteList(Tokens.Num() > 1 ? Tokens[1] : LString(), Output);
        return true;
    }
    if (Name.Equals("help", ESearchCase::IgnoreCase)) {
        ExecuteHelp(Tokens, Output);
        return true;
    }
    Emit(Output, "Unknown command '" + Name + "'.");
    return false;
}

int32 FConsoleManager::ApplyConfigSection(const FConfigFile& Config, const LString& Section, EConsoleSetBy By) {
    int32 Applied = 0;
    for (const LString& Key : Config.GetKeys(Section)) {
        FConsoleVariable* Variable = FindVariable(*Key);
        LString Value;
        if (Variable != nullptr && Config.GetString(Section, Key, Value) && Variable->Set(Value, By)) {
            ++Applied;
        }
    }
    return Applied;
}
