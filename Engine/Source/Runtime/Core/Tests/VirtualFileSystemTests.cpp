#include <gtest/gtest.h>

#include <atomic>
#include <cstring>
#include <thread>
#include <vector>

#include "Files/VirtualFileSystem.h"
#include "TempDir.h"

namespace {

LString Normalized(const char* Input) {
    LString Out;
    EXPECT_TRUE(FVfsPath::Normalize(Input, Out)) << Input;
    return Out;
}

TSharedPtr<FMemoryMountProvider> MakeMemory() {
    return MakeShared<FMemoryMountProvider>();
}

}  // namespace

// ---- FVfsPath --------------------------------------------------------------------------------

TEST(VfsPath, NormalizeBasics) {
    EXPECT_EQ(Normalized("/Game/Maps/a.lmap"), "/Game/Maps/a.lmap");
    EXPECT_EQ(Normalized("Game/Maps"), "/Game/Maps");
    EXPECT_EQ(Normalized("/"), "/");
    EXPECT_EQ(Normalized("///"), "/");
}

TEST(VfsPath, NormalizeCollapsesSlashesAndDots) {
    EXPECT_EQ(Normalized("/a//b///c"), "/a/b/c");
    EXPECT_EQ(Normalized("/a/./b/."), "/a/b");
    EXPECT_EQ(Normalized("/a/b/"), "/a/b");
}

TEST(VfsPath, NormalizeResolvesDotDot) {
    EXPECT_EQ(Normalized("/a/b/../c"), "/a/c");
    EXPECT_EQ(Normalized("/a/b/../../c"), "/c");
    EXPECT_EQ(Normalized("/a/.."), "/");
}

TEST(VfsPath, NormalizeRejectsEscapingTheRoot) {
    LString Out = "unchanged";
    EXPECT_FALSE(FVfsPath::Normalize("/..", Out));
    EXPECT_FALSE(FVfsPath::Normalize("/a/../..", Out));
    EXPECT_FALSE(FVfsPath::Normalize("../etc/passwd", Out));
    EXPECT_FALSE(FVfsPath::Normalize("/Game/../../secret", Out));
    EXPECT_EQ(Out, "unchanged");
}

TEST(VfsPath, NormalizeConvertsBackslashes) {
    EXPECT_EQ(Normalized("\\Game\\Maps\\a"), "/Game/Maps/a");
    EXPECT_EQ(Normalized("/a\\b"), "/a/b");
}

TEST(VfsPath, NormalizeRejectsEmpty) {
    LString Out;
    EXPECT_FALSE(FVfsPath::Normalize("", Out));
}

TEST(VfsPath, NormalizeIsCaseSensitive) {
    EXPECT_NE(Normalized("/Game/A"), Normalized("/game/a"));
}

TEST(VfsPath, JoinUsesOneSlash) {
    EXPECT_EQ(FVfsPath::Join("/a", "b"), "/a/b");
    EXPECT_EQ(FVfsPath::Join("/a/", "b"), "/a/b");
    EXPECT_EQ(FVfsPath::Join("/a", "/b"), "/a/b");
    EXPECT_EQ(FVfsPath::Join("", "/b"), "/b");
    EXPECT_EQ(FVfsPath::Join("/a", ""), "/a");
}

TEST(VfsPath, ParentFileNameExtension) {
    EXPECT_EQ(FVfsPath::GetParent("/a/b/c.txt"), "/a/b");
    EXPECT_EQ(FVfsPath::GetParent("/a"), "/");
    EXPECT_EQ(FVfsPath::GetParent("/"), "/");
    EXPECT_EQ(FVfsPath::GetFileName("/a/b/c.txt"), "c.txt");
    EXPECT_EQ(FVfsPath::GetFileName("/a"), "a");
    EXPECT_EQ(FVfsPath::GetExtension("/a/b/c.txt"), "txt");
    EXPECT_EQ(FVfsPath::GetExtension("/a/b/c.tar.gz"), "gz");
    EXPECT_EQ(FVfsPath::GetExtension("/a/b/noext"), "");
    EXPECT_EQ(FVfsPath::GetExtension("/a/.hidden"), "");
    EXPECT_EQ(FVfsPath::GetExtension("/a.dir/file"), "");
}

