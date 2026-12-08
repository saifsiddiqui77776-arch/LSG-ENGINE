#include "Config/ConfigFile.h"

#include "Misc/Parse.h"

namespace {

bool SameName(const LString& A, const LString& B) {
    return A.Equals(B, ESearchCase::IgnoreCase);
}

LString Unquote(const LString& Value) {
    if (Value.Len() >= 2 && Value[0] == '"' && Value[Value.Len() - 1] == '"') {
        return Value.Mid(1, Value.Len() - 2);
    }
    return Value;
}

LString Quote(const LString& Value) {
    const bool bNeedsQuotes = !Value.IsEmpty() && (Value[0] == ' ' || Value[0] == '\t' || Value[0] == '"' ||
                                                   Value[Value.Len() - 1] == ' ' || Value[Value.Len() - 1] == '\t' ||
                                                   Value[Value.Len() - 1] == '"');
    return bNeedsQuotes ? LString("\"") + Value + "\"" : Value;
}

}  // namespace

void FConfigFile::Clear() {
    Sections.Empty();
}

FConfigFile::FSection* FConfigFile::FindSection(const LString& Name) {
    for (FSection& Section : Sections) {
        if (SameName(Section.Name, Name)) {
            return &Section;
        }
    }
    return nullptr;
}

const FConfigFile::FSection* FConfigFile::FindSection(const LString& Name) const {
    for (const FSection& Section : Sections) {
        if (SameName(Section.Name, Name)) {
            return &Section;
        }
    }
    return nullptr;
}

FConfigFile::FSection& FConfigFile::FindOrAddSection(const LString& Name) {
    if (FSection* Existing = FindSection(Name)) {
        return *Existing;
    }
    FSection& Added = Sections.Emplace();
    Added.Name = Name;
    return Added;
}

FConfigFile::FEntry* FConfigFile::FindEntry(FSection& Section, const LString& Key) {
    for (FEntry& Entry : Section.Entries) {
        if (SameName(Entry.Key, Key)) {
            return &Entry;
        }
    }
    return nullptr;
}

const FConfigFile::FEntry* FConfigFile::FindEntry(const FSection& Section, const LString& Key) {
    for (const FEntry& Entry : Section.Entries) {
        if (SameName(Entry.Key, Key)) {
            return &Entry;
        }
    }
    return nullptr;
}

const FConfigFile::FEntry* FConfigFile::Find(const LString& Section, const LString& Key) const {
    const FSection* Found = FindSection(Section);
    return Found == nullptr ? nullptr : FindEntry(*Found, Key);
}

