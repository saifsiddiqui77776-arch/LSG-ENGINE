#include <gtest/gtest.h>

#include <cstring>

#include "Files/PlatformFile.h"
#include "TempDir.h"

TEST(PlatformFile, WriteThenReadBytes) {
    FTempDir Dir;
    const LString Path = Dir.File("data.bin");
    TArray<uint8> Bytes;
    for (int32 Index = 0; Index < 1000; ++Index) {
        Bytes.Add(static_cast<uint8>(Index * 7));
    }
    ASSERT_TRUE(FPlatformFile::WriteFile(Path, Bytes));
    TArray<uint8> Loaded;
    ASSERT_TRUE(FPlatformFile::ReadFile(Path, Loaded));
    ASSERT_EQ(Loaded.Num(), 1000);
    for (int32 Index = 0; Index < 1000; ++Index) {
        ASSERT_EQ(Loaded[Index], Bytes[Index]);
    }
}

TEST(PlatformFile, WriteThenReadString) {
    FTempDir Dir;
    const LString Path = Dir.File("note.txt");
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Path, "hello\nworld"));
    LString Text;
    ASSERT_TRUE(FPlatformFile::ReadFileToString(Path, Text));
    EXPECT_EQ(Text, "hello\nworld");
}

TEST(PlatformFile, EmptyFileRoundTrip) {
    FTempDir Dir;
    const LString Path = Dir.File("empty.bin");
    ASSERT_TRUE(FPlatformFile::WriteFile(Path, nullptr, 0));
    EXPECT_TRUE(FPlatformFile::FileExists(Path));
    EXPECT_EQ(FPlatformFile::FileSize(Path), 0);
    TArray<uint8> Loaded;
    Loaded.Add(1);
    EXPECT_TRUE(FPlatformFile::ReadFile(Path, Loaded));
    EXPECT_EQ(Loaded.Num(), 0);
}

TEST(PlatformFile, BinaryDataWithZeroBytes) {
    FTempDir Dir;
    const uint8 Raw[] = {0, 1, 0, 2, 0, 0, 255};
    ASSERT_TRUE(FPlatformFile::WriteFile(Dir.File("z.bin"), Raw, 7));
    TArray<uint8> Loaded;
    ASSERT_TRUE(FPlatformFile::ReadFile(Dir.File("z.bin"), Loaded));
    ASSERT_EQ(Loaded.Num(), 7);
    EXPECT_EQ(Loaded[6], 255);
    EXPECT_EQ(Loaded[2], 0);
}

TEST(PlatformFile, WriteCreatesParentFolders) {
    FTempDir Dir;
    const LString Path = Dir.File("a/b/c/file.txt");
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Path, "x"));
    EXPECT_TRUE(FPlatformFile::DirectoryExists(Dir.File("a/b/c")));
    EXPECT_TRUE(FPlatformFile::FileExists(Path));
}

TEST(PlatformFile, WriteReplacesExistingFile) {
    FTempDir Dir;
    const LString Path = Dir.File("f.txt");
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Path, "a long first version"));
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Path, "short"));
    LString Text;
    ASSERT_TRUE(FPlatformFile::ReadFileToString(Path, Text));
    EXPECT_EQ(Text, "short");
}

TEST(PlatformFile, WriteLeavesNoTemporaryFiles) {
    FTempDir Dir;
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Dir.File("only.txt"), "x"));
    TArray<FDirectoryEntry> Entries;
    ASSERT_TRUE(FPlatformFile::ListDirectory(Dir.GetPath(), Entries));
    ASSERT_EQ(Entries.Num(), 1);
    EXPECT_EQ(Entries[0].Name, "only.txt");
}

TEST(PlatformFile, WriteFailsForEmptyPathAndBadArguments) {
    EXPECT_FALSE(FPlatformFile::WriteFile("", nullptr, 0));
    FTempDir Dir;
    EXPECT_FALSE(FPlatformFile::WriteFile(Dir.File("f"), nullptr, 5));
    EXPECT_FALSE(FPlatformFile::WriteFile(Dir.File("f"), reinterpret_cast<const uint8*>("x"), -1));
}

TEST(PlatformFile, WriteFailsWhenParentIsAFile) {
    FTempDir Dir;
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Dir.File("file"), "x"));
    EXPECT_FALSE(FPlatformFile::WriteStringToFile(Dir.File("file/child.txt"), "y"));
}

