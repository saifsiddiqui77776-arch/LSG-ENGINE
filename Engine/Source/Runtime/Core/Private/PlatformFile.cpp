#include "Files/PlatformFile.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <system_error>

#include <unistd.h>

namespace fs = std::filesystem;

namespace {

LString ParentOf(const LString& Path) {
    const fs::path Parent = fs::path(*Path).parent_path();
    return LString(Parent.string().c_str());
}

}  // namespace

bool FPlatformFile::FileExists(const LString& Path) {
    std::error_code Error;
    return fs::is_regular_file(*Path, Error);
}

bool FPlatformFile::DirectoryExists(const LString& Path) {
    std::error_code Error;
    return fs::is_directory(*Path, Error);
}

int64 FPlatformFile::FileSize(const LString& Path) {
    std::error_code Error;
    if (!fs::is_regular_file(*Path, Error)) {
        return -1;
    }
    const auto Size = fs::file_size(*Path, Error);
    return Error ? -1 : static_cast<int64>(Size);
}

bool FPlatformFile::ReadFile(const LString& Path, TArray<uint8>& OutData) {
    OutData.Reset();
    const int64 Size = FileSize(Path);
    if (Size < 0 || Size >= INT32_MAX) {
        return false;
    }
    std::FILE* File = std::fopen(*Path, "rb");
    if (File == nullptr) {
        return false;
    }
    OutData.SetNum(static_cast<int32>(Size));
    const std::size_t Read =
        Size > 0 ? std::fread(OutData.GetData(), 1, static_cast<std::size_t>(Size), File) : 0;
    std::fclose(File);
    if (static_cast<int64>(Read) != Size) {
        OutData.Reset();
        return false;
    }
    return true;
}

bool FPlatformFile::ReadFileToString(const LString& Path, LString& OutText) {
    TArray<uint8> Bytes;
    if (!ReadFile(Path, Bytes)) {
        OutText.Reset();
        return false;
    }
    OutText = LString(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num());
    return true;
}

bool FPlatformFile::WriteFile(const LString& Path, const uint8* Data, int64 Size) {
    if (Size < 0 || (Size > 0 && Data == nullptr) || Path.IsEmpty()) {
        return false;
    }
    const LString Parent = ParentOf(Path);
    if (!Parent.IsEmpty() && !CreateDirectory(Parent, true)) {
        return false;
    }
    static std::atomic<uint32> Counter{0};
    const LString Temp = Path + ".tmp" + LString::FromInt(static_cast<int64>(::getpid())) + "_" +
                         LString::FromInt(static_cast<int64>(Counter.fetch_add(1)));
    std::FILE* File = std::fopen(*Temp, "wb");
    if (File == nullptr) {
        return false;
    }
    bool bOk = Size == 0 || std::fwrite(Data, 1, static_cast<std::size_t>(Size), File) == static_cast<std::size_t>(Size);
    bOk = bOk && std::fflush(File) == 0 && ::fsync(::fileno(File)) == 0;
    bOk = (std::fclose(File) == 0) && bOk;
    if (bOk) {
        std::error_code Error;
        fs::rename(*Temp, *Path, Error);
        bOk = !Error;
    }
    if (!bOk) {
        std::remove(*Temp);
    }
    return bOk;
}

bool FPlatformFile::WriteFile(const LString& Path, const TArray<uint8>& Data) {
    return WriteFile(Path, Data.GetData(), Data.Num());
}

bool FPlatformFile::WriteStringToFile(const LString& Path, const LString& Text) {
    return WriteFile(Path, reinterpret_cast<const uint8*>(*Text), Text.Len());
}

bool FPlatformFile::RemoveFile(const LString& Path) {
    std::error_code Error;
    if (!fs::is_regular_file(*Path, Error)) {
        return false;
    }
    return fs::remove(*Path, Error) && !Error;
}

bool FPlatformFile::RemoveDirectory(const LString& Path, bool bRecursive) {
    std::error_code Error;
    if (!fs::is_directory(*Path, Error)) {
        return false;
    }
    if (bRecursive) {
        fs::remove_all(*Path, Error);
        return !Error;
    }
    return fs::remove(*Path, Error) && !Error;
}

bool FPlatformFile::CreateDirectory(const LString& Path, bool bCreateParents) {
    if (Path.IsEmpty()) {
        return false;
    }
    std::error_code Error;
    if (fs::is_directory(*Path, Error)) {
        return true;
    }
    if (bCreateParents) {
        fs::create_directories(*Path, Error);
    } else {
        fs::create_directory(*Path, Error);
    }
    return !Error && fs::is_directory(*Path, Error);
}

bool FPlatformFile::Rename(const LString& From, const LString& To) {
    std::error_code Error;
    fs::rename(*From, *To, Error);
    return !Error;
}

bool FPlatformFile::ListDirectory(const LString& Path, TArray<FDirectoryEntry>& OutEntries) {
    OutEntries.Reset();
    std::error_code Error;
    if (!fs::is_directory(*Path, Error)) {
        return false;
    }
    fs::directory_iterator It(*Path, Error);
    if (Error) {
        return false;
    }
    for (const fs::directory_iterator End; It != End; It.increment(Error)) {
        if (Error) {
            break;
        }
        std::error_code EntryError;
        FDirectoryEntry Entry;
        Entry.Name = LString(It->path().filename().string().c_str());
        Entry.bIsDirectory = It->is_directory(EntryError);
        if (!Entry.bIsDirectory && It->is_regular_file(EntryError)) {
            const auto Size = It->file_size(EntryError);
            Entry.Size = EntryError ? 0 : static_cast<int64>(Size);
        }
        OutEntries.Add(Entry);
    }
    OutEntries.Sort([](const FDirectoryEntry& A, const FDirectoryEntry& B) { return A.Name < B.Name; });
    return !Error;
}

LString FPlatformFile::CombinePaths(const LString& A, const LString& B) {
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

LString FPlatformFile::GetTempDirectory() {
    if (const char* Env = std::getenv("TMPDIR")) {
        if (Env[0] != '\0') {
            return LString(Env);
        }
    }
#if defined(__ANDROID__)
    return LString("/data/local/tmp");
#else
    return LString("/tmp");
#endif
}
