#include "Files/VirtualFileSystem.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "Files/PlatformFile.h"

// ---------------------------------------------------------------------------------------------
// FVfsPath
// ---------------------------------------------------------------------------------------------

bool FVfsPath::Normalize(const LString& In, LString& Out) {
    if (In.IsEmpty()) {
        return false;
    }
    TArray<LString> Parts;
    LString Current;
    const auto FlushPart = [&Parts, &Current]() -> bool {
        bool bOk = true;
        if (Current.IsEmpty() || Current == ".") {
            // skip
        } else if (Current == "..") {
            if (Parts.IsEmpty()) {
                bOk = false;
            } else {
                Parts.Pop();
            }
        } else {
            Parts.Add(Current);
        }
        Current.Reset();
        return bOk;
    };
    for (int32 Index = 0; Index < In.Len(); ++Index) {
        const char Ch = In[Index];
        if (Ch == '/' || Ch == '\\') {
            if (!FlushPart()) {
                return false;
            }
        } else {
            Current += Ch;
        }
    }
    if (!FlushPart()) {
        return false;
    }
    LString Result;
    for (const LString& Part : Parts) {
        Result += '/';
        Result += Part;
    }
    Out = Result.IsEmpty() ? LString("/") : Result;
    return true;
}

LString FVfsPath::Join(const LString& A, const LString& B) {
    if (A.IsEmpty()) {
        return B;
    }
    if (B.IsEmpty()) {
        return A;
    }
    const bool bAEnds = A[A.Len() - 1] == '/';
    const bool bBStarts = B[0] == '/';
    if (bAEnds && bBStarts) {
        return A + B.Mid(1);
    }
    if (bAEnds || bBStarts) {
        return A + B;
    }
    return A + "/" + B;
}

namespace {

int32 LastSlash(const LString& Path) {
    for (int32 Index = Path.Len() - 1; Index >= 0; --Index) {
        if (Path[Index] == '/') {
            return Index;
        }
    }
    return INDEX_NONE;
}

}  // namespace

LString FVfsPath::GetParent(const LString& NormalizedPath) {
    const int32 Slash = LastSlash(NormalizedPath);
    if (Slash <= 0) {
        return LString("/");
    }
    return NormalizedPath.Left(Slash);
}

LString FVfsPath::GetFileName(const LString& NormalizedPath) {
    const int32 Slash = LastSlash(NormalizedPath);
    return Slash == INDEX_NONE ? NormalizedPath : NormalizedPath.Mid(Slash + 1);
}

LString FVfsPath::GetExtension(const LString& NormalizedPath) {
    const LString Name = GetFileName(NormalizedPath);
    for (int32 Index = Name.Len() - 1; Index > 0; --Index) {
        if (Name[Index] == '.') {
            return Name.Mid(Index + 1);
        }
    }
    return LString();
}

bool FVfsPath::IsUnder(const LString& Path, const LString& Root) {
    if (Root == "/") {
        return true;
    }
    if (Path == Root) {
        return true;
    }
    return Path.Len() > Root.Len() && Path[Root.Len()] == '/' && Path.StartsWith(Root);
}

// ---------------------------------------------------------------------------------------------
// File readers
// ---------------------------------------------------------------------------------------------

namespace {

class FDiskFileReader : public IFileReader {
public:
    FDiskFileReader(std::FILE* InFile, int64 InSize) : File(InFile), FileSize(InSize) {}
    ~FDiskFileReader() override {
        if (File != nullptr) {
            std::fclose(File);
        }
    }
    int64 Size() const override { return FileSize; }
    int64 Tell() const override { return Position; }
    bool Seek(int64 NewPosition) override {
        if (NewPosition < 0 || NewPosition > FileSize) {
            return false;
        }
        if (std::fseek(File, static_cast<long>(NewPosition), SEEK_SET) != 0) {
            return false;
        }
        Position = NewPosition;
        return true;
    }
    int64 Read(void* Destination, int64 Count) override {
        if (Count <= 0 || Destination == nullptr) {
            return 0;
        }
        const std::size_t Read = std::fread(Destination, 1, static_cast<std::size_t>(Count), File);
        Position += static_cast<int64>(Read);
        return static_cast<int64>(Read);
    }

private:
    std::FILE* File;
    int64 FileSize;
    int64 Position = 0;
};

class FMemoryFileReader : public IFileReader {
public:
    explicit FMemoryFileReader(TSharedPtr<const TArray<uint8>> InBlob) : Blob(std::move(InBlob)) {}
    int64 Size() const override { return Blob->Num(); }
    int64 Tell() const override { return Position; }
    bool Seek(int64 NewPosition) override {
        if (NewPosition < 0 || NewPosition > Blob->Num()) {
            return false;
        }
        Position = NewPosition;
        return true;
    }
    int64 Read(void* Destination, int64 Count) override {
        if (Count <= 0 || Destination == nullptr) {
            return 0;
        }
        const int64 Available = Blob->Num() - Position;
        const int64 ToCopy = std::min(Count, Available);
        if (ToCopy > 0) {
            std::memcpy(Destination, Blob->GetData() + Position, static_cast<std::size_t>(ToCopy));
            Position += ToCopy;
        }
        return ToCopy;
    }

private:
    TSharedPtr<const TArray<uint8>> Blob;
    int64 Position = 0;
};

}  // namespace