TEST(PlatformFile, ReadMissingFileFails) {
    FTempDir Dir;
    TArray<uint8> Loaded;
    Loaded.Add(1);
    EXPECT_FALSE(FPlatformFile::ReadFile(Dir.File("missing"), Loaded));
    EXPECT_EQ(Loaded.Num(), 0);
    LString Text = "old";
    EXPECT_FALSE(FPlatformFile::ReadFileToString(Dir.File("missing"), Text));
    EXPECT_TRUE(Text.IsEmpty());
}

TEST(PlatformFile, ReadDirectoryAsFileFails) {
    FTempDir Dir;
    TArray<uint8> Loaded;
    EXPECT_FALSE(FPlatformFile::ReadFile(Dir.GetPath(), Loaded));
}

TEST(PlatformFile, ExistsChecksDistinguishFilesAndFolders) {
    FTempDir Dir;
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Dir.File("f.txt"), "x"));
    EXPECT_TRUE(FPlatformFile::FileExists(Dir.File("f.txt")));
    EXPECT_FALSE(FPlatformFile::DirectoryExists(Dir.File("f.txt")));
    EXPECT_TRUE(FPlatformFile::DirectoryExists(Dir.GetPath()));
    EXPECT_FALSE(FPlatformFile::FileExists(Dir.GetPath()));
    EXPECT_FALSE(FPlatformFile::FileExists(Dir.File("nope")));
    EXPECT_FALSE(FPlatformFile::DirectoryExists(Dir.File("nope")));
}

TEST(PlatformFile, FileSizeIsMinusOneForMissing) {
    FTempDir Dir;
    EXPECT_EQ(FPlatformFile::FileSize(Dir.File("nope")), -1);
    EXPECT_EQ(FPlatformFile::FileSize(Dir.GetPath()), -1);
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Dir.File("five"), "12345"));
    EXPECT_EQ(FPlatformFile::FileSize(Dir.File("five")), 5);
}

TEST(PlatformFile, RemoveFile) {
    FTempDir Dir;
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Dir.File("f"), "x"));
    EXPECT_TRUE(FPlatformFile::RemoveFile(Dir.File("f")));
    EXPECT_FALSE(FPlatformFile::FileExists(Dir.File("f")));
    EXPECT_FALSE(FPlatformFile::RemoveFile(Dir.File("f")));
    EXPECT_FALSE(FPlatformFile::RemoveFile(Dir.GetPath()));  // not a file
}

TEST(PlatformFile, CreateAndRemoveDirectory) {
    FTempDir Dir;
    EXPECT_TRUE(FPlatformFile::CreateDirectory(Dir.File("x/y"), true));
    EXPECT_TRUE(FPlatformFile::DirectoryExists(Dir.File("x/y")));
    EXPECT_TRUE(FPlatformFile::CreateDirectory(Dir.File("x/y"), true));  // already there
    EXPECT_FALSE(FPlatformFile::RemoveDirectory(Dir.File("x"), false));  // not empty
    EXPECT_TRUE(FPlatformFile::RemoveDirectory(Dir.File("x/y"), false));
    EXPECT_TRUE(FPlatformFile::RemoveDirectory(Dir.File("x"), false));
    EXPECT_FALSE(FPlatformFile::RemoveDirectory(Dir.File("x"), false));  // already gone
}

TEST(PlatformFile, CreateDirectoryWithoutParentsFailsWhenParentMissing) {
    FTempDir Dir;
    EXPECT_FALSE(FPlatformFile::CreateDirectory(Dir.File("p/q"), false));
    EXPECT_TRUE(FPlatformFile::CreateDirectory(Dir.File("p"), false));
    EXPECT_TRUE(FPlatformFile::CreateDirectory(Dir.File("p/q"), false));
}

TEST(PlatformFile, CreateDirectoryEmptyPathFails) {
    EXPECT_FALSE(FPlatformFile::CreateDirectory(""));
}

TEST(PlatformFile, RemoveDirectoryRecursive) {
    FTempDir Dir;
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Dir.File("t/a/b.txt"), "x"));
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Dir.File("t/c.txt"), "y"));
    EXPECT_TRUE(FPlatformFile::RemoveDirectory(Dir.File("t"), true));
    EXPECT_FALSE(FPlatformFile::DirectoryExists(Dir.File("t")));
}

