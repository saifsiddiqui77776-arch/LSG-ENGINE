#include "CommandLine.h"

#include "Misc/Parse.h"

FCommandLine& FCommandLine::Get() {
    static FCommandLine* Instance = new FCommandLine();
    return *Instance;
}

void FCommandLine::Reset() {
    Options.Reset();
    Positional.Reset();
}

void FCommandLine::Parse(int Argc, const char* const* Argv) {
    TArray<LString> Arguments;
    for (int Index = 1; Index < Argc; ++Index) {
        if (Argv != nullptr && Argv[Index] != nullptr) {
            Arguments.Add(LString(Argv[Index]));
        }
    }
    Parse(Arguments);
}

void FCommandLine::Parse(const LString& CommandLine) {
    Parse(FParse::Tokenize(CommandLine));
}

void FCommandLine::Parse(const TArray<LString>& Arguments) {
    Reset();
    for (const LString& Argument : Arguments) {
        int32 Dashes = 0;
        while (Dashes < 2 && Dashes < Argument.Len() && Argument[Dashes] == '-') {
            ++Dashes;
        }
        const bool bOption = Dashes > 0 && Argument.Len() > Dashes && !(Argument[Dashes] >= '0' && Argument[Dashes] <= '9') &&
                             Argument[Dashes] != '=';
        if (!bOption) {
            Positional.Add(Argument);
            continue;
        }
        const LString Body = Argument.Mid(Dashes);
        const int32 Equals = Body.Find("=");
        FOption Option;
        if (Equals == INDEX_NONE) {
            Option.Name = Body;
        } else {
            Option.Name = Body.Left(Equals);
            Option.Value = Body.Mid(Equals + 1);
            Option.bHasValue = true;
        }
        Options.Add(Option);
    }
}

const FCommandLine::FOption* FCommandLine::FindLast(const char* Name) const {
    const LString Wanted(Name);
    for (int32 Index = Options.Num() - 1; Index >= 0; --Index) {
        if (Options[Index].Name.Equals(Wanted, ESearchCase::IgnoreCase)) {
            return &Options[Index];
        }
    }
    return nullptr;
}

bool FCommandLine::HasFlag(const char* Name) const {
    return FindLast(Name) != nullptr;
}

bool FCommandLine::GetValue(const char* Name, LString& OutValue) const {
    const FOption* Option = FindLast(Name);
    if (Option == nullptr || !Option->bHasValue) {
        return false;
    }
    OutValue = Option->Value;
    return true;
}

bool FCommandLine::GetInt(const char* Name, int32& OutValue) const {
    LString Text;
    int32 Parsed = 0;
    if (!GetValue(Name, Text) || !FParse::Int32(Text, Parsed)) {
        return false;
    }
    OutValue = Parsed;
    return true;
}

bool FCommandLine::GetFloat(const char* Name, float& OutValue) const {
    LString Text;
    double Parsed = 0.0;
    if (!GetValue(Name, Text) || !FParse::Double(Text, Parsed)) {
        return false;
    }
    OutValue = static_cast<float>(Parsed);
    return true;
}

bool FCommandLine::GetBool(const char* Name, bool& OutValue) const {
    const FOption* Option = FindLast(Name);
    if (Option == nullptr) {
        return false;
    }
    if (!Option->bHasValue) {
        OutValue = true;
        return true;
    }
    return FParse::Bool(Option->Value, OutValue);
}

int32 FCommandLine::ApplyToConsole(FConsoleManager& Console, const FConsoleOutput& Output) const {
    int32 Count = 0;
    for (const FOption& Option : Options) {
        if (!Option.bHasValue) {
            continue;
        }
        if (Option.Name.Equals("CVars", ESearchCase::IgnoreCase)) {
            for (const LString& Pair : Option.Value.Split(",")) {
                const int32 Equals = Pair.Find("=");
                if (Equals == INDEX_NONE) {
                    continue;
                }
                const LString Name = Pair.Left(Equals).TrimStartAndEnd();
                const LString Value = Pair.Mid(Equals + 1).TrimStartAndEnd();
                FConsoleVariable* Variable = Console.FindVariable(*Name);
                if (Variable != nullptr && Variable->Set(Value, EConsoleSetBy::CommandLine)) {
                    ++Count;
                } else if (Output) {
                    Output("-CVars: cannot set '" + Name + "' to '" + Value + "'.");
                }
            }
        } else if (Option.Name.Equals("ExecCmds", ESearchCase::IgnoreCase)) {
            for (const LString& Line : Option.Value.Split(";")) {
                const LString Trimmed = Line.TrimStartAndEnd();
                if (!Trimmed.IsEmpty() && Console.Execute(Trimmed, Output, EConsoleSetBy::CommandLine)) {
                    ++Count;
                }
            }
        }
    }
    return Count;
}