int32 FConfigFile::ApplyText(const LString& Text) {
    int32 Skipped = 0;
    FSection* Current = nullptr;
    const TArray<LString> Lines = Text.Split("\n");
    for (int32 LineIndex = 0; LineIndex < Lines.Num(); ++LineIndex) {
        LString Line = Lines[LineIndex];
        if (LineIndex == 0 && Line.StartsWith("\xEF\xBB\xBF")) {
            Line = Line.Mid(3);  // UTF-8 byte order mark
        }
        Line = Line.TrimStartAndEnd();
        if (Line.IsEmpty() || Line[0] == ';' || Line[0] == '#') {
            continue;
        }
        if (Line[0] == '[') {
            if (Line[Line.Len() - 1] != ']') {
                ++Skipped;
                Current = nullptr;
                continue;
            }
            const LString Name = Line.Mid(1, Line.Len() - 2).TrimStartAndEnd();
            if (Name.IsEmpty()) {
                ++Skipped;
                Current = nullptr;
                continue;
            }
            Current = &FindOrAddSection(Name);
            continue;
        }
        const int32 Equals = Line.Find("=");
        if (Current == nullptr || Equals == INDEX_NONE) {
            ++Skipped;
            continue;
        }
        LString Key = Line.Left(Equals).TrimStartAndEnd();
        const LString Value = Unquote(Line.Mid(Equals + 1).TrimStartAndEnd());
        char Op = '=';
        if (!Key.IsEmpty() && (Key[0] == '+' || Key[0] == '.' || Key[0] == '-' || Key[0] == '!')) {
            Op = Key[0];
            Key = Key.Mid(1).TrimStartAndEnd();
        }
        if (Key.IsEmpty()) {
            ++Skipped;
            continue;
        }
        FEntry* Entry = FindEntry(*Current, Key);
        switch (Op) {
            case '=':
                if (Entry == nullptr) {
                    Entry = &Current->Entries.Emplace();
                    Entry->Key = Key;
                }
                Entry->Values.Reset();
                Entry->Values.Add(Value);
                break;
            case '+':
            case '.':
                if (Entry == nullptr) {
                    Entry = &Current->Entries.Emplace();
                    Entry->Key = Key;
                }
                if (Op == '.' || !Entry->Values.Contains(Value)) {
                    Entry->Values.Add(Value);
                }
                break;
            case '-':
                if (Entry != nullptr) {
                    Entry->Values.Remove(Value);
                    if (Entry->Values.IsEmpty()) {
                        Current->Entries.RemoveAt(static_cast<int32>(Entry - Current->Entries.GetData()));
                    }
                }
                break;
            case '!':
                if (Entry != nullptr) {
                    Current->Entries.RemoveAt(static_cast<int32>(Entry - Current->Entries.GetData()));
                }
                break;
            default:
                break;
        }
    }
    return Skipped;
}

LString FConfigFile::ToText() const {
    LString Out;
    for (const FSection& Section : Sections) {
        Out += "[" + Section.Name + "]\n";
        for (const FEntry& Entry : Section.Entries) {
            for (int32 Index = 0; Index < Entry.Values.Num(); ++Index) {
                Out += (Index == 0 ? "" : ".");
                Out += Entry.Key + "=" + Quote(Entry.Values[Index]) + "\n";
            }
        }
        Out += "\n";
    }
    return Out;
}

bool FConfigFile::HasSection(const LString& Section) const {
    return FindSection(Section) != nullptr;
}

bool FConfigFile::HasKey(const LString& Section, const LString& Key) const {
    return Find(Section, Key) != nullptr;
}

TArray<LString> FConfigFile::GetSectionNames() const {
    TArray<LString> Names;
    for (const FSection& Section : Sections) {
        Names.Add(Section.Name);
    }
    return Names;
}

TArray<LString> FConfigFile::GetKeys(const LString& Section) const {
    TArray<LString> Keys;
    if (const FSection* Found = FindSection(Section)) {
        for (const FEntry& Entry : Found->Entries) {
            Keys.Add(Entry.Key);
        }
    }
    return Keys;
}

bool FConfigFile::GetString(const LString& Section, const LString& Key, LString& OutValue) const {
    const FEntry* Entry = Find(Section, Key);
    if (Entry == nullptr || Entry->Values.IsEmpty()) {
        return false;
    }
    OutValue = Entry->Values.Last();
    return true;
}

bool FConfigFile::GetInt(const LString& Section, const LString& Key, int32& OutValue) const {
    LString Text;
    int32 Parsed = 0;
    if (!GetString(Section, Key, Text) || !FParse::Int32(Text, Parsed)) {
        return false;
    }
    OutValue = Parsed;
    return true;
}

bool FConfigFile::GetInt64(const LString& Section, const LString& Key, int64& OutValue) const {
    LString Text;
    int64 Parsed = 0;
    if (!GetString(Section, Key, Text) || !FParse::Int64(Text, Parsed)) {
        return false;
    }
    OutValue = Parsed;
    return true;
}

bool FConfigFile::GetFloat(const LString& Section, const LString& Key, float& OutValue) const {
    double Wide = 0.0;
    if (!GetDouble(Section, Key, Wide)) {
        return false;
    }
    OutValue = static_cast<float>(Wide);
    return true;
}

