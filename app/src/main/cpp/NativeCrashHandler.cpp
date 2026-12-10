#include "NativeCrashHandler.h"

#include <android/log.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <unwind.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "CrashReport.h"

namespace {

constexpr int MaxFrames = 48;
constexpr std::size_t AltStackSize = 64 * 1024;

// Accessed from a signal handler: fixed buffers only, no allocation.
alignas(16) unsigned char AlternateStack[AltStackSize];
char CrashDirectory[260] = {};
char CrashFilePath[300] = {};
char ReportedFilePath[320] = {};

struct FFrameBuffer {
    void* Frames[MaxFrames] = {};
    int Count = 0;
};

_Unwind_Reason_Code CollectFrame(_Unwind_Context* Context, void* Data) {
    auto* Buffer = static_cast<FFrameBuffer*>(Data);
    if (Buffer->Count >= MaxFrames) return _URC_END_OF_STACK;
    const auto Ip = static_cast<std::uintptr_t>(_Unwind_GetIP(Context));
    if (Ip != 0) Buffer->Frames[Buffer->Count++] = reinterpret_cast<void*>(Ip);
    return _URC_NO_REASON;
}

void WriteAll(int Fd, const char* Data, std::size_t Size) {
    while (Size > 0) {
        const ssize_t Written = write(Fd, Data, Size);
        if (Written <= 0) return;
        Data += Written;
        Size -= static_cast<std::size_t>(Written);
    }
}

[[noreturn]] void CrashHandler(int Signal, siginfo_t* Info, void*) {
    if (CrashFilePath[0] != '\0') {
        const int Fd = open(CrashFilePath, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
        if (Fd >= 0) {
            char Line[192] = {};
            CrashReport::FormatHeader(
                Line, sizeof(Line), Signal, Info != nullptr ? Info->si_code : 0,
                reinterpret_cast<std::uintptr_t>(Info != nullptr ? Info->si_addr : nullptr),
                static_cast<std::int64_t>(getpid()),
                static_cast<std::int64_t>(syscall(SYS_gettid)));
            WriteAll(Fd, Line, std::strlen(Line));

            constexpr const char FrameHeader[] = "frames:\n";
            WriteAll(Fd, FrameHeader, sizeof(FrameHeader) - 1);

            FFrameBuffer Buffer;
            (void)_Unwind_Backtrace(CollectFrame, &Buffer);
            for (int Index = 0; Index < Buffer.Count; ++Index) {
                CrashReport::FormatFrame(Line, sizeof(Line),
                                         reinterpret_cast<std::uintptr_t>(Buffer.Frames[Index]));
                WriteAll(Fd, Line, std::strlen(Line));
            }
            (void)fsync(Fd);
            (void)close(Fd);
        }
    }

    // Restore the default action so the platform tombstone/debugger still runs.
    (void)signal(Signal, SIG_DFL);
    (void)kill(getpid(), Signal);
    _exit(128 + Signal);
}

void MakeCrashPaths(const char* FilesDir) {
    CrashReport::FormatPath(CrashDirectory, sizeof(CrashDirectory), FilesDir, "crash");
    CrashReport::FormatPath(CrashFilePath, sizeof(CrashFilePath), FilesDir,
                            "crash/native-crash.txt");
    CrashReport::FormatPath(ReportedFilePath, sizeof(ReportedFilePath), FilesDir,
                            "crash/native-crash-reported.txt");
}

}  // namespace

void InstallNativeCrashHandler(const char* FilesDir) {
    if (FilesDir == nullptr || FilesDir[0] == '\0') return;
    MakeCrashPaths(FilesDir);
    (void)mkdir(CrashDirectory, 0700);

    stack_t Stack = {};
    Stack.ss_sp = AlternateStack;
    Stack.ss_size = sizeof(AlternateStack);
    (void)sigaltstack(&Stack, nullptr);

    struct sigaction Action = {};
    Action.sa_sigaction = CrashHandler;
    Action.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESETHAND;
    (void)sigemptyset(&Action.sa_mask);
    constexpr int Signals[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT};
    for (const int Signal : Signals) (void)sigaction(Signal, &Action, nullptr);
    __android_log_print(ANDROID_LOG_INFO, "LSG", "Native crash handler writes to %s",
                        CrashFilePath);
}

void ReportPreviousNativeCrash(const char* FilesDir) {
    if (FilesDir == nullptr || FilesDir[0] == '\0') return;
    MakeCrashPaths(FilesDir);
    const int Fd = open(CrashFilePath, O_RDONLY | O_CLOEXEC);
    if (Fd < 0) return;

    char Buffer[4096] = {};
    const ssize_t Read = read(Fd, Buffer, sizeof(Buffer) - 1);
    (void)close(Fd);
    if (Read <= 0) {
        // Keep an empty file from being reported forever.
        (void)unlink(CrashFilePath);
        return;
    }
    __android_log_print(ANDROID_LOG_ERROR, "LSG", "Previous native crash:\n%.*s",
                        static_cast<int>(Read), Buffer);
    (void)std::rename(CrashFilePath, ReportedFilePath);
}