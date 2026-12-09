#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "Assert.h"
#include "Containers/Array.h"
#include "Containers/LString.h"
#include "CoreTypes.h"
#include "Name.h"
#include "Objects/Object.h"

/** One named value of an enum. */
struct FEnumEntry {
    LName Name;
    int64 Value = 0;
    /** Optional text for the editor. Empty means "use Name". */
    LString DisplayName;
};

/**
 * Runtime description of a C++ enum: ordered entries with names and values.
 * A flags enum (bIsFlags) treats values as bit masks: "A|B" text, and no negative values.
 * Entry names are unique (case-insensitive, like all LName). Values may repeat in a normal enum;
 * lookups by value return the first entry. Build it once, then only read it.
 */
class LEnum final : public LObject {
public:
    explicit LEnum(LName InName, bool bInIsFlags = false) : bFlags(bInIsFlags) { SetObjectName(InName); }

    bool IsFlags() const { return bFlags; }

    /** False when the name is None or already used, or a flags enum gets a negative value. */
    bool AddEntry(LName Name, int64 Value, const LString& DisplayName = LString());

    int32 NumEntries() const { return static_cast<int32>(Entries.size()); }
    bool IsValidIndex(int32 Index) const { return Index >= 0 && Index < NumEntries(); }
    const FEnumEntry& GetEntry(int32 Index) const {
        check(IsValidIndex(Index));
        return Entries[static_cast<std::size_t>(Index)];
    }

    /** INDEX_NONE when not found. */
    int32 GetIndexByName(LName Name) const;
    /** First entry with this value, or INDEX_NONE. */
    int32 GetIndexByValue(int64 Value) const;
    bool TryGetValueByName(LName Name, int64& OutValue) const;
    /** Name of the first entry with this value; None when there is no such entry. */
    LName GetNameByValue(int64 Value) const;
    /** DisplayName when set, else the entry name. Empty string for a bad index. */
    LString GetDisplayNameByIndex(int32 Index) const;

    /** Normal enum: the value is one of the entries. Flags enum: only known bits are set. */
    bool IsValidValue(int64 Value) const;

    /**
     * Normal enum: entry name, or the number for an unknown value.
     * Flags enum: "A|B" built from the entries; 0 gives the entry with value 0 (or "0");
     * unknown bits make the whole result the plain number.
     */
    LString ValueToString(int64 Value) const;

    /**
     * Parses an entry name, "A|B" (flags only) or a number that is valid for this enum.
     * Spaces around names are ignored. Returns false and leaves OutValue alone on failure.
     */
    bool TryParseValue(const LString& Text, int64& OutValue) const;

private:
    bool bFlags;
    uint64 FlagsMask = 0;
    std::vector<FEnumEntry> Entries;
    std::unordered_map<int32, int32> NameToIndex;
};