bool FConfigFile::GetDouble(const LString& Section, const LString& Key, double& OutValue) const {
    LString Text;
    double Parsed = 0.0;
    if (!GetString(Section, Key, Text) || !FParse::Double(Text, Parsed)) {
        return false;
    }
    OutValue = Parsed;
    return true;
}

bool FConfigFile::GetBool(const LString& Section, const LString& Key, bool& OutValue) const {
    LString Text;
    bool Parsed = false;
    if (!GetString(Section, Key, Text) || !FParse::Bool(Text, Parsed)) {
        return false;
    }
    OutValue = Parsed;
    return true;
}

TArray<LString> FConfigFile::GetArray(const LString& Section, const LString& Key) const {
    const FEntry* Entry = Find(Section, Key);
    return Entry == nullptr ? TArray<LString>() : Entry->Values;
}

void FConfigFile::SetString(const LString& Section, const LString& Key, const LString& Value) {
    FSection& Target = FindOrAddSection(Section);
    FEntry* Entry = FindEntry(Target, Key);
    if (Entry == nullptr) {
        Entry = &Target.Entries.Emplace();
        Entry->Key = Key;
    }
    Entry->Values.Reset();
    Entry->Values.Add(Value);
}

void FConfigFile::AddToArray(const LString& Section, const LString& Key, const LString& Value) {
    FSection& Target = FindOrAddSection(Section);
    FEntry* Entry = FindEntry(Target, Key);
    if (Entry == nullptr) {
        Entry = &Target.Entries.Emplace();
        Entry->Key = Key;
    }
    Entry->Values.Add(Value);
}

bool FConfigFile::RemoveKey(const LString& Section, const LString& Key) {
    FSection* Target = FindSection(Section);
    if (Target == nullptr) {
        return false;
    }
    FEntry* Entry = FindEntry(*Target, Key);
    if (Entry == nullptr) {
        return false;
    }
    Target->Entries.RemoveAt(static_cast<int32>(Entry - Target->Entries.GetData()));
    return true;
}

// ---------------------------------------------------------------------------------------------
// FConfigCache
// ---------------------------------------------------------------------------------------------

FConfigCache& FConfigCache::Get() {
    static FConfigCache* Instance = new FConfigCache();
    return *Instance;
}

FConfigFile* FConfigCache::Find(const LString& Name) {
    TSharedPtr<FConfigFile>* Found = Files.Find(MakeKey(Name));
    return Found == nullptr ? nullptr : Found->get();
}

FConfigFile& FConfigCache::FindOrAdd(const LString& Name) {
    if (FConfigFile* Existing = Find(Name)) {
        return *Existing;
    }
    TSharedPtr<FConfigFile>& Added = Files.Add(MakeKey(Name), MakeShared<FConfigFile>());
    return *Added;
}

bool FConfigCache::Remove(const LString& Name) {
    return Files.Remove(MakeKey(Name)) > 0;
}

int32 FConfigCache::LoadLayers(const LString& Name, const TArray<LString>& LayerPaths,
                               const FVirtualFileSystem& FileSystem) {
    FConfigFile& File = FindOrAdd(Name);
    File.Clear();
    int32 Applied = 0;
    for (const LString& Path : LayerPaths) {
        LString Text;
        if (FileSystem.ReadAllText(Path, Text)) {
            File.ApplyText(Text);
            ++Applied;
        }
    }
    return Applied;
}

int32 FConfigCache::LoadStandardLayers(const LString& Name, const FVirtualFileSystem& FileSystem) {
    TArray<LString> Layers;
    Layers.Add("/Engine/Config/Base" + Name + ".ini");
    Layers.Add("/Game/Config/Default" + Name + ".ini");
    Layers.Add("/Saved/Config/" + Name + ".ini");
    return LoadLayers(Name, Layers, FileSystem);
}

bool FConfigCache::Save(const LString& Name, const LString& VirtualPath, FVirtualFileSystem& FileSystem) {
    const FConfigFile* File = Find(Name);
    return File != nullptr && FileSystem.WriteText(VirtualPath, File->ToText());
}
