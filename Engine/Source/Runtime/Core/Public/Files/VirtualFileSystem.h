#pragma once

#include <mutex>
#include <shared_mutex>
#include <vector>

#include "Containers/Array.h"
#include "Containers/LString.h"
#include "Containers/Map.h"
#include "CoreTypes.h"
#include "Templates/SmartPointers.h"

/**
 * Helpers for virtual paths. A virtual path is case-sensitive, uses '/', and starts with '/'
 * (for example "/Game/Maps/Start.lmap"). "." and ".." parts are resolved; a path that tries to
 * climb above the root is rejected, so a mounted folder can never be escaped with "..".
 */
struct FVfsPath {
    /** Cleans a path. Returns false for an empty path or one that climbs above the root. */
    static bool Normalize(const LString& In, LString& Out);
    /** Joins two parts with one '/'; Normalize the result if the parts are not clean. */
    static LString Join(const LString& A, const LString& B);
    /** "/a/b/c.txt" -> "/a/b". The parent of "/a" and of "/" is "/". */
    static LString GetParent(const LString& NormalizedPath);
    /** "/a/b/c.txt" -> "c.txt". */
    static LString GetFileName(const LString& NormalizedPath);
    /** "/a/b/c.tar.gz" -> "gz", no dot; empty when there is none. */
    static LString GetExtension(const LString& NormalizedPath);
    /** True when Path equals Root or lies below it. Both must be normalized. */
    static bool IsUnder(const LString& Path, const LString& Root);
};

/** One entry of a virtual directory listing. */
struct FVfsEntry {
    LString Name;
    bool bIsDirectory = false;
    int64 Size = 0;
};

/** Sequential/seekable read access to one file. Not thread-safe; use one reader per thread. */
class IFileReader {
public:
    virtual ~IFileReader() = default;
    virtual int64 Size() const = 0;
    virtual int64 Tell() const = 0;
    /** Moves to an absolute offset in [0, Size()]. Returns false (position unchanged) otherwise. */
    virtual bool Seek(int64 Position) = 0;
    /** Reads up to Count bytes at the current position; returns how many were read. */
    virtual int64 Read(void* Destination, int64 Count) = 0;
};

/**
 * A source of files that can be mounted at a virtual folder. All paths given to a provider are
 * relative to its mount point, normalized and start with '/' ("/" is the mount root itself).
 * Providers must be thread-safe. Later phases add providers for pak files and Android assets.
 */
class IMountProvider {
public:
    virtual ~IMountProvider() = default;

    virtual bool Exists(const LString& RelPath) const = 0;
    virtual bool IsDirectory(const LString& RelPath) const = 0;
    /** Size in bytes of a file, -1 when it is missing or a folder. */
    virtual int64 GetSize(const LString& RelPath) const = 0;
    virtual TUniquePtr<IFileReader> OpenRead(const LString& RelPath) const = 0;
    virtual bool ReadAll(const LString& RelPath, TArray<uint8>& OutData) const = 0;
    virtual bool List(const LString& RelPath, TArray<FVfsEntry>& OutEntries) const = 0;

    virtual bool IsWritable() const { return false; }
    virtual bool Write(const LString& RelPath, const uint8* Data, int64 Size) {
        (void)RelPath;
        (void)Data;
        (void)Size;
        return false;
    }
    virtual bool Remove(const LString& RelPath) {
        (void)RelPath;
        return false;
    }
    /** Native disk path for the file, when the provider is backed by a real folder. */
    virtual bool GetDiskPath(const LString& RelPath, LString& OutPath) const {
        (void)RelPath;
        (void)OutPath;
        return false;
    }
};

/** Files from a real folder. The root folder itself must exist when files are accessed. */
class FDiskMountProvider : public IMountProvider {
public:
    FDiskMountProvider(const LString& InRootDirectory, bool bInWritable);