// ---------------------------------------------------------------------------------------------
// FDiskMountProvider
// ---------------------------------------------------------------------------------------------

FDiskMountProvider::FDiskMountProvider(const LString& InRootDirectory, bool bInWritable)
    : RootDirectory(InRootDirectory), bWritable(bInWritable) {}

LString FDiskMountProvider::ToDiskPath(const LString& RelPath) const {
    if (RelPath == "/") {
        return RootDirectory;
    }
    return FPlatformFile::CombinePaths(RootDirectory, RelPath);
}

bool FDiskMountProvider::Exists(const LString& RelPath) const {
    const LString Path = ToDiskPath(RelPath);
    return FPlatformFile::FileExists(Path) || FPlatformFile::DirectoryExists(Path);
}

bool FDiskMountProvider::IsDirectory(const LString& RelPath) const {
    return FPlatformFile::DirectoryExists(ToDiskPath(RelPath));
}

int64 FDiskMountProvider::GetSize(const LString& RelPath) const {
    return FPlatformFile::FileSize(ToDiskPath(RelPath));
}

TUniquePtr<IFileReader> FDiskMountProvider::OpenRead(const LString& RelPath) const {
    const LString Path = ToDiskPath(RelPath);
    const int64 Size = FPlatformFile::FileSize(Path);
    if (Size < 0) {
        return nullptr;
    }
    std::FILE* File = std::fopen(*Path, "rb");
    if (File == nullptr) {
        return nullptr;
    }
    return MakeUnique<FDiskFileReader>(File, Size);
}

bool FDiskMountProvider::ReadAll(const LString& RelPath, TArray<uint8>& OutData) const {
    return FPlatformFile::ReadFile(ToDiskPath(RelPath), OutData);
}

bool FDiskMountProvider::List(const LString& RelPath, TArray<FVfsEntry>& OutEntries) const {
    OutEntries.Reset();
    TArray<FDirectoryEntry> Entries;
    if (!FPlatformFile::ListDirectory(ToDiskPath(RelPath), Entries)) {
        return false;
    }
    for (const FDirectoryEntry& Entry : Entries) {
        FVfsEntry Out;
        Out.Name = Entry.Name;
        Out.bIsDirectory = Entry.bIsDirectory;
        Out.Size = Entry.Size;
        OutEntries.Add(Out);
    }
    return true;
}

bool FDiskMountProvider::Write(const LString& RelPath, const uint8* Data, int64 Size) {
    if (!bWritable || RelPath == "/") {
        return false;
    }
    return FPlatformFile::WriteFile(ToDiskPath(RelPath), Data, Size);
}

bool FDiskMountProvider::Remove(const LString& RelPath) {
    if (!bWritable || RelPath == "/") {
        return false;
    }
    const LString Path = ToDiskPath(RelPath);
    if (FPlatformFile::DirectoryExists(Path)) {
        return FPlatformFile::RemoveDirectory(Path, false);
    }
    return FPlatformFile::RemoveFile(Path);
}

bool FDiskMountProvider::GetDiskPath(const LString& RelPath, LString& OutPath) const {
    OutPath = ToDiskPath(RelPath);
    return true;
}

// ---------------------------------------------------------------------------------------------
// FMemoryMountProvider
// ---------------------------------------------------------------------------------------------

bool FMemoryMountProvider::AddFile(const LString& RelPath, const uint8* Data, int64 Size) {
    LString Path;
    if (!FVfsPath::Normalize(RelPath, Path) || Path == "/" || Size < 0 || (Size > 0 && Data == nullptr) ||
        Size >= INT32_MAX) {
        return false;
    }
    auto Blob = MakeShared<TArray<uint8>>();
    Blob->SetNum(static_cast<int32>(Size));
    if (Size > 0) {
        std::memcpy(Blob->GetData(), Data, static_cast<std::size_t>(Size));
    }
    std::lock_guard<std::mutex> Lock(Mutex);
    Files.Add(Path, FBlob(Blob));
    return true;
}

