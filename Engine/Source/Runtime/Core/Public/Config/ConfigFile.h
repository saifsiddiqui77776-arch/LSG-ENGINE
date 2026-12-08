#pragma once

#include "Containers/Array.h"
#include "Containers/LString.h"
#include "Containers/Map.h"
#include "CoreTypes.h"
#include "Files/VirtualFileSystem.h"

/**
 * An INI file in memory: sections, keys, and for every key one or more values.
 *
 * Text format (read by ApplyText, written by ToText):
 *
 *     ; comment        # comment            (whole-line comments only)
 *     [Section]
 *     Key=Value                  sets the key to this single value (replaces all old values)
 *     +Key=Value                 adds the value to the key's array if it is not already there
 *     .Key=Value                 adds the value to the array even if it is already there
 *     -Key=Value                 removes that value from the array
 *     !Key=                      removes the key
 *     Name="  text  "            surrounding double quotes are removed, spaces inside are kept
 *
 * Section and key names ignore case. Spaces around names and values are trimmed. A line before
 * the first section, a line without '=', or a bad section header is skipped and counted.
 * ApplyText can be called many times: later text overrides earlier text, which is how layered
 * files (engine defaults, project defaults, user overrides) are merged.
 *
 * Not thread-safe. Lookups scan linearly, which is fine for a few hundred keys per file.
 */
class FConfigFile {
public:
    void Clear();

    /** Applies the text on top of the current content. Returns the number of skipped lines. */
    int32 ApplyText(const LString& Text);

    /** Text that gives the same content when applied to an empty file. */
    LString ToText() const;

    bool HasSection(const LString& Section) const;
    bool HasKey(const LString& Section, const LString& Key) const;
    int32 NumSections() const { return Sections.Num(); }

    /** Section names in the order they were first seen (original spelling). */
    TArray<LString> GetSectionNames() const;
    /** Key names of a section in the order they were first seen. */
    TArray<LString> GetKeys(const LString& Section) const;

    /** Last value of the key. Returns false when the key is missing. */
    bool GetString(const LString& Section, const LString& Key, LString& OutValue) const;
    /** Like GetString, but also false when the text is not a valid number/boolean. */
    bool GetInt(const LString& Section, const LString& Key, int32& OutValue) const;
    bool GetInt64(const LString& Section, const LString& Key, int64& OutValue) const;
    bool GetFloat(const LString& Section, const LString& Key, float& OutValue) const;
    bool GetDouble(const LString& Section, const LString& Key, double& OutValue) const;
    bool GetBool(const LString& Section, const LString& Key, bool& OutValue) const;
    /** All values of the key (empty when the key is missing). */
    TArray<LString> GetArray(const LString& Section, const LString& Key) const;

    /** Replaces all values of the key with one value. */
    void SetString(const LString& Section, const LString& Key, const LString& Value);
    /** Appends a value (duplicates allowed). */
    void AddToArray(const LString& Section, const LString& Key, const LString& Value);
    /** Removes the key. Returns false when it did not exist. */
    bool RemoveKey(const LString& Section, const LString& Key);

private:
    struct FEntry {
        LString Key;
        TArray<LString> Values;
    };
    struct FSection {
        LString Name;
        TArray<FEntry> Entries;
    };

    FSection* FindSection(const LString& Name);
    const FSection* FindSection(const LString& Name) const;
    FSection& FindOrAddSection(const LString& Name);
    static FEntry* FindEntry(FSection& Section, const LString& Key);
    static const FEntry* FindEntry(const FSection& Section, const LString& Key);
    const FEntry* Find(const LString& Section, const LString& Key) const;

    TArray<FSection> Sections;
};

/**
 * Named config files (such as "Engine", "Game", "Input") loaded from layers in the virtual
 * file system. Game-thread only.
 */
class FConfigCache {
public:
    /** Process-wide instance, created on first use and never destroyed. */
    static FConfigCache& Get();

    /** Existing file or nullptr. Names ignore case. */
    FConfigFile* Find(const LString& Name);
    /** Existing file or a new empty one. */
    FConfigFile& FindOrAdd(const LString& Name);
    bool Remove(const LString& Name);
    int32 NumFiles() const { return Files.Num(); }

    /**
     * Replaces the named file by the merge of the given layers (first = lowest priority).
     * Layers that do not exist are skipped. Returns how many layers were applied.
     */
    int32 LoadLayers(const LString& Name, const TArray<LString>& LayerPaths, const FVirtualFileSystem& FileSystem);

    /**
     * Layers /Engine/Config/Base<Name>.ini, /Game/Config/Default<Name>.ini and
     * /Saved/Config/<Name>.ini.
     */
    int32 LoadStandardLayers(const LString& Name, const FVirtualFileSystem& FileSystem);

    /** Writes ToText() of the file to a virtual path. */
    bool Save(const LString& Name, const LString& VirtualPath, FVirtualFileSystem& FileSystem);

private:
    static LString MakeKey(const LString& Name) { return Name.ToLower(); }

    TMap<LString, TSharedPtr<FConfigFile>> Files;
};