TEST(VfsPath, IsUnder) {
    EXPECT_TRUE(FVfsPath::IsUnder("/Game/a", "/Game"));
    EXPECT_TRUE(FVfsPath::IsUnder("/Game", "/Game"));
    EXPECT_FALSE(FVfsPath::IsUnder("/GameData/a", "/Game"));
    EXPECT_FALSE(FVfsPath::IsUnder("/Gam", "/Game"));
    EXPECT_TRUE(FVfsPath::IsUnder("/anything", "/"));
    EXPECT_TRUE(FVfsPath::IsUnder("/", "/"));
}

// ---- Memory provider -------------------------------------------------------------------------

TEST(MemoryMount, AddAndReadFile) {
    FMemoryMountProvider Mount;
    ASSERT_TRUE(Mount.AddTextFile("/a/b.txt", "hello"));
    EXPECT_TRUE(Mount.Exists("/a/b.txt"));
    EXPECT_EQ(Mount.GetSize("/a/b.txt"), 5);
    TArray<uint8> Data;
    ASSERT_TRUE(Mount.ReadAll("/a/b.txt", Data));
    ASSERT_EQ(Data.Num(), 5);
    EXPECT_EQ(Data[0], 'h');
    EXPECT_EQ(Mount.NumFiles(), 1);
}

TEST(MemoryMount, DirectoriesAreImplied) {
    FMemoryMountProvider Mount;
    Mount.AddTextFile("/a/b/c.txt", "x");
    EXPECT_TRUE(Mount.IsDirectory("/"));
    EXPECT_TRUE(Mount.IsDirectory("/a"));
    EXPECT_TRUE(Mount.IsDirectory("/a/b"));
    EXPECT_FALSE(Mount.IsDirectory("/a/b/c.txt"));
    EXPECT_TRUE(Mount.Exists("/a/b"));
    EXPECT_FALSE(Mount.Exists("/a/c"));
    EXPECT_EQ(Mount.GetSize("/a"), -1);
}

TEST(MemoryMount, ListShowsFilesAndFolders) {
    FMemoryMountProvider Mount;
    Mount.AddTextFile("/a/one.txt", "1");
    Mount.AddTextFile("/a/two.txt", "22");
    Mount.AddTextFile("/a/sub/deep.txt", "3");
    Mount.AddTextFile("/top.txt", "4");
    TArray<FVfsEntry> Entries;
    ASSERT_TRUE(Mount.List("/a", Entries));
    ASSERT_EQ(Entries.Num(), 3);
    EXPECT_EQ(Entries[0].Name, "one.txt");
    EXPECT_EQ(Entries[1].Name, "sub");
    EXPECT_TRUE(Entries[1].bIsDirectory);
    EXPECT_EQ(Entries[2].Name, "two.txt");
    EXPECT_EQ(Entries[2].Size, 2);
    ASSERT_TRUE(Mount.List("/", Entries));
    ASSERT_EQ(Entries.Num(), 2);
    EXPECT_EQ(Entries[0].Name, "a");
    EXPECT_EQ(Entries[1].Name, "top.txt");
}

TEST(MemoryMount, ListOfFileOrMissingFails) {
    FMemoryMountProvider Mount;
    Mount.AddTextFile("/f.txt", "x");
    TArray<FVfsEntry> Entries;
    EXPECT_FALSE(Mount.List("/f.txt", Entries));
    EXPECT_FALSE(Mount.List("/nope", Entries));
}

TEST(MemoryMount, RejectsInvalidPaths) {
    FMemoryMountProvider Mount;
    EXPECT_FALSE(Mount.AddTextFile("/", "x"));
    EXPECT_FALSE(Mount.AddTextFile("", "x"));
    EXPECT_FALSE(Mount.AddTextFile("/../x", "x"));
    EXPECT_FALSE(Mount.AddFile("/f", nullptr, 3));
    EXPECT_FALSE(Mount.AddFile("/f", reinterpret_cast<const uint8*>("x"), -1));
    EXPECT_EQ(Mount.NumFiles(), 0);
}

TEST(MemoryMount, AddNormalizesPath) {
    FMemoryMountProvider Mount;
    ASSERT_TRUE(Mount.AddTextFile("a//b/../c.txt", "x"));
    EXPECT_TRUE(Mount.Exists("/a/c.txt"));
}