bool FMemoryMountProvider::AddTextFile(const LString& RelPath, const LString& Text) {
    return AddFile(RelPath, reinterpret_cast<const uint8*>(*Text), Text.Len());
}

int32 FMemoryMountProvider::NumFiles() const {
    std::lock_guard<std::mutex> Lock(Mutex);
    return Files.Num();
}

bool FMemoryMountProvider::Exists(const LString& RelPath) const {
    {
        std::lock_guard<std::mutex> Lock(Mutex);
        if (Files.Contains(RelPath)) {
            return true;
        }
    }
    return IsDirectory(RelPath);
}

bool FMemoryMountProvider::IsDirectory(const LString& RelPath) const {
    if (RelPath == "/") {
        return true;
    }
    const LString Prefix = RelPath + "/";
    std::lock_guard<std::mutex> Lock(Mutex);
    for (const auto& Pair : Files) {
        if (Pair.Key.StartsWith(Prefix)) {
            return true;
        }
    }
    return false;
}

int64 FMemoryMountProvider::GetSize(const LString& RelPath) const {
    std::lock_guard<std::mutex> Lock(Mutex);
    const FBlob* Found = Files.Find(RelPath);
    return Found == nullptr ? -1 : static_cast<int64>((*Found)->Num());
}

TUniquePtr<IFileReader> FMemoryMountProvider::OpenRead(const LString& RelPath) const {
    FBlob Blob;
    {
        std::lock_guard<std::mutex> Lock(Mutex);
        const FBlob* Found = Files.Find(RelPath);
        if (Found == nullptr) {
            return nullptr;
        }
        Blob = *Found;
    }
    return MakeUnique<FMemoryFileReader>(Blob);
}

bool FMemoryMountProvider::ReadAll(const LString& RelPath, TArray<uint8>& OutData) const {
    FBlob Blob;
    {
        std::lock_guard<std::mutex> Lock(Mutex);
        const FBlob* Found = Files.Find(RelPath);
        if (Found == nullptr) {
            OutData.Reset();
            return false;
        }
        Blob = *Found;
    }
    OutData.SetNum(Blob->Num());
    if (Blob->Num() > 0) {
        std::memcpy(OutData.GetData(), Blob->GetData(), static_cast<std::size_t>(Blob->Num()));
    }
    return true;
}

bool FMemoryMountProvider::List(const LString& RelPath, TArray<FVfsEntry>& OutEntries) const {
    OutEntries.Reset();
    if (!IsDirectory(RelPath)) {
        return false;
    }
    const LString Prefix = RelPath == "/" ? LString("/") : RelPath + "/";
    TMap<LString, int32> Seen;
    std::lock_guard<std::mutex> Lock(Mutex);
    for (const auto& Pair : Files) {
        if (!Pair.Key.StartsWith(Prefix)) {
            continue;
        }
        const LString Rest = Pair.Key.Mid(Prefix.Len());
        const int32 Slash = Rest.Find("/");
        FVfsEntry Entry;
        if (Slash == INDEX_NONE) {
            Entry.Name = Rest;
            Entry.Size = Pair.Value->Num();
        } else {
            Entry.Name = Rest.Left(Slash);
            Entry.bIsDirectory = true;
        }
        if (!Seen.Contains(Entry.Name)) {
            Seen.Add(Entry.Name, OutEntries.Num());
            OutEntries.Add(Entry);
        }
    }
    OutEntries.Sort([](const FVfsEntry& A, const FVfsEntry& B) { return A.Name < B.Name; });
    return true;
}

bool FMemoryMountProvider::Write(const LString& RelPath, const uint8* Data, int64 Size) {
    return AddFile(RelPath, Data, Size);
}

bool FMemoryMountProvider::Remove(const LString& RelPath) {
    std::lock_guard<std::mutex> Lock(Mutex);
    return Files.Remove(RelPath) > 0;
}

// ---------------------------------------------------------------------------------------------
// FVirtualFileSystem
// ---------------------------------------------------------------------------------------------

FVirtualFileSystem& FVirtualFileSystem::Get() {
    static FVirtualFileSystem* Instance = new FVirtualFileSystem();
    return *Instance;
}