    bool Exists(const LString& RelPath) const override;
    bool IsDirectory(const LString& RelPath) const override;
    int64 GetSize(const LString& RelPath) const override;
    TUniquePtr<IFileReader> OpenRead(const LString& RelPath) const override;
    bool ReadAll(const LString& RelPath, TArray<uint8>& OutData) const override;
    bool List(const LString& RelPath, TArray<FVfsEntry>& OutEntries) const override;
    bool IsWritable() const override { return bWritable; }
    bool Write(const LString& RelPath, const uint8* Data, int64 Size) override;
    bool Remove(const LString& RelPath) override;
    bool GetDiskPath(const LString& RelPath, LString& OutPath) const override;

private:
    LString ToDiskPath(const LString& RelPath) const;

    LString RootDirectory;
    bool bWritable;
};

/** Files kept in memory (for tests, generated content and later in-memory paks). Writable. */
class FMemoryMountProvider : public IMountProvider {
public:
    /** Adds or replaces a file. RelPath is normalized first; returns false if it is invalid. */
    bool AddFile(const LString& RelPath, const uint8* Data, int64 Size);
    bool AddTextFile(const LString& RelPath, const LString& Text);
    int32 NumFiles() const;

    bool Exists(const LString& RelPath) const override;
    bool IsDirectory(const LString& RelPath) const override;
    int64 GetSize(const LString& RelPath) const override;
    TUniquePtr<IFileReader> OpenRead(const LString& RelPath) const override;
    bool ReadAll(const LString& RelPath, TArray<uint8>& OutData) const override;
    bool List(const LString& RelPath, TArray<FVfsEntry>& OutEntries) const override;
    bool IsWritable() const override { return true; }
    bool Write(const LString& RelPath, const uint8* Data, int64 Size) override;
    bool Remove(const LString& RelPath) override;

private:
    using FBlob = TSharedPtr<const TArray<uint8>>;

    mutable std::mutex Mutex;
    TMap<LString, FBlob> Files;
};

/**
 * The engine-wide view of files. Providers are mounted at virtual folders such as "/Engine",
 * "/Game" or "/Saved". When several providers cover a path, the one with the highest priority
 * is asked first (equal priority: the one mounted last), and the first one that has the file
 * wins. This lets a patch or a user folder override files of a base folder.
 *
 * Thread-safe: mounting and file access may happen from any thread at the same time.
 */
class FVirtualFileSystem {
public:
    /** Process-wide instance, created on first use and never destroyed. */
    static FVirtualFileSystem& Get();

    /** MountPoint must be a valid virtual folder path ("/" mounts at the root). */
    bool Mount(const LString& MountPoint, TSharedPtr<IMountProvider> Provider, int32 Priority = 0);
    /** Shortcut for Mount() with a FDiskMountProvider. */
    bool MountDirectory(const LString& MountPoint, const LString& DiskDirectory, bool bWritable = false,
                        int32 Priority = 0);
    /** Removes the given provider from the mount point, or every provider there when it is null.
     *  Returns how many mounts were removed. */
    int32 Unmount(const LString& MountPoint, const TSharedPtr<IMountProvider>& Provider = nullptr);
    int32 NumMounts() const;

    bool Exists(const LString& Path) const;
    bool IsDirectory(const LString& Path) const;
    int64 GetSize(const LString& Path) const;
    bool ReadAll(const LString& Path, TArray<uint8>& OutData) const;
    bool ReadAllText(const LString& Path, LString& OutText) const;
    TUniquePtr<IFileReader> OpenRead(const LString& Path) const;

    /** Writes to the best writable mount that covers the path. */
    bool Write(const LString& Path, const uint8* Data, int64 Size);
    bool WriteText(const LString& Path, const LString& Text);
    /** Removes the file from the best writable mount that has it. */
    bool Remove(const LString& Path);

    /** Merged listing of all mounts under the path (and mount points below it), sorted by name. */
    bool List(const LString& Path, TArray<FVfsEntry>& OutEntries) const;

    bool ResolveDiskPath(const LString& Path, LString& OutPath) const;

private:
    struct FMount {
        LString MountPoint;
        TSharedPtr<IMountProvider> Provider;
        int32 Priority = 0;
        uint32 Order = 0;
    };
    struct FCandidate {
        TSharedPtr<IMountProvider> Provider;
        LString RelPath;
    };

    std::vector<FCandidate> FindCandidates(const LString& NormalizedPath) const;

    mutable std::shared_mutex Mutex;
    std::vector<FMount> Mounts;
    uint32 NextOrder = 0;
};
