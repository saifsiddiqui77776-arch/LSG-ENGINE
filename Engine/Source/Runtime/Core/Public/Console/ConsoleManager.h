#pragma once

#include <atomic>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <type_traits>

#include "Config/ConfigFile.h"
#include "Containers/Array.h"
#include "Containers/LString.h"
#include "CoreTypes.h"

enum class EConsoleVariableType : uint8 { Bool, Int, Float, String };

/**
 * Who changed a console variable. A change is only accepted when its source is at least as
 * strong as the one that made the last change, so for example a value from the command line is
 * not overwritten by a later config file. Weakest first.
 */
enum class EConsoleSetBy : uint8 {
    Constructor,     ///< the default value
    ProjectSetting,  ///< project/engine config files
    DeviceProfile,   ///< per-device overrides
    ConfigFile,      ///< user config files such as ConsoleVariables.ini
    CommandLine,     ///< -CVars=... and -ExecCmds=...
    Code,            ///< C++ or Blueprint calls
    Console          ///< typed into the console
};

namespace ECVF {
constexpr uint32 Default = 0;
/** Only the constructor may set it. */
constexpr uint32 ReadOnly = 1u << 0;
/** Not listed by "list" and name completion. */
constexpr uint32 Hidden = 1u << 1;
}  // namespace ECVF

/**
 * A named setting that can be read from any thread without locking (bool, int and float) and
 * changed from code, config files, the command line and the console. Defining one registers it
 * in FConsoleManager for its whole lifetime:
 *
 *     static TConsoleVariable<int32> CVarMaxFps("t.MaxFPS", 60, "Frame rate cap, 0 = unlimited");
 *     const int32 Cap = CVarMaxFps;
 *
 * Names ignore case. If a name is already registered, the new object works as a plain value but
 * is not found by the console (and ensure() fails).
 */
class FConsoleVariable {
public:
    FConsoleVariable(const char* InName, EConsoleVariableType InType, const LString& DefaultValue, const char* InHelp,
                     uint32 InFlags = ECVF::Default);
    // Not virtual on purpose: nothing deletes through a base pointer, and a class without virtual
    // functions has no vtable/typeinfo, so code built with RTTI (tests, tools) links against this
    // library, which is built with -fno-rtti.
    ~FConsoleVariable();

    FConsoleVariable(const FConsoleVariable&) = delete;
    FConsoleVariable& operator=(const FConsoleVariable&) = delete;

    const char* GetName() const { return Name; }
    const char* GetHelp() const { return Help; }
    EConsoleVariableType GetType() const { return Type; }
    uint32 GetFlags() const { return Flags; }
    EConsoleSetBy GetSetBy() const { return SetBy.load(); }
    bool IsRegistered() const { return bRegistered; }

    bool GetBool() const;
    int32 GetInt() const;
    float GetFloat() const;
    LString GetString() const;
    LString GetDefaultString() const { return DefaultText; }

    /** Parses the text for this variable's type. Returns false (value unchanged) when the text is
     *  invalid, the variable is read-only, or a stronger source set it before. */
    bool Set(const LString& Text, EConsoleSetBy By = EConsoleSetBy::Code);
    bool SetBool(bool Value, EConsoleSetBy By = EConsoleSetBy::Code);
    bool SetInt(int32 Value, EConsoleSetBy By = EConsoleSetBy::Code);
    bool SetFloat(float Value, EConsoleSetBy By = EConsoleSetBy::Code);

    /** Puts the default back and forgets who changed it (ignores read-only and set-by rules). */
    void ResetToDefault();

    /** Called on the changing thread after every accepted change. Set before sharing the variable. */
    void SetOnChanged(std::function<void(FConsoleVariable&)> Callback) { OnChanged = std::move(Callback); }

private:
    bool CanSet(EConsoleSetBy By) const;
    void Store(const LString& Text);  // Text is already validated
    bool Commit(const LString& CanonicalText, EConsoleSetBy By);

    const char* Name;
    const char* Help;
    EConsoleVariableType Type;
    uint32 Flags;
    LString DefaultText;
    bool bRegistered = false;

    std::atomic<int64> IntValue{0};
    std::atomic<double> FloatValue{0.0};
    mutable std::mutex StringMutex;
    LString StringValue;
    std::atomic<EConsoleSetBy> SetBy{EConsoleSetBy::Constructor};
    std::function<void(FConsoleVariable&)> OnChanged;
};

/** Typed front end for FConsoleVariable. T is bool, int32, float or LString. */
template <typename T>
class TConsoleVariable : public FConsoleVariable {
public:
    TConsoleVariable(const char* InName, T DefaultValue, const char* InHelp, uint32 InFlags = ECVF::Default)
        : FConsoleVariable(InName, TypeOf(), ToText(DefaultValue), InHelp, InFlags) {}