TEST(MemoryMount, OverwriteReplacesContent) {
    FMemoryMountProvider Mount;
    Mount.AddTextFile("/f", "old content");
    Mount.AddTextFile("/f", "new");
    EXPECT_EQ(Mount.GetSize("/f"), 3);
    EXPECT_EQ(Mount.NumFiles(), 1);
}

TEST(MemoryMount, RemoveFile) {
    FMemoryMountProvider Mount;
    Mount.AddTextFile("/f", "x");
    EXPECT_TRUE(Mount.Remove("/f"));
    EXPECT_FALSE(Mount.Exists("/f"));
    EXPECT_FALSE(Mount.Remove("/f"));
}

TEST(MemoryMount, ReaderSeekAndRead) {
    FMemoryMountProvider Mount;
    Mount.AddTextFile("/f", "0123456789");
    TUniquePtr<IFileReader> Reader = Mount.OpenRead("/f");
    ASSERT_TRUE(Reader != nullptr);
    EXPECT_EQ(Reader->Size(), 10);
    EXPECT_EQ(Reader->Tell(), 0);
    char Buffer[4] = {};
    EXPECT_EQ(Reader->Read(Buffer, 3), 3);
    EXPECT_EQ(std::memcmp(Buffer, "012", 3), 0);
    EXPECT_EQ(Reader->Tell(), 3);
    EXPECT_TRUE(Reader->Seek(8));
    EXPECT_EQ(Reader->Read(Buffer, 4), 2);  // only two bytes left
    EXPECT_EQ(Reader->Tell(), 10);
    EXPECT_EQ(Reader->Read(Buffer, 4), 0);
    EXPECT_TRUE(Reader->Seek(10));  // end is a valid position
    EXPECT_FALSE(Reader->Seek(11));
    EXPECT_FALSE(Reader->Seek(-1));
    EXPECT_EQ(Reader->Tell(), 10);
    EXPECT_EQ(Reader->Read(Buffer, 0), 0);
}

TEST(MemoryMount, ReaderKeepsOldContentAfterOverwrite) {
    FMemoryMountProvider Mount;
    Mount.AddTextFile("/f", "AAAA");
    TUniquePtr<IFileReader> Reader = Mount.OpenRead("/f");
    ASSERT_TRUE(Reader != nullptr);
    Mount.AddTextFile("/f", "BBBBBBBB");
    Mount.Remove("/f");
    char Buffer[8] = {};
    EXPECT_EQ(Reader->Read(Buffer, 8), 4);
    EXPECT_EQ(std::memcmp(Buffer, "AAAA", 4), 0);
}

TEST(MemoryMount, OpenMissingReturnsNull) {
    FMemoryMountProvider Mount;
    EXPECT_TRUE(Mount.OpenRead("/nope") == nullptr);
}

// ---- Disk provider ---------------------------------------------------------------------------

TEST(DiskMount, ReadsFilesUnderRoot) {
    FTempDir Dir;
    FPlatformFile::WriteStringToFile(Dir.File("sub/f.txt"), "disk data");
    FDiskMountProvider Mount(Dir.GetPath(), false);
    EXPECT_TRUE(Mount.Exists("/sub/f.txt"));
    EXPECT_TRUE(Mount.IsDirectory("/sub"));
    EXPECT_TRUE(Mount.IsDirectory("/"));
    EXPECT_EQ(Mount.GetSize("/sub/f.txt"), 9);
    TArray<uint8> Data;
    ASSERT_TRUE(Mount.ReadAll("/sub/f.txt", Data));
    EXPECT_EQ(Data.Num(), 9);
    EXPECT_FALSE(Mount.Exists("/sub/missing"));
}

TEST(DiskMount, ReadOnlyRefusesWrites) {
    FTempDir Dir;
    FDiskMountProvider Mount(Dir.GetPath(), false);
    EXPECT_FALSE(Mount.IsWritable());
    EXPECT_FALSE(Mount.Write("/f", reinterpret_cast<const uint8*>("x"), 1));
    EXPECT_FALSE(FPlatformFile::FileExists(Dir.File("f")));
}

