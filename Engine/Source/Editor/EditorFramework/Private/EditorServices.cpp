#include "EditorServices.h"
#include "Console/ConsoleManager.h"
#include "Files/PlatformFile.h"
#include "Reflection/Property.h"
#include "Serialization/ObjectArchive.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <set>

namespace LSG::Editor {
namespace {
FLogSink PreviousSink = nullptr;
std::string Lower(std::string Text) {
    for (auto& C : Text) C = static_cast<char>(std::tolower(static_cast<unsigned char>(C)));
    return Text;
}
void Receive(const FLogCategory& Category, ELogVerbosity Level, const char* Message) {
    FEditorLog::Get().Add(Category.Name, Level, Message);
    if (PreviousSink) PreviousSink(Category, Level, Message);
}
bool ReadConfig(const std::string& Path, FConfigFile& Config) {
    const auto Size = FPlatformFile::FileSize(Path.c_str());
    if (Size < 0 || Size > 256 * 1024) return false;
    LString Text;
    return FPlatformFile::ReadFileToString(Path.c_str(), Text) && Config.ApplyText(Text) == 0;
}
bool WriteConfig(const std::string& Path, const FConfigFile& Config) {
    return !Path.empty() && FPlatformFile::WriteStringToFile(Path.c_str(), Config.ToText());
}
}
FEditorLog& FEditorLog::Get() {
    // Process lifetime: log producers can outlive any editor window or toolkit.
    static auto* Instance = new FEditorLog;
    static const bool Installed = [] { PreviousSink = SetLogSink(Receive); return true; }();
    (void)Installed;
    return *Instance;
}
void FEditorLog::Add(std::string Category, ELogVerbosity Level, std::string Message) {
    std::lock_guard Lock(Mutex);
    Lines.push_back({++Sequence, Category.substr(0, 128), Message.substr(0, 4096), Level});
    while (Lines.size() > 1000) Lines.pop_front();
}
std::vector<FEditorLogLine> FEditorLog::Filter(const std::string& Search, const std::string& Category, ELogVerbosity Maximum) const {
    std::lock_guard Lock(Mutex); std::vector<FEditorLogLine> Result;
    const auto Needle = Lower(Search);
    for (const auto& Line : Lines) if (Line.Level <= Maximum && (Category.empty() || Category == Line.Category) &&
        (Needle.empty() || Lower(Line.Message + " " + Line.Category).find(Needle) != std::string::npos)) Result.push_back(Line);
    return Result;
}
std::vector<std::string> FEditorLog::Categories() const {
    std::lock_guard Lock(Mutex); std::set<std::string> Names;
    for (const auto& Line : Lines) Names.insert(Line.Category);
    return {Names.begin(), Names.end()};
}
uint64 FEditorLog::GetRevision() const { std::lock_guard Lock(Mutex); return Sequence; }
bool FEditorConsole::Execute(const std::string& Input) {
    auto Line = LSG::ReflectionText::Trim(Input);
    if (Line.empty() || Line.size() > 4096) return false;
    if (History.empty() || History.back() != Line) History.push_back(Line);
    if (History.size() > 100) History.erase(History.begin());
    Cursor = History.size(); Pending.clear();
    FEditorLog::Get().Add("Cmd", ELogVerbosity::Display, "> " + Line);
    return FConsoleManager::Get().Execute(Line.c_str(), [](const LString& Text) {
        FEditorLog::Get().Add("Cmd", ELogVerbosity::Display, *Text);
    });
}
std::vector<std::string> FEditorConsole::Complete(const std::string& Prefix) const {
    std::vector<std::string> Result;
    for (const auto& Name : FConsoleManager::Get().Complete(Prefix.c_str())) {
        Result.emplace_back(*Name); if (Result.size() == 32) break;
    }
    return Result;
}
std::string FEditorConsole::Navigate(int Direction, const std::string& Draft) {
    if (Cursor == History.size()) Pending = Draft;
    if (Direction < 0 && Cursor) --Cursor;
    if (Direction > 0 && Cursor < History.size()) ++Cursor;
    return Cursor < History.size() ? History[Cursor] : Pending;
}
bool FEditorConsole::Save(const std::string& Path) const {
    FConfigFile Config; for (const auto& Line : History) Config.AddToArray("Console", "History", Line.c_str());
    return WriteConfig(Path, Config);
}
bool FEditorConsole::Load(const std::string& Path) {
    FConfigFile Config; if (!ReadConfig(Path, Config)) return false;
    const auto Values = Config.GetArray("Console", "History"); if (Values.Num() > 100) return false;
    std::vector<std::string> Parsed;
    for (const auto& V : Values) { if (V.Len() > 4096) return false; Parsed.emplace_back(*V); }
    History = std::move(Parsed); Cursor = History.size(); return true;
}
bool FEditorSettings::Register(FEditorSetting Setting) {
    if (Setting.Id.empty() || Settings.contains(Setting.Id) || !Setting.Validate || !Setting.Validate(Setting.Default)) return false;
    Setting.Value = Setting.Default; Settings.emplace(Setting.Id, std::move(Setting)); return true;
}
bool FEditorSettings::Set(const std::string& Id, const std::string& Value) {
    const auto It = Settings.find(Id);
    if (It == Settings.end() || Value.size() > 4096 || Value.find_first_of("\r\n") != std::string::npos || !It->second.Validate(Value)) return false;
    It->second.Value = Value; return true;
}
std::string FEditorSettings::Get(const std::string& Id) const {
    const auto It = Settings.find(Id); return It == Settings.end() ? std::string() : It->second.Value;
}
bool FEditorSettings::Save(const std::string& Path, ESettingScope Scope) const {
    FConfigFile Config; Config.SetString("Format", "Version", "1");
    for (const auto& [Id, S] : Settings) if (S.Scope == Scope) Config.SetString("Settings", Id.c_str(), S.Value.c_str());
    return WriteConfig(Path, Config);
}
bool FEditorSettings::Load(const std::string& Path, ESettingScope Scope) {
    FConfigFile Config; int32 Version = 0;
    if (!ReadConfig(Path, Config) || !Config.GetInt("Format", "Version", Version) || Version != 1) return false;
    auto Parsed = *this;
    for (const auto& Key : Config.GetKeys("Settings")) {
        const auto It = Settings.find(*Key); LString Value;
        if (It == Settings.end()) continue; // extensions may be temporarily absent
        if (It->second.Scope != Scope || !Config.GetString("Settings", Key, Value) || !Parsed.Set(*Key, *Value)) return false;
    }
    Settings = std::move(Parsed.Settings); return true;
}
std::string FormatChord(LSG::Slate::FInputChord Chord) {
    using LSG::Slate::EKey;
    if (Chord.Key == EKey::None) return "None";
    std::string Text = Chord.bControl ? "Ctrl+" : "";
    if (Chord.bShift) Text += "Shift+";
    if (Chord.bAlt) Text += "Alt+";
    if (Chord.Key >= EKey::A && Chord.Key <= EKey::Z) Text += static_cast<char>('A' + static_cast<int>(Chord.Key) - static_cast<int>(EKey::A));
    else {
        const std::map<EKey, std::string> Names{{EKey::F1,"F1"},{EKey::F2,"F2"},{EKey::F5,"F5"},{EKey::F9,"F9"},{EKey::Enter,"Enter"},{EKey::Space,"Space"},{EKey::Delete,"Delete"}};
        const auto It = Names.find(Chord.Key); if (It == Names.end()) return "None"; Text += It->second;
    }
    return Text;
}
bool ParseChord(const std::string& Text, LSG::Slate::FInputChord& Out) {
    using namespace LSG::Slate;
    FInputChord Parsed; std::string Rest = Text;
    if (Rest.starts_with("Ctrl+")) { Parsed.bControl = true; Rest.erase(0,5); }
    if (Rest.starts_with("Shift+")) { Parsed.bShift = true; Rest.erase(0,6); }
    if (Rest.starts_with("Alt+")) { Parsed.bAlt = true; Rest.erase(0,4); }
    if (Rest.size() == 1 && Rest[0] >= 'A' && Rest[0] <= 'Z') Parsed.Key = static_cast<EKey>(static_cast<int>(EKey::A) + Rest[0] - 'A');
    else {
        const std::map<std::string,EKey> Names{{"None",EKey::None},{"F1",EKey::F1},{"F2",EKey::F2},{"F5",EKey::F5},{"F9",EKey::F9},{"Enter",EKey::Enter},{"Space",EKey::Space},{"Delete",EKey::Delete}};
        const auto It = Names.find(Rest); if (It == Names.end()) return false; Parsed.Key = It->second;
    }
    if (FormatChord(Parsed) != Text) return false;
    Out = Parsed; return true;
}
bool SaveShortcuts(const std::string& Path, const LSG::Slate::FUICommandList& Commands) {
    FConfigFile Config; Config.SetString("Format", "Version", "1");
    for (const auto& C : Commands.GetCommands()) Config.SetString("Shortcuts", C.Name.c_str(), FormatChord(C.Chord).c_str());
    return WriteConfig(Path, Config);
}
bool LoadShortcuts(const std::string& Path, LSG::Slate::FUICommandList& Commands) {
    FConfigFile Config; int32 Version = 0;
    if (!ReadConfig(Path, Config) || !Config.GetInt("Format", "Version", Version) || Version != 1) return false;
    auto Parsed = Commands;
    for (const auto& C : Commands.GetCommands()) Parsed.Rebind(C.Name, {});
    for (const auto& C : Commands.GetCommands()) {
        LString Value; auto Chord = C.Chord;
        if (Config.GetString("Shortcuts", C.Name.c_str(), Value) && !ParseChord(*Value, Chord)) return false;
        if (!Parsed.Rebind(C.Name, Chord)) return false;
    }
    Commands = std::move(Parsed); return true;
}
bool FEditorRecovery::Tick(double Delta, double Interval, bool bDirty, const FObjectRegistry& Registry) {
    if (Directory.empty() || !bDirty || !std::isfinite(Delta) || Delta < 0 || !std::isfinite(Interval) || Interval <= 0) return false;
    Elapsed += Delta; if (Elapsed < Interval) return false;
    Elapsed = 0; return Backup(Registry);
}
bool FEditorRecovery::Backup(const FObjectRegistry& Registry) {
    if (Directory.empty()) return false;
    LString Failure;
    const bool bOk = FPlatformFile::WriteStringToFile((Directory + "/Recovery.pending").c_str(), "1") &&
        FBinaryObjectArchive::SaveFile((Directory + "/Autosave.lasset").c_str(), Registry, Failure);
    Error = bOk ? "" : Failure.IsEmpty() ? "Could not save recovery marker" : std::string(*Failure);
    return bOk;
}
bool FEditorRecovery::HasRecovery() const {
    return !Directory.empty() && FPlatformFile::FileExists((Directory + "/Recovery.pending").c_str()) &&
        FPlatformFile::FileExists((Directory + "/Autosave.lasset").c_str());
}
bool FEditorRecovery::Restore(FObjectRegistry& EmptyRegistry) const {
    if (!HasRecovery() || EmptyRegistry.Num()) return false;
    LString Failure; return FBinaryObjectArchive::LoadFile((Directory + "/Autosave.lasset").c_str(), EmptyRegistry, Failure);
}
void FEditorRecovery::Discard() { if (!Directory.empty()) FPlatformFile::RemoveFile((Directory + "/Recovery.pending").c_str()); }
void FEditorRecovery::EndSession() { Discard(); }
} // namespace LSG::Editor