    T Get() const {
        if constexpr (std::is_same_v<T, bool>) {
            return GetBool();
        } else if constexpr (std::is_same_v<T, int32>) {
            return GetInt();
        } else if constexpr (std::is_same_v<T, float>) {
            return GetFloat();
        } else {
            return GetString();
        }
    }
    operator T() const { return Get(); }

    bool SetValue(T Value, EConsoleSetBy By = EConsoleSetBy::Code) { return Set(ToText(Value), By); }

private:
    static constexpr EConsoleVariableType TypeOf() {
        if constexpr (std::is_same_v<T, bool>) {
            return EConsoleVariableType::Bool;
        } else if constexpr (std::is_same_v<T, int32>) {
            return EConsoleVariableType::Int;
        } else if constexpr (std::is_same_v<T, float>) {
            return EConsoleVariableType::Float;
        } else {
            static_assert(std::is_same_v<T, LString>, "TConsoleVariable supports bool, int32, float and LString");
            return EConsoleVariableType::String;
        }
    }
    static LString ToText(const T& Value) {
        if constexpr (std::is_same_v<T, bool>) {
            return LString(Value ? "true" : "false");
        } else if constexpr (std::is_same_v<T, int32>) {
            return LString::FromInt(Value);
        } else if constexpr (std::is_same_v<T, float>) {
            return LString::Printf("%.9g", static_cast<double>(Value));
        } else {
            return Value;
        }
    }
};

/** Where console commands write their results. */
using FConsoleOutput = std::function<void(const LString&)>;

/** A named action. Registers itself like a variable. Arguments are the tokens after the name. */
class FConsoleCommand {
public:
    using FHandler = std::function<void(const TArray<LString>& Args, const FConsoleOutput& Output)>;

    FConsoleCommand(const char* InName, const char* InHelp, FHandler InHandler, uint32 InFlags = ECVF::Default);
    ~FConsoleCommand();

    FConsoleCommand(const FConsoleCommand&) = delete;
    FConsoleCommand& operator=(const FConsoleCommand&) = delete;

    const char* GetName() const { return Name; }
    const char* GetHelp() const { return Help; }
    uint32 GetFlags() const { return Flags; }
    bool IsRegistered() const { return bRegistered; }
    void Run(const TArray<LString>& Args, const FConsoleOutput& Output) const;

private:
    const char* Name;
    const char* Help;
    uint32 Flags;
    FHandler Handler;
    bool bRegistered = false;
};

/**
 * Registry of console variables and commands, and the parser that runs a typed line. Thread-safe.
 * The instance is never destroyed, so variables defined as globals may unregister at exit.
 *
 * Execute() understands:
 *   name            shows the current value of a variable
 *   name value      sets a variable
 *   name ?          shows the help text
 *   command args    runs a command
 *   list [prefix]   lists variable and command names
 *   help [name]     shows help for a name
 * Tokens may be quoted with double quotes. Names ignore case.
 */
class FConsoleManager {
public:
    static FConsoleManager& Get();

    FConsoleVariable* FindVariable(const char* Name) const;
    FConsoleCommand* FindCommand(const char* Name) const;
    int32 NumVariables() const;
    int32 NumCommands() const;

    /** Names (original spelling) that start with Prefix, ignoring case, sorted. Hidden ones are
     *  left out unless bIncludeHidden is set. For auto-complete in the Output Log. */
    TArray<LString> Complete(const LString& Prefix, bool bIncludeHidden = false) const;

    /** Runs one line. Returns true when the name is known (even if setting the value failed).
     *  Output may be empty. */
    bool Execute(const LString& Line, const FConsoleOutput& Output = nullptr,
                 EConsoleSetBy By = EConsoleSetBy::Console);

    /** Sets every key of the section that matches a variable. Returns how many were applied. */
    int32 ApplyConfigSection(const FConfigFile& Config, const LString& Section,
                             EConsoleSetBy By = EConsoleSetBy::ConfigFile);

private:
    friend class FConsoleVariable;
    friend class FConsoleCommand;

    bool RegisterVariable(FConsoleVariable* Variable);
    void UnregisterVariable(FConsoleVariable* Variable);
    bool RegisterCommand(FConsoleCommand* Command);
    void UnregisterCommand(FConsoleCommand* Command);

    void ExecuteList(const LString& Prefix, const FConsoleOutput& Output) const;
    void ExecuteHelp(const TArray<LString>& Args, const FConsoleOutput& Output) const;

    mutable std::mutex Mutex;
    std::map<std::string, FConsoleVariable*> Variables;  // key: lower-case name
    std::map<std::string, FConsoleCommand*> Commands;
};
