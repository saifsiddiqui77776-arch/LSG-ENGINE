#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <vector>

#include "Files/AsyncFileIO.h"
#include "Stats.h"
#include "TempDir.h"

namespace {

struct FFixture {
    FVirtualFileSystem Vfs;
    TSharedPtr<FMemoryMountProvider> Memory = MakeShared<FMemoryMountProvider>();
    FFixture() { Vfs.Mount("/Game", Memory); }
};

}  // namespace

TEST(AsyncFileIO, ReadsWholeFile) {
    FFixture Fixture;
    Fixture.Memory->AddTextFile("/a.txt", "hello async");
    FAsyncFileIO IO(Fixture.Vfs, 2);
    FAsyncFileHandle Request = IO.ReadAsync("/Game/a.txt");
    ASSERT_TRUE(Request->Wait(5.0));
    EXPECT_EQ(Request->GetStatus(), EAsyncIOStatus::Succeeded);
    EXPECT_TRUE(Request->IsSuccessful());
    ASSERT_EQ(Request->GetData().Num(), 11);
    EXPECT_EQ(Request->GetData()[0], 'h');
    EXPECT_EQ(Request->GetBytesTransferred(), 11);
    EXPECT_FALSE(Request->IsWrite());
    EXPECT_EQ(Request->GetPath(), "/Game/a.txt");
}

TEST(AsyncFileIO, MissingFileFails) {
    FFixture Fixture;
    FAsyncFileIO IO(Fixture.Vfs, 1);
    FAsyncFileHandle Request = IO.ReadAsync("/Game/missing");
    ASSERT_TRUE(Request->Wait(5.0));
    EXPECT_EQ(Request->GetStatus(), EAsyncIOStatus::Failed);
    EXPECT_FALSE(Request->IsSuccessful());
    EXPECT_EQ(Request->GetData().Num(), 0);
}

TEST(AsyncFileIO, ReadRange) {
    FFixture Fixture;
    Fixture.Memory->AddTextFile("/r.txt", "0123456789");
    FAsyncFileIO IO(Fixture.Vfs, 1);
    FAsyncFileHandle Request = IO.ReadAsync("/Game/r.txt", nullptr, EAsyncIOPriority::Normal, 3, 4);
    ASSERT_TRUE(Request->Wait(5.0));
    ASSERT_TRUE(Request->IsSuccessful());
    ASSERT_EQ(Request->GetData().Num(), 4);
    EXPECT_EQ(Request->GetData()[0], '3');
    EXPECT_EQ(Request->GetData()[3], '6');
}

TEST(AsyncFileIO, ReadRangeClampsToFileEnd) {
    FFixture Fixture;
    Fixture.Memory->AddTextFile("/r.txt", "0123456789");
    FAsyncFileIO IO(Fixture.Vfs, 1);
    FAsyncFileHandle Request = IO.ReadAsync("/Game/r.txt", nullptr, EAsyncIOPriority::Normal, 8, 100);
    ASSERT_TRUE(Request->Wait(5.0));
    ASSERT_TRUE(Request->IsSuccessful());
    EXPECT_EQ(Request->GetData().Num(), 2);
}

TEST(AsyncFileIO, ReadFromOffsetToEnd) {
    FFixture Fixture;
    Fixture.Memory->AddTextFile("/r.txt", "0123456789");
    FAsyncFileIO IO(Fixture.Vfs, 1);
    FAsyncFileHandle Request = IO.ReadAsync("/Game/r.txt", nullptr, EAsyncIOPriority::Normal, 6, -1);
    ASSERT_TRUE(Request->Wait(5.0));
    ASSERT_TRUE(Request->IsSuccessful());
    EXPECT_EQ(Request->GetData().Num(), 4);
}

TEST(AsyncFileIO, ReadRangeOffsetPastEndFails) {
    FFixture Fixture;
    Fixture.Memory->AddTextFile("/r.txt", "0123");
    FAsyncFileIO IO(Fixture.Vfs, 1);
    FAsyncFileHandle Request = IO.ReadAsync("/Game/r.txt", nullptr, EAsyncIOPriority::Normal, 5, 1);
    ASSERT_TRUE(Request->Wait(5.0));
    EXPECT_EQ(Request->GetStatus(), EAsyncIOStatus::Failed);
}