TEST(DiskMount, WritableWritesAndRemoves) {
    FTempDir Dir;
    FDiskMountProvider Mount(Dir.GetPath(), true);
    ASSERT_TRUE(Mount.Write("/a/b.txt", reinterpret_cast<const uint8*>("abc"), 3));
    EXPECT_TRUE(FPlatformFile::FileExists(Dir.File("a/b.txt")));
    EXPECT_TRUE(Mount.Remove("/a/b.txt"));
    EXPECT_FALSE(FPlatformFile::FileExists(Dir.File("a/b.txt")));
    EXPECT_FALSE(Mount.Remove("/"));
    EXPECT_FALSE(Mount.Write("/", reinterpret_cast<const uint8*>("x"), 1));
}

TEST(DiskMount, ListMatchesDisk) {
    FTempDir Dir;
    FPlatformFile::WriteStringToFile(Dir.File("x.txt"), "1");
    FPlatformFile::CreateDirectory(Dir.File("d"));
    FDiskMountProvider Mount(Dir.GetPath(), false);
    TArray<FVfsEntry> Entries;
    ASSERT_TRUE(Mount.List("/", Entries));
    ASSERT_EQ(Entries.Num(), 2);
    EXPECT_EQ(Entries[0].Name, "d");
    EXPECT_TRUE(Entries[0].bIsDirectory);
    EXPECT_EQ(Entries[1].Name, "x.txt");
}

TEST(DiskMount, ReaderSeekAndRead) {
    FTempDir Dir;
    FPlatformFile::WriteStringToFile(Dir.File("f"), "abcdefghij");
    FDiskMountProvider Mount(Dir.GetPath(), false);
    TUniquePtr<IFileReader> Reader = Mount.OpenRead("/f");
    ASSERT_TRUE(Reader != nullptr);
    EXPECT_EQ(Reader->Size(), 10);
    EXPECT_TRUE(Reader->Seek(7));
    char Buffer[8] = {};
    EXPECT_EQ(Reader->Read(Buffer, 8), 3);
    EXPECT_EQ(std::memcmp(Buffer, "hij", 3), 0);
    EXPECT_EQ(Reader->Tell(), 10);
    EXPECT_FALSE(Reader->Seek(11));
    EXPECT_TRUE(Reader->Seek(0));
    EXPECT_EQ(Reader->Read(Buffer, 2), 2);
    EXPECT_EQ(Buffer[1], 'b');
}

TEST(DiskMount, OpenMissingReturnsNull) {
    FTempDir Dir;
    FDiskMountProvider Mount(Dir.GetPath(), false);
    EXPECT_TRUE(Mount.OpenRead("/nope") == nullptr);
    EXPECT_TRUE(Mount.OpenRead("/") == nullptr);  // a folder is not a file
}

TEST(DiskMount, GetDiskPath) {
    FDiskMountProvider Mount("/data/root", false);
    LString Path;
    ASSERT_TRUE(Mount.GetDiskPath("/a/b.txt", Path));
    EXPECT_EQ(Path, "/data/root/a/b.txt");
    ASSERT_TRUE(Mount.GetDiskPath("/", Path));
    EXPECT_EQ(Path, "/data/root");
}

// ---- Virtual file system ---------------------------------------------------------------------

TEST(Vfs, MountAndReadThroughMountPoint) {
    FVirtualFileSystem Vfs;
    auto Memory = MakeMemory();
    Memory->AddTextFile("/Maps/start.lmap", "map data");
    ASSERT_TRUE(Vfs.Mount("/Game", Memory));
    EXPECT_TRUE(Vfs.Exists("/Game/Maps/start.lmap"));
    EXPECT_FALSE(Vfs.Exists("/Maps/start.lmap"));
    LString Text;
    ASSERT_TRUE(Vfs.ReadAllText("/Game/Maps/start.lmap", Text));
    EXPECT_EQ(Text, "map data");
    EXPECT_EQ(Vfs.GetSize("/Game/Maps/start.lmap"), 8);
}

TEST(Vfs, MountRejectsBadArguments) {
    FVirtualFileSystem Vfs;
    EXPECT_FALSE(Vfs.Mount("/Game", nullptr));
    EXPECT_FALSE(Vfs.Mount("", MakeMemory()));
    EXPECT_FALSE(Vfs.Mount("/../x", MakeMemory()));
    EXPECT_EQ(Vfs.NumMounts(), 0);
}

