#pragma once

#include "Containers/LString.h"
#include "CoreTypes.h"

/**
 * Interned, case-insensitive name. Equal names share one table entry, so copy,
 * compare and hash are just an int32. The spelling of the first registration is kept
 * for display. Default-constructed, empty and "None" all mean the same "None" name.
 * Thread-safe. Entries are never freed (names live for the whole process).
 */
class LName {
public:
    LName() = default;
    explicit LName(const char* Str);
    explicit LName(const LString& Str) : LName(*Str) {}

    /** Display spelling (as first registered). */
    LString ToString() const;

    /** Stable pointer to the display spelling; valid for the whole process. */
    const char* GetPlainCString() const;

    bool IsNone() const { return Index == 0; }
    int32 GetComparisonIndex() const { return Index; }

    /** Alphabetical order (case-insensitive), unlike operator< which is not provided. */
    bool LexicalLess(const LName& Other) const;

    friend bool operator==(LName A, LName B) { return A.Index == B.Index; }
    friend bool operator!=(LName A, LName B) { return A.Index != B.Index; }

    /** Number of distinct names registered so far (includes "None"). */
    static int32 GetNumNames();

private:
    int32 Index = 0;
};

inline uint32 GetTypeHash(LName Name) {
    return GetTypeHash(Name.GetComparisonIndex());
}