TEST(AsyncFileIO, ReadRangeAtEndGivesEmptySuccess) {
    FFixture Fixture;
    Fixture.Memory->AddTextFile("/r.txt", "0123");
    FAsyncFileIO IO(Fixture.Vfs, 1);
    FAsyncFileHandle Request = IO.ReadAsync("/Game/r.txt", nullptr, EAsyncIOPriority::Normal, 4, 10);
    ASSERT_TRUE(Request->Wait(5.0));
    EXPECT_TRUE(Request->IsSuccessful());
    EXPECT_EQ(Request->GetData().Num(), 0);
}

TEST(AsyncFileIO, WritesFile) {
    FFixture Fixture;
    FAsyncFileIO IO(Fixture.Vfs, 1);
    TArray<uint8> Data;
    Data.Add(1);
    Data.Add(2);
    Data.Add(3);
    FAsyncFileHandle Request = IO.WriteAsync("/Game/out.bin", Data);
    ASSERT_TRUE(Request->Wait(5.0));
    EXPECT_TRUE(Request->IsSuccessful());
    EXPECT_TRUE(Request->IsWrite());
    EXPECT_EQ(Request->GetBytesTransferred(), 3);
    EXPECT_EQ(Fixture.Memory->GetSize("/out.bin"), 3);
}

TEST(AsyncFileIO, WriteToReadOnlyMountFails) {
    FTempDir Dir;
    FVirtualFileSystem Vfs;
    Vfs.MountDirectory("/Game", Dir.GetPath(), false);
    FAsyncFileIO IO(Vfs, 1);
    FAsyncFileHandle Request = IO.WriteAsync("/Game/x.bin", TArray<uint8>());
    ASSERT_TRUE(Request->Wait(5.0));
    EXPECT_EQ(Request->GetStatus(), EAsyncIOStatus::Failed);
}

TEST(AsyncFileIO, WriteThenReadBackFromDisk) {
    FTempDir Dir;
    FVirtualFileSystem Vfs;
    Vfs.MountDirectory("/Saved", Dir.GetPath(), true);
    FAsyncFileIO IO(Vfs, 2);
    TArray<uint8> Data;
    for (int32 Index = 0; Index < 5000; ++Index) {
        Data.Add(static_cast<uint8>(Index));
    }
    FAsyncFileHandle Write = IO.WriteAsync("/Saved/sub/data.bin", Data);
    ASSERT_TRUE(Write->Wait(5.0));
    ASSERT_TRUE(Write->IsSuccessful());
    FAsyncFileHandle Read = IO.ReadAsync("/Saved/sub/data.bin");
    ASSERT_TRUE(Read->Wait(5.0));
    ASSERT_TRUE(Read->IsSuccessful());
    ASSERT_EQ(Read->GetData().Num(), 5000);
    EXPECT_EQ(Read->GetData()[4999], static_cast<uint8>(4999));
}

TEST(AsyncFileIO, CallbackRunsOnceWithFinalStatus) {
    FFixture Fixture;
    Fixture.Memory->AddTextFile("/a", "x");
    FAsyncFileIO IO(Fixture.Vfs, 2);
    std::atomic<int> Calls{0};
    std::atomic<int> StatusSeen{-1};
    FAsyncFileHandle Request = IO.ReadAsync("/Game/a", [&](FAsyncFileRequest& Done) {
        Calls.fetch_add(1);
        StatusSeen = static_cast<int>(Done.GetStatus());
    });
    Request->Wait(5.0);
    IO.WaitForAll();
    EXPECT_EQ(Calls.load(), 1);
    EXPECT_EQ(StatusSeen.load(), static_cast<int>(EAsyncIOStatus::Succeeded));
}

TEST(AsyncFileIO, CallbackAlsoRunsForFailedRequests) {
    FFixture Fixture;
    FAsyncFileIO IO(Fixture.Vfs, 1);
    std::atomic<int> StatusSeen{-1};
    IO.ReadAsync("/Game/none", [&](FAsyncFileRequest& Done) { StatusSeen = static_cast<int>(Done.GetStatus()); });
    IO.WaitForAll();
    EXPECT_EQ(StatusSeen.load(), static_cast<int>(EAsyncIOStatus::Failed));
}

TEST(AsyncFileIO, CallbackCanReadTheData) {
    FFixture Fixture;
    Fixture.Memory->AddTextFile("/a", "abc");
    FAsyncFileIO IO(Fixture.Vfs, 1);
    std::atomic<int> Size{-1};
    IO.ReadAsync("/Game/a", [&](FAsyncFileRequest& Done) { Size = Done.GetData().Num(); });
    IO.WaitForAll();
    EXPECT_EQ(Size.load(), 3);
}