TEST(Vfs, MountPointIsNormalized) {
    FVirtualFileSystem Vfs;
    auto Memory = MakeMemory();
    Memory->AddTextFile("/f", "x");
    ASSERT_TRUE(Vfs.Mount("Game//", Memory));
    EXPECT_TRUE(Vfs.Exists("/Game/f"));
}

TEST(Vfs, MountAtRoot) {
    FVirtualFileSystem Vfs;
    auto Memory = MakeMemory();
    Memory->AddTextFile("/a/b.txt", "x");
    ASSERT_TRUE(Vfs.Mount("/", Memory));
    EXPECT_TRUE(Vfs.Exists("/a/b.txt"));
    EXPECT_TRUE(Vfs.IsDirectory("/a"));
}

TEST(Vfs, MountPointDoesNotMatchSiblingPrefix) {
    FVirtualFileSystem Vfs;
    auto Memory = MakeMemory();
    Memory->AddTextFile("/f", "x");
    Vfs.Mount("/Game", Memory);
    EXPECT_FALSE(Vfs.Exists("/GameData/f"));
}

TEST(Vfs, ReadMissingFails) {
    FVirtualFileSystem Vfs;
    Vfs.Mount("/Game", MakeMemory());
    TArray<uint8> Data;
    Data.Add(1);
    EXPECT_FALSE(Vfs.ReadAll("/Game/nope", Data));
    EXPECT_EQ(Data.Num(), 0);
    EXPECT_FALSE(Vfs.ReadAll("/Other/x", Data));
    EXPECT_EQ(Vfs.GetSize("/Game/nope"), -1);
    EXPECT_TRUE(Vfs.OpenRead("/Game/nope") == nullptr);
}

TEST(Vfs, InvalidPathsFailEverywhere) {
    FVirtualFileSystem Vfs;
    auto Memory = MakeMemory();
    Memory->AddTextFile("/secret", "x");
    Vfs.Mount("/Game", Memory);
    TArray<uint8> Data;
    EXPECT_FALSE(Vfs.Exists("/Game/../Game/secret/../../.."));
    EXPECT_FALSE(Vfs.ReadAll("", Data));
    EXPECT_FALSE(Vfs.ReadAll("/..", Data));
    EXPECT_FALSE(Vfs.Write("/../x", reinterpret_cast<const uint8*>("x"), 1));
    EXPECT_FALSE(Vfs.Remove("/../x"));
    TArray<FVfsEntry> Entries;
    EXPECT_FALSE(Vfs.List("/..", Entries));
}

TEST(Vfs, DotDotCannotEscapeADiskMount) {
    FTempDir Dir;
    FPlatformFile::WriteStringToFile(Dir.File("outside.txt"), "secret");
    FPlatformFile::CreateDirectory(Dir.File("root"));
    FPlatformFile::WriteStringToFile(Dir.File("root/inside.txt"), "ok");
    FVirtualFileSystem Vfs;
    ASSERT_TRUE(Vfs.MountDirectory("/Game", Dir.File("root")));
    EXPECT_TRUE(Vfs.Exists("/Game/inside.txt"));
    EXPECT_FALSE(Vfs.Exists("/Game/../outside.txt"));
    EXPECT_FALSE(Vfs.Exists("/Game/sub/../../outside.txt"));
    TArray<uint8> Data;
    EXPECT_FALSE(Vfs.ReadAll("/Game/../outside.txt", Data));
}

TEST(Vfs, HigherPriorityMountOverrides) {
    FVirtualFileSystem Vfs;
    auto Base = MakeMemory();
    auto Patch = MakeMemory();
    Base->AddTextFile("/f.txt", "base");
    Base->AddTextFile("/only_base.txt", "b");
    Patch->AddTextFile("/f.txt", "patched");
    Vfs.Mount("/Game", Base, 0);
    Vfs.Mount("/Game", Patch, 10);
    LString Text;
    ASSERT_TRUE(Vfs.ReadAllText("/Game/f.txt", Text));
    EXPECT_EQ(Text, "patched");
    ASSERT_TRUE(Vfs.ReadAllText("/Game/only_base.txt", Text));
    EXPECT_EQ(Text, "b");
}

