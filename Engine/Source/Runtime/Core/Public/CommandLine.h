#pragma once

#include "Console/ConsoleManager.h"
#include "Containers/Array.h"
#include "Containers/LString.h"
#include "CoreTypes.h"

/**
 * Parsed process arguments.
 *
 *     -Flag               a flag without value
 *     -Name=Value         an option with a value ("--Name=Value" works too)
 *     -Name="a b c"       quoted value with spaces
 *     anything else       a positional argument ("-5" is positional, a dash plus a digit is not an option)
 *
 * Option names ignore case. When an option appears several times, GetValue returns the last one.
 *
 * Two options have a meaning for the console (see ApplyToConsole):
 *     -CVars=Name=Value,Name2=Value2     sets console variables (values must not contain commas)
 *     -ExecCmds="cmd1; cmd2"             runs console lines in order
 *
 * Not thread-safe while parsing; reading from many threads is fine after that.
 */
class FCommandLine {
public:
    /** Process-wide instance, created on first use and never destroyed. */
    static FCommandLine& Get();

    /** Parses argv. argv[0] (the program name) is skipped. Replaces earlier content. */
    void Parse(int Argc, const char* const* Argv);
    /** Parses one line of text with the quoting rules of FParse::Tokenize. Replaces earlier content. */
    void Parse(const LString& CommandLine);
    /** Parses already split arguments (no program name). Replaces earlier content. */
    void Parse(const TArray<LString>& Arguments);

    void Reset();

    /** True when -Name or -Name=Value was given. */
    bool HasFlag(const char* Name) const;
    bool GetValue(const char* Name, LString& OutValue) const;
    bool GetInt(const char* Name, int32& OutValue) const;
    bool GetFloat(const char* Name, float& OutValue) const;
    /** -Name alone gives true; -Name=Value uses FParse::Bool. Returns false when absent or invalid. */
    bool GetBool(const char* Name, bool& OutValue) const;

    const TArray<LString>& GetPositional() const { return Positional; }
    int32 NumOptions() const { return Options.Num(); }

    /**
     * Applies -CVars and -ExecCmds to the console, with the "command line" source so config files
     * cannot override them. Returns how many variables were set plus how many lines were run.
     */
    int32 ApplyToConsole(FConsoleManager& Console, const FConsoleOutput& Output = nullptr) const;

private:
    struct FOption {
        LString Name;
        LString Value;
        bool bHasValue = false;
    };

    const FOption* FindLast(const char* Name) const;

    TArray<FOption> Options;
    TArray<LString> Positional;
};
