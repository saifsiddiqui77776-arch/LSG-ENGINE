#include "Files/AsyncFileIO.h"

#include <algorithm>
#include <chrono>

#include "Stats.h"

namespace {

DEFINE_STAT_COUNTER(GStatIOReads, "IO.Reads", "IO");
DEFINE_STAT_COUNTER(GStatIOWrites, "IO.Writes", "IO");
DEFINE_STAT_COUNTER(GStatIOBytesRead, "IO.BytesRead", "IO");
DEFINE_STAT_COUNTER(GStatIOBytesWritten, "IO.BytesWritten", "IO");
DEFINE_STAT_COUNTER(GStatIOFailed, "IO.Failed", "IO");

}  // namespace

bool FAsyncFileRequest::Wait(double TimeoutSeconds) {
    std::unique_lock<std::mutex> Lock(Mutex);
    const auto Done = [this] { return IsDone(); };
    if (TimeoutSeconds < 0.0) {
        Cv.wait(Lock, Done);
        return true;
    }
    return Cv.wait_for(Lock, std::chrono::duration<double>(TimeoutSeconds), Done);
}

bool FAsyncFileRequest::Cancel() {
    EAsyncIOStatus Expected = EAsyncIOStatus::Pending;
    if (!Status.compare_exchange_strong(Expected, EAsyncIOStatus::Canceled)) {
        return false;
    }
    { std::lock_guard<std::mutex> Lock(Mutex); }
    Cv.notify_all();
    return true;
}

bool FAsyncFileRequest::TryStart() {
    EAsyncIOStatus Expected = EAsyncIOStatus::Pending;
    return Status.compare_exchange_strong(Expected, EAsyncIOStatus::Running);
}

void FAsyncFileRequest::Finish(EAsyncIOStatus FinalStatus) {
    Status.store(FinalStatus, std::memory_order_release);
    { std::lock_guard<std::mutex> Lock(Mutex); }
    Cv.notify_all();
}

FAsyncFileIO::FAsyncFileIO(FVirtualFileSystem& InFileSystem, int32 NumThreads) : FileSystem(InFileSystem) {
    const int32 Count = std::max(1, NumThreads);
    Threads.reserve(static_cast<std::size_t>(Count));
    for (int32 Index = 0; Index < Count; ++Index) {
        Threads.emplace_back([this] { ThreadMain(); });
    }
}

FAsyncFileIO::~FAsyncFileIO() {
    {
        std::lock_guard<std::mutex> Lock(QueueMutex);
        bShuttingDown = true;
        for (auto& Queue : Queues) {
            for (const FAsyncFileHandle& Request : Queue) {
                Request->Cancel();
            }
        }
    }
    QueueCv.notify_all();
    for (std::thread& Thread : Threads) {
        Thread.join();
    }
}

FAsyncFileHandle FAsyncFileIO::Enqueue(FAsyncFileHandle Request) {
    Pending.fetch_add(1);
    {
        std::lock_guard<std::mutex> Lock(QueueMutex);
        if (bShuttingDown) {
            Request->Cancel();
        }
        Queues[static_cast<int32>(Request->Priority)].push_back(Request);
    }
    QueueCv.notify_one();
    return Request;
}

FAsyncFileHandle FAsyncFileIO::ReadAsync(const LString& VirtualPath, FAsyncFileCallback OnDone,
                                         EAsyncIOPriority Priority, int64 Offset, int64 Length) {
    auto Request = MakeShared<FAsyncFileRequest>();
    Request->Path = VirtualPath;
    Request->bWrite = false;
    Request->Offset = Offset;
    Request->Length = Length;
    Request->Priority = Priority;
    Request->OnDone = std::move(OnDone);
    return Enqueue(std::move(Request));
}

FAsyncFileHandle FAsyncFileIO::WriteAsync(const LString& VirtualPath, TArray<uint8> Data, FAsyncFileCallback OnDone,
                                          EAsyncIOPriority Priority) {
    auto Request = MakeShared<FAsyncFileRequest>();
    Request->Path = VirtualPath;
    Request->bWrite = true;
    Request->Priority = Priority;
    Request->Data = std::move(Data);
    Request->OnDone = std::move(OnDone);
    return Enqueue(std::move(Request));
}

void FAsyncFileIO::WaitForAll() {
    std::unique_lock<std::mutex> Lock(IdleMutex);
    IdleCv.wait(Lock, [this] { return Pending.load() == 0; });
}

void FAsyncFileIO::ThreadMain() {
    for (;;) {
        FAsyncFileHandle Request;
        {
            std::unique_lock<std::mutex> Lock(QueueMutex);
            for (;;) {
                for (auto& Queue : Queues) {
                    if (!Queue.empty()) {
                        Request = std::move(Queue.front());
                        Queue.pop_front();
                        break;
                    }
                }
                if (Request != nullptr || bShuttingDown) {
                    break;
                }
                QueueCv.wait(Lock);
            }
        }
        if (Request == nullptr) {
            return;
        }
        if (Request->TryStart()) {
            Execute(*Request);
        }
        // Canceled requests (and finished ones) still get their callback, exactly once.
        if (Request->OnDone) {
            Request->OnDone(*Request);
        }
        Request->OnDone = nullptr;
        {
            std::lock_guard<std::mutex> Lock(IdleMutex);
            Pending.fetch_sub(1);
        }
        IdleCv.notify_all();
    }
}

void FAsyncFileIO::Execute(FAsyncFileRequest& Request) {
    bool bOk = false;
    if (Request.bWrite) {
        GStatIOWrites.Increment();
        bOk = FileSystem.Write(Request.Path, Request.Data.GetData(), Request.Data.Num());
        if (bOk) {
            Request.BytesTransferred = Request.Data.Num();
            GStatIOBytesWritten.Add(Request.BytesTransferred);
        }
    } else {
        GStatIOReads.Increment();
        if (Request.Offset == 0 && Request.Length < 0) {
            bOk = FileSystem.ReadAll(Request.Path, Request.Data);
        } else if (TUniquePtr<IFileReader> Reader = FileSystem.OpenRead(Request.Path)) {
            const int64 Size = Reader->Size();
            if (Request.Offset >= 0 && Request.Offset <= Size && Reader->Seek(Request.Offset)) {
                int64 Wanted = Size - Request.Offset;
                if (Request.Length >= 0) {
                    Wanted = std::min(Wanted, Request.Length);
                }
                if (Wanted < INT32_MAX) {
                    Request.Data.SetNum(static_cast<int32>(Wanted));
                    const int64 Read = Wanted > 0 ? Reader->Read(Request.Data.GetData(), Wanted) : 0;
                    bOk = Read == Wanted;
                }
            }
            if (!bOk) {
                Request.Data.Reset();
            }
        }
        if (bOk) {
            Request.BytesTransferred = Request.Data.Num();
            GStatIOBytesRead.Add(Request.BytesTransferred);
        }
    }
    if (!bOk) {
        GStatIOFailed.Increment();
    }
    Request.Finish(bOk ? EAsyncIOStatus::Succeeded : EAsyncIOStatus::Failed);
}