TEST(Vfs, EqualPriorityLaterMountWins) {
    FVirtualFileSystem Vfs;
    auto First = MakeMemory();
    auto Second = MakeMemory();
    First->AddTextFile("/f", "first");
    Second->AddTextFile("/f", "second");
    Vfs.Mount("/Game", First);
    Vfs.Mount("/Game", Second);
    LString Text;
    ASSERT_TRUE(Vfs.ReadAllText("/Game/f", Text));
    EXPECT_EQ(Text, "second");
}

TEST(Vfs, LowerPriorityMountedLaterDoesNotWin) {
    FVirtualFileSystem Vfs;
    auto High = MakeMemory();
    auto Low = MakeMemory();
    High->AddTextFile("/f", "high");
    Low->AddTextFile("/f", "low");
    Vfs.Mount("/Game", High, 5);
    Vfs.Mount("/Game", Low, 1);
    LString Text;
    ASSERT_TRUE(Vfs.ReadAllText("/Game/f", Text));
    EXPECT_EQ(Text, "high");
}

TEST(Vfs, DifferentMountPointsAreIndependent) {
    FVirtualFileSystem Vfs;
    auto A = MakeMemory();
    auto B = MakeMemory();
    A->AddTextFile("/f", "a");
    B->AddTextFile("/f", "b");
    Vfs.Mount("/Engine", A);
    Vfs.Mount("/Game", B);
    LString Text;
    Vfs.ReadAllText("/Engine/f", Text);
    EXPECT_EQ(Text, "a");
    Vfs.ReadAllText("/Game/f", Text);
    EXPECT_EQ(Text, "b");
}

TEST(Vfs, NestedMountPointsBothWork) {
    FVirtualFileSystem Vfs;
    auto Outer = MakeMemory();
    auto Inner = MakeMemory();
    Outer->AddTextFile("/Maps/a.txt", "outer");
    Inner->AddTextFile("/b.txt", "inner");
    Vfs.Mount("/Game", Outer);
    Vfs.Mount("/Game/Maps", Inner);
    EXPECT_TRUE(Vfs.Exists("/Game/Maps/a.txt"));
    EXPECT_TRUE(Vfs.Exists("/Game/Maps/b.txt"));
}

TEST(Vfs, UnmountRemovesAllAtMountPoint) {
    FVirtualFileSystem Vfs;
    auto Memory = MakeMemory();
    Memory->AddTextFile("/f", "x");
    Vfs.Mount("/Game", Memory);
    Vfs.Mount("/Game", MakeMemory());
    EXPECT_EQ(Vfs.NumMounts(), 2);
    EXPECT_EQ(Vfs.Unmount("/Game"), 2);
    EXPECT_EQ(Vfs.NumMounts(), 0);
    EXPECT_FALSE(Vfs.Exists("/Game/f"));
}

TEST(Vfs, UnmountSpecificProviderOnly) {
    FVirtualFileSystem Vfs;
    auto Base = MakeMemory();
    auto Patch = MakeMemory();
    Base->AddTextFile("/f", "base");
    Patch->AddTextFile("/f", "patch");
    Vfs.Mount("/Game", Base, 0);
    Vfs.Mount("/Game", Patch, 1);
    EXPECT_EQ(Vfs.Unmount("/Game", TSharedPtr<IMountProvider>(Patch)), 1);
    LString Text;
    ASSERT_TRUE(Vfs.ReadAllText("/Game/f", Text));
    EXPECT_EQ(Text, "base");
}

TEST(Vfs, UnmountUnknownReturnsZero) {
    FVirtualFileSystem Vfs;
    EXPECT_EQ(Vfs.Unmount("/Nothing"), 0);
    EXPECT_EQ(Vfs.Unmount(""), 0);
}

TEST(Vfs, WriteGoesToBestWritableMount) {
    FVirtualFileSystem Vfs;
    FTempDir Dir;
    FPlatformFile::CreateDirectory(Dir.File("ro"));
    FPlatformFile::CreateDirectory(Dir.File("rw"));
    ASSERT_TRUE(Vfs.MountDirectory("/Game", Dir.File("ro"), false, 100));  // read-only, strongest
    ASSERT_TRUE(Vfs.MountDirectory("/Game", Dir.File("rw"), true, 1));
    ASSERT_TRUE(Vfs.WriteText("/Game/new.txt", "written"));
    EXPECT_FALSE(FPlatformFile::FileExists(Dir.File("ro/new.txt")));
    EXPECT_TRUE(FPlatformFile::FileExists(Dir.File("rw/new.txt")));
    LString Text;
    ASSERT_TRUE(Vfs.ReadAllText("/Game/new.txt", Text));
    EXPECT_EQ(Text, "written");
}

