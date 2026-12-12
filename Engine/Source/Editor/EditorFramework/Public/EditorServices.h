#pragma once

#include "Commands.h"
#include "Config/ConfigFile.h"
#include "Logging.h"
#include "Objects/Object.h"
#include <deque>
#include <map>
#include <mutex>

namespace LSG::Editor {
struct FEditorLogLine {
    uint64 Sequence = 0;
    std::string Category, Message;
    ELogVerbosity Level = ELogVerbosity::Log;
};
/** Bounded process log, receiving worker-thread lines without touching widgets. */
class FEditorLog {
public:
    static FEditorLog& Get();
    void Add(std::string Category, ELogVerbosity Level, std::string Message);
    std::vector<FEditorLogLine> Filter(const std::string& Search = {}, const std::string& Category = {},
                                      ELogVerbosity Maximum = ELogVerbosity::Verbose) const;
    std::vector<std::string> Categories() const;
    uint64 GetRevision() const;
private:
    mutable std::mutex Mutex;
    std::deque<FEditorLogLine> Lines;
    uint64 Sequence = 0;
};
/** Console execution uses the existing Core command/variable registry. */
class FEditorConsole {
public:
    bool Execute(const std::string& Line);
    std::vector<std::string> Complete(const std::string& Prefix) const;
    std::string Navigate(int Direction, const std::string& Draft);
    const std::vector<std::string>& GetHistory() const { return History; }
    bool Save(const std::string& Path) const;
    bool Load(const std::string& Path);
private:
    std::vector<std::string> History;
    std::size_t Cursor = 0;
    std::string Pending;
};
enum class ESettingScope { Editor, Project };
struct FEditorSetting {
    std::string Id, Label, Category, Default, Value;
    ESettingScope Scope = ESettingScope::Editor;
    std::function<bool(const std::string&)> Validate;
};
/** Extensible validated settings; editor preferences and project settings persist separately. */
class FEditorSettings {
public:
    bool Register(FEditorSetting Setting);
    bool Set(const std::string& Id, const std::string& Value);
    std::string Get(const std::string& Id) const;
    const std::map<std::string, FEditorSetting>& GetAll() const { return Settings; }
    bool Save(const std::string& Path, ESettingScope Scope) const;
    bool Load(const std::string& Path, ESettingScope Scope);
private:
    std::map<std::string, FEditorSetting> Settings;
};
std::string FormatChord(LSG::Slate::FInputChord Chord);
bool ParseChord(const std::string& Text, LSG::Slate::FInputChord& Out);
bool SaveShortcuts(const std::string& Path, const LSG::Slate::FUICommandList& Commands);
bool LoadShortcuts(const std::string& Path, LSG::Slate::FUICommandList& Commands);

/** Atomic full-registry autosave. Recovery loads into an empty destination, preserving the
 * previous backup on failure. A separate marker distinguishes unsaved crash recovery. */
class FEditorRecovery {
public:
    void SetDirectory(std::string Path) { Directory = std::move(Path); Elapsed = 0; }
    bool Tick(double Delta, double Interval, bool bDirty, const FObjectRegistry& Registry);
    bool Backup(const FObjectRegistry& Registry);
    bool HasRecovery() const;
    bool Restore(FObjectRegistry& EmptyRegistry) const;
    void Discard();
    void EndSession();
    const std::string& GetError() const { return Error; }
private:
    std::string Directory, Error;
    double Elapsed = 0;
};
} // namespace LSG::Editor