TEST(PlatformFile, RemoveDirectoryOnFileFails) {
    FTempDir Dir;
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Dir.File("f"), "x"));
    EXPECT_FALSE(FPlatformFile::RemoveDirectory(Dir.File("f"), true));
    EXPECT_TRUE(FPlatformFile::FileExists(Dir.File("f")));
}

TEST(PlatformFile, RenameMovesFile) {
    FTempDir Dir;
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Dir.File("a"), "data"));
    EXPECT_TRUE(FPlatformFile::Rename(Dir.File("a"), Dir.File("b")));
    EXPECT_FALSE(FPlatformFile::FileExists(Dir.File("a")));
    LString Text;
    ASSERT_TRUE(FPlatformFile::ReadFileToString(Dir.File("b"), Text));
    EXPECT_EQ(Text, "data");
    EXPECT_FALSE(FPlatformFile::Rename(Dir.File("missing"), Dir.File("c")));
}

TEST(PlatformFile, ListDirectoryIsSortedAndTyped) {
    FTempDir Dir;
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Dir.File("b.txt"), "12"));
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Dir.File("a.txt"), "1234"));
    ASSERT_TRUE(FPlatformFile::CreateDirectory(Dir.File("sub")));
    TArray<FDirectoryEntry> Entries;
    ASSERT_TRUE(FPlatformFile::ListDirectory(Dir.GetPath(), Entries));
    ASSERT_EQ(Entries.Num(), 3);
    EXPECT_EQ(Entries[0].Name, "a.txt");
    EXPECT_EQ(Entries[0].Size, 4);
    EXPECT_FALSE(Entries[0].bIsDirectory);
    EXPECT_EQ(Entries[1].Name, "b.txt");
    EXPECT_EQ(Entries[2].Name, "sub");
    EXPECT_TRUE(Entries[2].bIsDirectory);
    EXPECT_EQ(Entries[2].Size, 0);
}

TEST(PlatformFile, ListMissingDirectoryFails) {
    FTempDir Dir;
    TArray<FDirectoryEntry> Entries;
    Entries.Add(FDirectoryEntry());
    EXPECT_FALSE(FPlatformFile::ListDirectory(Dir.File("nope"), Entries));
    EXPECT_EQ(Entries.Num(), 0);
}

TEST(PlatformFile, ListEmptyDirectory) {
    FTempDir Dir;
    TArray<FDirectoryEntry> Entries;
    EXPECT_TRUE(FPlatformFile::ListDirectory(Dir.GetPath(), Entries));
    EXPECT_EQ(Entries.Num(), 0);
}

TEST(PlatformFile, CombinePathsUsesOneSlash) {
    EXPECT_EQ(FPlatformFile::CombinePaths("a", "b"), "a/b");
    EXPECT_EQ(FPlatformFile::CombinePaths("a/", "b"), "a/b");
    EXPECT_EQ(FPlatformFile::CombinePaths("a", "/b"), "a/b");
    EXPECT_EQ(FPlatformFile::CombinePaths("a/", "/b"), "a/b");
    EXPECT_EQ(FPlatformFile::CombinePaths("", "b"), "b");
    EXPECT_EQ(FPlatformFile::CombinePaths("a", ""), "a");
}

TEST(PlatformFile, TempDirectoryExists) {
    EXPECT_TRUE(FPlatformFile::DirectoryExists(FPlatformFile::GetTempDirectory()));
}

TEST(PlatformFile, LargeFileRoundTrip) {
    FTempDir Dir;
    TArray<uint8> Bytes;
    Bytes.SetNum(3 * 1024 * 1024);
    for (int32 Index = 0; Index < Bytes.Num(); ++Index) {
        Bytes[Index] = static_cast<uint8>(Index ^ (Index >> 8));
    }
    ASSERT_TRUE(FPlatformFile::WriteFile(Dir.File("big.bin"), Bytes));
    TArray<uint8> Loaded;
    ASSERT_TRUE(FPlatformFile::ReadFile(Dir.File("big.bin"), Loaded));
    ASSERT_EQ(Loaded.Num(), Bytes.Num());
    EXPECT_EQ(std::memcmp(Loaded.GetData(), Bytes.GetData(), static_cast<std::size_t>(Bytes.Num())), 0);
}