TEST(Vfs, WriteFailsWhenNothingWritable) {
    FVirtualFileSystem Vfs;
    FTempDir Dir;
    Vfs.MountDirectory("/Game", Dir.GetPath(), false);
    EXPECT_FALSE(Vfs.WriteText("/Game/x.txt", "x"));
    EXPECT_FALSE(Vfs.WriteText("/Unmounted/x.txt", "x"));
}

TEST(Vfs, RemoveDeletesFromWritableMount) {
    FVirtualFileSystem Vfs;
    auto Memory = MakeMemory();
    Memory->AddTextFile("/f", "x");
    Vfs.Mount("/Game", Memory);
    EXPECT_TRUE(Vfs.Remove("/Game/f"));
    EXPECT_FALSE(Vfs.Exists("/Game/f"));
    EXPECT_FALSE(Vfs.Remove("/Game/f"));
}

TEST(Vfs, RemoveSkipsReadOnlyMounts) {
    FVirtualFileSystem Vfs;
    FTempDir Dir;
    FPlatformFile::WriteStringToFile(Dir.File("f"), "x");
    Vfs.MountDirectory("/Game", Dir.GetPath(), false);
    EXPECT_FALSE(Vfs.Remove("/Game/f"));
    EXPECT_TRUE(FPlatformFile::FileExists(Dir.File("f")));
}

TEST(Vfs, ListMergesMountsAndHidesOverriddenDuplicates) {
    FVirtualFileSystem Vfs;
    auto Base = MakeMemory();
    auto Patch = MakeMemory();
    Base->AddTextFile("/a.txt", "base");
    Base->AddTextFile("/b.txt", "base");
    Patch->AddTextFile("/b.txt", "patch!");
    Patch->AddTextFile("/c.txt", "patch");
    Vfs.Mount("/Game", Base, 0);
    Vfs.Mount("/Game", Patch, 5);
    TArray<FVfsEntry> Entries;
    ASSERT_TRUE(Vfs.List("/Game", Entries));
    ASSERT_EQ(Entries.Num(), 3);
    EXPECT_EQ(Entries[0].Name, "a.txt");
    EXPECT_EQ(Entries[1].Name, "b.txt");
    EXPECT_EQ(Entries[1].Size, 6);  // from the higher priority mount
    EXPECT_EQ(Entries[2].Name, "c.txt");
}

TEST(Vfs, ListRootShowsMountPoints) {
    FVirtualFileSystem Vfs;
    Vfs.Mount("/Game", MakeMemory());
    Vfs.Mount("/Engine", MakeMemory());
    Vfs.Mount("/Game/Maps", MakeMemory());
    TArray<FVfsEntry> Entries;
    ASSERT_TRUE(Vfs.List("/", Entries));
    ASSERT_EQ(Entries.Num(), 2);
    EXPECT_EQ(Entries[0].Name, "Engine");
    EXPECT_TRUE(Entries[0].bIsDirectory);
    EXPECT_EQ(Entries[1].Name, "Game");
}

TEST(Vfs, ListShowsNestedMountPointInsideParentMount) {
    FVirtualFileSystem Vfs;
    auto Outer = MakeMemory();
    Outer->AddTextFile("/a.txt", "x");
    Vfs.Mount("/Game", Outer);
    Vfs.Mount("/Game/Maps/Extra", MakeMemory());
    TArray<FVfsEntry> Entries;
    ASSERT_TRUE(Vfs.List("/Game", Entries));
    ASSERT_EQ(Entries.Num(), 2);
    EXPECT_EQ(Entries[0].Name, "Maps");
    EXPECT_TRUE(Entries[0].bIsDirectory);
    EXPECT_EQ(Entries[1].Name, "a.txt");
}

TEST(Vfs, ListMissingFolderFails) {
    FVirtualFileSystem Vfs;
    Vfs.Mount("/Game", MakeMemory());
    TArray<FVfsEntry> Entries;
    EXPECT_FALSE(Vfs.List("/Game/nope", Entries));
    EXPECT_FALSE(Vfs.List("/Other", Entries));
}

