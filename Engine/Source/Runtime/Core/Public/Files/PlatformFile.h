#pragma once

#include "Containers/Array.h"
#include "Containers/LString.h"
#include "CoreTypes.h"

/** One entry of a directory listing. */
struct FDirectoryEntry {
    LString Name;  ///< file or folder name only, no path
    bool bIsDirectory = false;
    int64 Size = 0;  ///< bytes for files, 0 for folders
};

/**
 * Plain disk access. Paths are native paths (use forward slashes; Android and Linux only for
 * now). Every function reports failure through its return value, never by throwing.
 */
struct FPlatformFile {
    static bool FileExists(const LString& Path);
    static bool DirectoryExists(const LString& Path);

    /** Size in bytes, or -1 when the path is not a readable regular file. */
    static int64 FileSize(const LString& Path);

    /** Reads the whole file. Fails for files of 2 GB or more (TArray uses int32 counts). */
    static bool ReadFile(const LString& Path, TArray<uint8>& OutData);
    static bool ReadFileToString(const LString& Path, LString& OutText);

    /**
     * Writes a new file next to the target, flushes it to disk and renames it over the target,
     * so a crash never leaves a half-written file. Creates missing parent folders.
     */
    static bool WriteFile(const LString& Path, const uint8* Data, int64 Size);
    static bool WriteFile(const LString& Path, const TArray<uint8>& Data);
    static bool WriteStringToFile(const LString& Path, const LString& Text);

    static bool RemoveFile(const LString& Path);
    /** Removes a folder; with bRecursive also its contents. Missing folder counts as failure. */
    static bool RemoveDirectory(const LString& Path, bool bRecursive = false);
    /** Creates the folder and, with bCreateParents, all missing parents. Existing folder is OK. */
    static bool CreateDirectory(const LString& Path, bool bCreateParents = true);
    static bool Rename(const LString& From, const LString& To);

    /** Lists one folder (not recursive), sorted by name. */
    static bool ListDirectory(const LString& Path, TArray<FDirectoryEntry>& OutEntries);

    /** Joins with exactly one '/' between the parts. An empty part is ignored. */
    static LString CombinePaths(const LString& A, const LString& B);

    /** Folder for temporary files of this process (from TMPDIR, or /tmp, or /data/local/tmp). */
    static LString GetTempDirectory();
};