bool FVirtualFileSystem::Mount(const LString& MountPoint, TSharedPtr<IMountProvider> Provider, int32 Priority) {
    LString Normalized;
    if (Provider == nullptr || !FVfsPath::Normalize(MountPoint, Normalized)) {
        return false;
    }
    std::unique_lock<std::shared_mutex> Lock(Mutex);
    FMount Mount;
    Mount.MountPoint = Normalized;
    Mount.Provider = std::move(Provider);
    Mount.Priority = Priority;
    Mount.Order = NextOrder++;
    Mounts.push_back(std::move(Mount));
    return true;
}

bool FVirtualFileSystem::MountDirectory(const LString& MountPoint, const LString& DiskDirectory, bool bWritable,
                                        int32 Priority) {
    return Mount(MountPoint, MakeShared<FDiskMountProvider>(DiskDirectory, bWritable), Priority);
}

int32 FVirtualFileSystem::Unmount(const LString& MountPoint, const TSharedPtr<IMountProvider>& Provider) {
    LString Normalized;
    if (!FVfsPath::Normalize(MountPoint, Normalized)) {
        return 0;
    }
    std::unique_lock<std::shared_mutex> Lock(Mutex);
    const std::size_t Before = Mounts.size();
    Mounts.erase(std::remove_if(Mounts.begin(), Mounts.end(),
                                [&](const FMount& Mount) {
                                    return Mount.MountPoint == Normalized &&
                                           (Provider == nullptr || Mount.Provider == Provider);
                                }),
                 Mounts.end());
    return static_cast<int32>(Before - Mounts.size());
}

int32 FVirtualFileSystem::NumMounts() const {
    std::shared_lock<std::shared_mutex> Lock(Mutex);
    return static_cast<int32>(Mounts.size());
}

std::vector<FVirtualFileSystem::FCandidate> FVirtualFileSystem::FindCandidates(const LString& NormalizedPath) const {
    struct FRanked {
        int32 Priority;
        uint32 Order;
        FCandidate Candidate;
    };
    std::vector<FRanked> Ranked;
    {
        std::shared_lock<std::shared_mutex> Lock(Mutex);
        for (const FMount& Mount : Mounts) {
            if (!FVfsPath::IsUnder(NormalizedPath, Mount.MountPoint)) {
                continue;
            }
            LString Rel;
            if (NormalizedPath == Mount.MountPoint) {
                Rel = "/";
            } else if (Mount.MountPoint == "/") {
                Rel = NormalizedPath;
            } else {
                Rel = NormalizedPath.Mid(Mount.MountPoint.Len());
            }
            Ranked.push_back({Mount.Priority, Mount.Order, FCandidate{Mount.Provider, Rel}});
        }
    }
    std::sort(Ranked.begin(), Ranked.end(), [](const FRanked& A, const FRanked& B) {
        return A.Priority != B.Priority ? A.Priority > B.Priority : A.Order > B.Order;
    });
    std::vector<FCandidate> Result;
    Result.reserve(Ranked.size());
    for (FRanked& Item : Ranked) {
        Result.push_back(std::move(Item.Candidate));
    }
    return Result;
}

bool FVirtualFileSystem::Exists(const LString& Path) const {
    LString Normalized;
    if (!FVfsPath::Normalize(Path, Normalized)) {
        return false;
    }
    for (const FCandidate& Candidate : FindCandidates(Normalized)) {
        if (Candidate.Provider->Exists(Candidate.RelPath)) {
            return true;
        }
    }
    return IsDirectory(Normalized);
}

bool FVirtualFileSystem::IsDirectory(const LString& Path) const {
    LString Normalized;
    if (!FVfsPath::Normalize(Path, Normalized)) {
        return false;
    }
    for (const FCandidate& Candidate : FindCandidates(Normalized)) {
        if (Candidate.Provider->IsDirectory(Candidate.RelPath)) {
            return true;
        }
    }
    // A folder that only exists because something is mounted below it, such as "/" or "/Game"
    // when a provider is mounted at "/Game/Maps".
    std::shared_lock<std::shared_mutex> Lock(Mutex);
    for (const FMount& Mount : Mounts) {
        if (Mount.MountPoint != Normalized && FVfsPath::IsUnder(Mount.MountPoint, Normalized)) {
            return true;
        }
    }
    return false;
}

int64 FVirtualFileSystem::GetSize(const LString& Path) const {
    LString Normalized;
    if (!FVfsPath::Normalize(Path, Normalized)) {
        return -1;
    }
    for (const FCandidate& Candidate : FindCandidates(Normalized)) {
        const int64 Size = Candidate.Provider->GetSize(Candidate.RelPath);
        if (Size >= 0) {
            return Size;
        }
    }
    return -1;
}