TEST(Vfs, VirtualParentsOfMountPointsAreDirectories) {
    FVirtualFileSystem Vfs;
    Vfs.Mount("/Game/Maps", MakeMemory());
    EXPECT_TRUE(Vfs.IsDirectory("/"));
    EXPECT_TRUE(Vfs.IsDirectory("/Game"));
    EXPECT_TRUE(Vfs.Exists("/Game"));
    EXPECT_TRUE(Vfs.IsDirectory("/Game/Maps"));
    EXPECT_FALSE(Vfs.IsDirectory("/Other"));
}

TEST(Vfs, OpenReadThroughMount) {
    FVirtualFileSystem Vfs;
    auto Memory = MakeMemory();
    Memory->AddTextFile("/f", "abcdef");
    Vfs.Mount("/Game", Memory);
    TUniquePtr<IFileReader> Reader = Vfs.OpenRead("/Game/f");
    ASSERT_TRUE(Reader != nullptr);
    EXPECT_TRUE(Reader->Seek(2));
    char Buffer[3] = {};
    EXPECT_EQ(Reader->Read(Buffer, 2), 2);
    EXPECT_EQ(std::memcmp(Buffer, "cd", 2), 0);
}

TEST(Vfs, ResolveDiskPath) {
    FTempDir Dir;
    FPlatformFile::WriteStringToFile(Dir.File("f.txt"), "x");
    FVirtualFileSystem Vfs;
    Vfs.MountDirectory("/Game", Dir.GetPath());
    Vfs.Mount("/Mem", MakeMemory());
    LString Path;
    ASSERT_TRUE(Vfs.ResolveDiskPath("/Game/f.txt", Path));
    EXPECT_EQ(Path, Dir.File("f.txt"));
    EXPECT_FALSE(Vfs.ResolveDiskPath("/Game/missing.txt", Path));
    EXPECT_FALSE(Vfs.ResolveDiskPath("/Mem/anything", Path));
}

TEST(Vfs, DiskOverlayOnMemory) {
    FTempDir Dir;
    FPlatformFile::WriteStringToFile(Dir.File("f.txt"), "from disk");
    auto Memory = MakeMemory();
    Memory->AddTextFile("/f.txt", "from memory");
    Memory->AddTextFile("/g.txt", "only memory");
    FVirtualFileSystem Vfs;
    Vfs.Mount("/Game", Memory, 0);
    Vfs.MountDirectory("/Game", Dir.GetPath(), false, 1);
    LString Text;
    Vfs.ReadAllText("/Game/f.txt", Text);
    EXPECT_EQ(Text, "from disk");
    Vfs.ReadAllText("/Game/g.txt", Text);
    EXPECT_EQ(Text, "only memory");
}

TEST(Vfs, GlobalInstanceIsShared) {
    EXPECT_EQ(&FVirtualFileSystem::Get(), &FVirtualFileSystem::Get());
}

TEST(Vfs, ConcurrentReadsAndMounts) {
    FVirtualFileSystem Vfs;
    auto Memory = MakeMemory();
    for (int Index = 0; Index < 50; ++Index) {
        Memory->AddTextFile(LString("/f") + LString::FromInt(Index), "data");
    }
    Vfs.Mount("/Game", Memory);
    std::atomic<int> Failures{0};
    std::vector<std::thread> Threads;
    for (int Thread = 0; Thread < 4; ++Thread) {
        Threads.emplace_back([&] {
            for (int Round = 0; Round < 200; ++Round) {
                LString Text;
                if (!Vfs.ReadAllText(LString("/Game/f") + LString::FromInt(Round % 50), Text) || Text != "data") {
                    Failures.fetch_add(1);
                }
            }
        });
    }
    Threads.emplace_back([&] {
        for (int Round = 0; Round < 100; ++Round) {
            auto Extra = std::make_shared<FMemoryMountProvider>();
            Vfs.Mount("/Extra", Extra);
            Vfs.Unmount("/Extra");
        }
    });
    for (std::thread& Thread : Threads) {
        Thread.join();
    }
    EXPECT_EQ(Failures.load(), 0);
}
