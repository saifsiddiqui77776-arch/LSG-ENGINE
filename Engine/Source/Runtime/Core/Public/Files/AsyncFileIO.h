#pragma once

#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

#include "Containers/Array.h"
#include "Containers/LString.h"
#include "CoreTypes.h"
#include "Files/VirtualFileSystem.h"
#include "Templates/SmartPointers.h"

enum class EAsyncIOPriority : uint8 { High = 0, Normal = 1, Low = 2 };

enum class EAsyncIOStatus : uint8 {
    Pending,    ///< queued, not started
    Running,    ///< a file thread works on it
    Succeeded,  ///< finished, data is valid (reads)
    Failed,     ///< the file could not be read or written
    Canceled    ///< canceled before it started
};

class FAsyncFileRequest;
/** Called on a file I/O thread once the request is done (also for failed and canceled ones). */
using FAsyncFileCallback = std::function<void(FAsyncFileRequest&)>;

/** One read or write request. Created by FAsyncFileIO and shared through TSharedPtr. */
class FAsyncFileRequest {
public:
    EAsyncIOStatus GetStatus() const { return Status.load(std::memory_order_acquire); }
    bool IsDone() const {
        const EAsyncIOStatus Current = GetStatus();
        return Current == EAsyncIOStatus::Succeeded || Current == EAsyncIOStatus::Failed ||
               Current == EAsyncIOStatus::Canceled;
    }
    bool IsSuccessful() const { return GetStatus() == EAsyncIOStatus::Succeeded; }

    /** Waits until the request is done or the timeout passes (negative = wait forever).
     *  Returns true when it is done. */
    bool Wait(double TimeoutSeconds = -1.0);

    /** Stops the request if it has not started yet. Returns true when it was canceled. */
    bool Cancel();

    /** The bytes read. Only valid after IsDone(); empty for writes and failed requests. */
    const TArray<uint8>& GetData() const { return Data; }
    const LString& GetPath() const { return Path; }
    bool IsWrite() const { return bWrite; }
    /** Bytes read or written (valid when Succeeded). */
    int64 GetBytesTransferred() const { return BytesTransferred; }

private:
    friend class FAsyncFileIO;

    bool TryStart();
    void Finish(EAsyncIOStatus FinalStatus);

    LString Path;
    bool bWrite = false;
    int64 Offset = 0;
    int64 Length = -1;
    EAsyncIOPriority Priority = EAsyncIOPriority::Normal;
    TArray<uint8> Data;
    int64 BytesTransferred = 0;
    FAsyncFileCallback OnDone;

    std::atomic<EAsyncIOStatus> Status{EAsyncIOStatus::Pending};
    std::mutex Mutex;
    std::condition_variable Cv;
};

using FAsyncFileHandle = TSharedPtr<FAsyncFileRequest>;

/**
 * Reads and writes files through a FVirtualFileSystem on a few dedicated I/O threads, so that
 * blocking disk access never stalls the job system or the game thread. Requests of the same
 * priority run in the order they were made.
 *
 * The destructor cancels everything that has not started, waits for running requests and calls
 * their callbacks. All member functions are thread-safe.
 */
class FAsyncFileIO {
public:
    explicit FAsyncFileIO(FVirtualFileSystem& InFileSystem, int32 NumThreads = 2);
    ~FAsyncFileIO();

    FAsyncFileIO(const FAsyncFileIO&) = delete;
    FAsyncFileIO& operator=(const FAsyncFileIO&) = delete;

    /** Reads a whole file, or Length bytes starting at Offset (Length < 0 = until the end). */
    FAsyncFileHandle ReadAsync(const LString& VirtualPath, FAsyncFileCallback OnDone = nullptr,
                               EAsyncIOPriority Priority = EAsyncIOPriority::Normal, int64 Offset = 0,
                               int64 Length = -1);

    /** Writes a whole file (through FVirtualFileSystem::Write). The data is moved into the request. */
    FAsyncFileHandle WriteAsync(const LString& VirtualPath, TArray<uint8> Data, FAsyncFileCallback OnDone = nullptr,
                                EAsyncIOPriority Priority = EAsyncIOPriority::Normal);

    /** Blocks until no request is queued or running. */
    void WaitForAll();

    /** Requests that are queued or running. */
    int32 GetNumPending() const { return Pending.load(); }
    int32 GetNumThreads() const { return static_cast<int32>(Threads.size()); }

private:
    FAsyncFileHandle Enqueue(FAsyncFileHandle Request);
    void ThreadMain();
    void Execute(FAsyncFileRequest& Request);

    FVirtualFileSystem& FileSystem;
    std::mutex QueueMutex;
    std::condition_variable QueueCv;
    std::deque<FAsyncFileHandle> Queues[3];
    bool bShuttingDown = false;
    std::vector<std::thread> Threads;
    std::atomic<int32> Pending{0};

    std::mutex IdleMutex;
    std::condition_variable IdleCv;
};