bool FVirtualFileSystem::ReadAll(const LString& Path, TArray<uint8>& OutData) const {
    OutData.Reset();
    LString Normalized;
    if (!FVfsPath::Normalize(Path, Normalized)) {
        return false;
    }
    for (const FCandidate& Candidate : FindCandidates(Normalized)) {
        if (Candidate.Provider->ReadAll(Candidate.RelPath, OutData)) {
            return true;
        }
    }
    OutData.Reset();
    return false;
}

bool FVirtualFileSystem::ReadAllText(const LString& Path, LString& OutText) const {
    TArray<uint8> Bytes;
    if (!ReadAll(Path, Bytes)) {
        OutText.Reset();
        return false;
    }
    OutText = LString(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num());
    return true;
}

TUniquePtr<IFileReader> FVirtualFileSystem::OpenRead(const LString& Path) const {
    LString Normalized;
    if (!FVfsPath::Normalize(Path, Normalized)) {
        return nullptr;
    }
    for (const FCandidate& Candidate : FindCandidates(Normalized)) {
        if (TUniquePtr<IFileReader> Reader = Candidate.Provider->OpenRead(Candidate.RelPath)) {
            return Reader;
        }
    }
    return nullptr;
}

bool FVirtualFileSystem::Write(const LString& Path, const uint8* Data, int64 Size) {
    LString Normalized;
    if (!FVfsPath::Normalize(Path, Normalized)) {
        return false;
    }
    for (const FCandidate& Candidate : FindCandidates(Normalized)) {
        if (Candidate.Provider->IsWritable()) {
            return Candidate.Provider->Write(Candidate.RelPath, Data, Size);
        }
    }
    return false;
}

bool FVirtualFileSystem::WriteText(const LString& Path, const LString& Text) {
    return Write(Path, reinterpret_cast<const uint8*>(*Text), Text.Len());
}

bool FVirtualFileSystem::Remove(const LString& Path) {
    LString Normalized;
    if (!FVfsPath::Normalize(Path, Normalized)) {
        return false;
    }
    for (const FCandidate& Candidate : FindCandidates(Normalized)) {
        if (Candidate.Provider->IsWritable() && Candidate.Provider->Exists(Candidate.RelPath)) {
            return Candidate.Provider->Remove(Candidate.RelPath);
        }
    }
    return false;
}

bool FVirtualFileSystem::List(const LString& Path, TArray<FVfsEntry>& OutEntries) const {
    OutEntries.Reset();
    LString Normalized;
    if (!FVfsPath::Normalize(Path, Normalized)) {
        return false;
    }
    bool bFound = false;
    TMap<LString, int32> Seen;
    const auto AddEntry = [&](const FVfsEntry& Entry) {
        if (!Seen.Contains(Entry.Name)) {
            Seen.Add(Entry.Name, OutEntries.Num());
            OutEntries.Add(Entry);
        }
    };
    for (const FCandidate& Candidate : FindCandidates(Normalized)) {
        TArray<FVfsEntry> Entries;
        if (Candidate.Provider->List(Candidate.RelPath, Entries)) {
            bFound = true;
            for (const FVfsEntry& Entry : Entries) {
                AddEntry(Entry);
            }
        }
    }
    {
        std::shared_lock<std::shared_mutex> Lock(Mutex);
        for (const FMount& Mount : Mounts) {
            if (Mount.MountPoint == Normalized || !FVfsPath::IsUnder(Mount.MountPoint, Normalized)) {
                continue;
            }
            const LString Rest = Normalized == "/" ? Mount.MountPoint.Mid(1) : Mount.MountPoint.Mid(Normalized.Len() + 1);
            const int32 Slash = Rest.Find("/");
            FVfsEntry Entry;
            Entry.Name = Slash == INDEX_NONE ? Rest : Rest.Left(Slash);
            Entry.bIsDirectory = true;
            AddEntry(Entry);
            bFound = true;
        }
    }
    OutEntries.Sort([](const FVfsEntry& A, const FVfsEntry& B) { return A.Name < B.Name; });
    return bFound;
}

bool FVirtualFileSystem::ResolveDiskPath(const LString& Path, LString& OutPath) const {
    LString Normalized;
    if (!FVfsPath::Normalize(Path, Normalized)) {
        return false;
    }
    for (const FCandidate& Candidate : FindCandidates(Normalized)) {
        if (Candidate.Provider->Exists(Candidate.RelPath) && Candidate.Provider->GetDiskPath(Candidate.RelPath, OutPath)) {
            return true;
        }
    }
    return false;
}
