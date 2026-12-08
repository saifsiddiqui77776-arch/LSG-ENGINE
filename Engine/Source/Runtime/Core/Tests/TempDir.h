#pragma once

#include <unistd.h>

#include <atomic>

#include "Files/PlatformFile.h"

/** Creates a unique empty folder for one test and deletes it (with contents) afterwards. */
class FTempDir {
public:
    FTempDir() {
        static std::atomic<int> Counter{0};
        Path = FPlatformFile::CombinePaths(
            FPlatformFile::GetTempDirectory(),
            "lsgtest_" + LString::FromInt(static_cast<int64>(::getpid())) + "_" + LString::FromInt(Counter.fetch_add(1)));
        FPlatformFile::RemoveDirectory(Path, true);
        FPlatformFile::CreateDirectory(Path, true);
    }
    ~FTempDir() { FPlatformFile::RemoveDirectory(Path, true); }

    FTempDir(const FTempDir&) = delete;
    FTempDir& operator=(const FTempDir&) = delete;

    const LString& GetPath() const { return Path; }
    LString File(const char* Relative) const { return FPlatformFile::CombinePaths(Path, Relative); }

private:
    LString Path;
};