TEST(AsyncFileIO, ManyRequestsAllComplete) {
    FFixture Fixture;
    for (int Index = 0; Index < 100; ++Index) {
        Fixture.Memory->AddTextFile(LString("/f") + LString::FromInt(Index), LString("content") + LString::FromInt(Index));
    }
    FAsyncFileIO IO(Fixture.Vfs, 3);
    std::vector<FAsyncFileHandle> Requests;
    for (int Index = 0; Index < 100; ++Index) {
        Requests.push_back(IO.ReadAsync(LString("/Game/f") + LString::FromInt(Index)));
    }
    IO.WaitForAll();
    EXPECT_EQ(IO.GetNumPending(), 0);
    for (int Index = 0; Index < 100; ++Index) {
        ASSERT_TRUE(Requests[static_cast<std::size_t>(Index)]->IsSuccessful());
        const LString Expected = LString("content") + LString::FromInt(Index);
        EXPECT_EQ(Requests[static_cast<std::size_t>(Index)]->GetData().Num(), Expected.Len());
    }
}

TEST(AsyncFileIO, CancelBeforeStartPreventsRead) {
    FFixture Fixture;
    Fixture.Memory->AddTextFile("/a", "x");
    FAsyncFileIO IO(Fixture.Vfs, 1);
    // Block the only I/O thread with a slow callback of the first request.
    std::atomic<bool> bRelease{false};
    std::atomic<bool> bBlockerStarted{false};
    IO.ReadAsync("/Game/a", [&](FAsyncFileRequest&) {
        bBlockerStarted = true;
        while (!bRelease.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    });
    while (!bBlockerStarted.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    std::atomic<int> StatusSeen{-1};
    FAsyncFileHandle Second = IO.ReadAsync("/Game/a", [&](FAsyncFileRequest& Done) {
        StatusSeen = static_cast<int>(Done.GetStatus());
    });
    EXPECT_TRUE(Second->Cancel());
    EXPECT_EQ(Second->GetStatus(), EAsyncIOStatus::Canceled);
    EXPECT_TRUE(Second->IsDone());
    bRelease = true;
    IO.WaitForAll();
    EXPECT_EQ(StatusSeen.load(), static_cast<int>(EAsyncIOStatus::Canceled));
    EXPECT_EQ(Second->GetData().Num(), 0);
}

TEST(AsyncFileIO, CancelAfterCompletionReturnsFalse) {
    FFixture Fixture;
    Fixture.Memory->AddTextFile("/a", "x");
    FAsyncFileIO IO(Fixture.Vfs, 1);
    FAsyncFileHandle Request = IO.ReadAsync("/Game/a");
    Request->Wait(5.0);
    EXPECT_FALSE(Request->Cancel());
    EXPECT_EQ(Request->GetStatus(), EAsyncIOStatus::Succeeded);
}

TEST(AsyncFileIO, CancelTwiceOnlyFirstWins) {
    FFixture Fixture;
    FAsyncFileIO IO(Fixture.Vfs, 1);
    std::atomic<bool> bRelease{false};
    std::atomic<bool> bStarted{false};
    Fixture.Memory->AddTextFile("/a", "x");
    IO.ReadAsync("/Game/a", [&](FAsyncFileRequest&) {
        bStarted = true;
        while (!bRelease.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    });
    while (!bStarted.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    FAsyncFileHandle Second = IO.ReadAsync("/Game/a");
    EXPECT_TRUE(Second->Cancel());
    EXPECT_FALSE(Second->Cancel());
    bRelease = true;
    IO.WaitForAll();
}

TEST(AsyncFileIO, WaitTimesOutForPendingRequest) {
    FFixture Fixture;
    Fixture.Memory->AddTextFile("/a", "x");
    FAsyncFileIO IO(Fixture.Vfs, 1);
    std::atomic<bool> bRelease{false};
    std::atomic<bool> bStarted{false};
    IO.ReadAsync("/Game/a", [&](FAsyncFileRequest&) {
        bStarted = true;
        while (!bRelease.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    });
    while (!bStarted.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    FAsyncFileHandle Second = IO.ReadAsync("/Game/a");
    EXPECT_FALSE(Second->Wait(0.02));
    EXPECT_FALSE(Second->IsDone());
    bRelease = true;
    EXPECT_TRUE(Second->Wait(5.0));
}

TEST(AsyncFileIO, HighPriorityRunsBeforeLow) {
    FFixture Fixture;
    Fixture.Memory->AddTextFile("/a", "x");
    FAsyncFileIO IO(Fixture.Vfs, 1);
    std::atomic<bool> bRelease{false};
    std::atomic<bool> bStarted{false};
    IO.ReadAsync("/Game/a", [&](FAsyncFileRequest&) {
        bStarted = true;
        while (!bRelease.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    });
    while (!bStarted.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    std::mutex Mutex;
    std::vector<int> Order;
    const auto Record = [&](int Id) {
        return [&Mutex, &Order, Id](FAsyncFileRequest&) {
            std::lock_guard<std::mutex> Lock(Mutex);
            Order.push_back(Id);
        };
    };
    IO.ReadAsync("/Game/a", Record(3), EAsyncIOPriority::Low);
    IO.ReadAsync("/Game/a", Record(2), EAsyncIOPriority::Normal);
    IO.ReadAsync("/Game/a", Record(1), EAsyncIOPriority::High);
    IO.ReadAsync("/Game/a", Record(4), EAsyncIOPriority::Low);
    bRelease = true;
    IO.WaitForAll();
    ASSERT_EQ(Order.size(), 4u);
    EXPECT_EQ(Order[0], 1);
    EXPECT_EQ(Order[1], 2);
    EXPECT_EQ(Order[2], 3);
    EXPECT_EQ(Order[3], 4);
}

TEST(AsyncFileIO, DestructorCancelsQueuedAndFinishesRunning) {
    FFixture Fixture;
    Fixture.Memory->AddTextFile("/a", "x");
    std::atomic<int> Canceled{0};
    std::atomic<int> Succeeded{0};
    std::atomic<bool> bStarted{false};
    std::atomic<bool> bRelease{false};
    std::vector<FAsyncFileHandle> Requests;
    std::thread Releaser;
    {
        FAsyncFileIO IO(Fixture.Vfs, 1);
        Requests.push_back(IO.ReadAsync("/Game/a", [&](FAsyncFileRequest& Done) {
            bStarted = true;
            while (!bRelease.load()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            if (Done.IsSuccessful()) {
                Succeeded.fetch_add(1);
            }
        }));
        while (!bStarted.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        for (int Index = 0; Index < 5; ++Index) {
            Requests.push_back(IO.ReadAsync("/Game/a", [&](FAsyncFileRequest& Done) {
                if (Done.GetStatus() == EAsyncIOStatus::Canceled) {
                    Canceled.fetch_add(1);
                }
            }));
        }
        Releaser = std::thread([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            bRelease = true;
        });
        // The destructor runs here while the first request is still blocked: it cancels the five
        // queued requests and waits for the running one.
    }
    Releaser.join();
    EXPECT_EQ(Succeeded.load(), 1);
    EXPECT_EQ(Canceled.load(), 5);
    for (const FAsyncFileHandle& Request : Requests) {
        EXPECT_TRUE(Request->IsDone());
    }
}

TEST(AsyncFileIO, StatsCountReadsAndBytes) {
    FFixture Fixture;
    Fixture.Memory->AddTextFile("/a", "12345");
    FAsyncFileIO IO(Fixture.Vfs, 1);
    FStatCounter* Reads = FStatRegistry::Find("IO.Reads");
    FStatCounter* Bytes = FStatRegistry::Find("IO.BytesRead");
    ASSERT_TRUE(Reads != nullptr);
    ASSERT_TRUE(Bytes != nullptr);
    const int64 ReadsBefore = Reads->Get();
    const int64 BytesBefore = Bytes->Get();
    IO.ReadAsync("/Game/a")->Wait(5.0);
    IO.WaitForAll();
    EXPECT_EQ(Reads->Get() - ReadsBefore, 1);
    EXPECT_EQ(Bytes->Get() - BytesBefore, 5);
}

TEST(AsyncFileIO, ThreadCountIsAtLeastOne) {
    FFixture Fixture;
    FAsyncFileIO IO(Fixture.Vfs, 0);
    EXPECT_EQ(IO.GetNumThreads(), 1);
    FAsyncFileIO IO3(Fixture.Vfs, 3);
    EXPECT_EQ(IO3.GetNumThreads(), 3);
}

TEST(AsyncFileIO, WaitForAllWithNothingQueuedReturns) {
    FFixture Fixture;
    FAsyncFileIO IO(Fixture.Vfs, 1);
    IO.WaitForAll();
    SUCCEED();
}
