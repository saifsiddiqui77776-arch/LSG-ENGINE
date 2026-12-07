#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <limits>
#include <thread>
#include <vector>

#include "Memory/LMalloc.h"
#include "Memory/MemoryUtils.h"
#include "Stats.h"

TEST(MemoryUtil, IsPowerOfTwo) {
    EXPECT_FALSE(FMemoryUtil::IsPowerOfTwo(0));
    EXPECT_TRUE(FMemoryUtil::IsPowerOfTwo(1));
    EXPECT_TRUE(FMemoryUtil::IsPowerOfTwo(2));
    EXPECT_FALSE(FMemoryUtil::IsPowerOfTwo(3));
    EXPECT_TRUE(FMemoryUtil::IsPowerOfTwo(4096));
    EXPECT_FALSE(FMemoryUtil::IsPowerOfTwo(4097));
}

TEST(MemoryUtil, AlignUpRoundsToMultiple) {
    EXPECT_EQ(FMemoryUtil::AlignUp(0, 16), size_t{0});
    EXPECT_EQ(FMemoryUtil::AlignUp(1, 16), size_t{16});
    EXPECT_EQ(FMemoryUtil::AlignUp(16, 16), size_t{16});
    EXPECT_EQ(FMemoryUtil::AlignUp(17, 16), size_t{32});
    EXPECT_EQ(FMemoryUtil::AlignUp(5, 1), size_t{5});
}

TEST(MemoryUtil, AlignmentChecks) {
    EXPECT_TRUE(FMemoryUtil::IsSizeAligned(64, 16));
    EXPECT_FALSE(FMemoryUtil::IsSizeAligned(65, 16));
    alignas(64) static const char Buffer[128] = {};
    EXPECT_TRUE(FMemoryUtil::IsPointerAligned(Buffer, 64));
    EXPECT_FALSE(FMemoryUtil::IsPointerAligned(Buffer + 1, 2));
}

TEST(SystemMalloc, ReturnsDefaultAlignedMemory) {
    FSystemMalloc Malloc;
    void* Pointer = Malloc.Malloc(100, FMemoryUtil::DefaultAlignment);
    ASSERT_TRUE(Pointer != nullptr);
    EXPECT_TRUE(FMemoryUtil::IsPointerAligned(Pointer, FMemoryUtil::DefaultAlignment));
    Malloc.Free(Pointer);
}

TEST(SystemMalloc, SmallAlignmentIsRaisedToDefault) {
    FSystemMalloc Malloc;
    void* Pointer = Malloc.Malloc(7, 1);
    ASSERT_TRUE(Pointer != nullptr);
    EXPECT_TRUE(FMemoryUtil::IsPointerAligned(Pointer, FMemoryUtil::DefaultAlignment));
    Malloc.Free(Pointer);
}

TEST(SystemMalloc, HonorsLargeAlignments) {
    FSystemMalloc Malloc;
    const size_t Alignments[] = {32, 64, 256, 4096, 65536};
    for (size_t Alignment : Alignments) {
        void* Pointer = Malloc.Malloc(33, Alignment);
        ASSERT_TRUE(Pointer != nullptr);
        EXPECT_TRUE(FMemoryUtil::IsPointerAligned(Pointer, Alignment));
        Malloc.Free(Pointer);
    }
}

TEST(SystemMalloc, ZeroSizeReturnsNull) {
    FSystemMalloc Malloc;
    EXPECT_TRUE(Malloc.Malloc(0, FMemoryUtil::DefaultAlignment) == nullptr);
    EXPECT_EQ(Malloc.GetStats().TotalAllocations, uint64{0});
}

TEST(SystemMalloc, HugeSizeReturnsNull) {
    FSystemMalloc Malloc;
    EXPECT_TRUE(Malloc.Malloc(std::numeric_limits<size_t>::max(), 16) == nullptr);
    EXPECT_TRUE(Malloc.Malloc(std::numeric_limits<size_t>::max() / 2, 16) == nullptr);
    EXPECT_EQ(Malloc.GetStats().LiveAllocations, int64{0});
}

TEST(SystemMalloc, FreeNullIsNoOp) {
    FSystemMalloc Malloc;
    Malloc.Free(nullptr);
    EXPECT_EQ(Malloc.GetStats().LiveAllocations, int64{0});
}

TEST(SystemMalloc, AllocationSizeIsTheRequestedSize) {
    FSystemMalloc Malloc;
    void* Pointer = Malloc.Malloc(123, 16);
    ASSERT_TRUE(Pointer != nullptr);
    EXPECT_EQ(Malloc.GetAllocationSize(Pointer), size_t{123});
    EXPECT_EQ(Malloc.GetAllocationSize(nullptr), size_t{0});
    Malloc.Free(Pointer);
}

TEST(SystemMalloc, MemoryIsFullyWritable) {
    FSystemMalloc Malloc;
    constexpr size_t Size = 4096;
    uint8* Bytes = static_cast<uint8*>(Malloc.Malloc(Size, 16));
    ASSERT_TRUE(Bytes != nullptr);
    for (size_t Index = 0; Index < Size; ++Index) {
        Bytes[Index] = static_cast<uint8>(Index * 7);
    }
    bool bIntact = true;
    for (size_t Index = 0; Index < Size; ++Index) {
        bIntact = bIntact && Bytes[Index] == static_cast<uint8>(Index * 7);
    }
    EXPECT_TRUE(bIntact);
    Malloc.Free(Bytes);
}

TEST(SystemMalloc, ReallocGrowKeepsData) {
    FSystemMalloc Malloc;
    uint8* Bytes = static_cast<uint8*>(Malloc.Malloc(64, 16));
    ASSERT_TRUE(Bytes != nullptr);
    std::memset(Bytes, 0xAB, 64);
    uint8* Grown = static_cast<uint8*>(Malloc.Realloc(Bytes, 1024, 16));
    ASSERT_TRUE(Grown != nullptr);
    bool bIntact = true;
    for (size_t Index = 0; Index < 64; ++Index) {
        bIntact = bIntact && Grown[Index] == 0xAB;
    }
    EXPECT_TRUE(bIntact);
    EXPECT_EQ(Malloc.GetAllocationSize(Grown), size_t{1024});
    Malloc.Free(Grown);
}

TEST(SystemMalloc, ReallocShrinkKeepsData) {
    FSystemMalloc Malloc;
    uint8* Bytes = static_cast<uint8*>(Malloc.Malloc(1024, 16));
    ASSERT_TRUE(Bytes != nullptr);
    std::memset(Bytes, 0x5C, 1024);
    uint8* Shrunk = static_cast<uint8*>(Malloc.Realloc(Bytes, 16, 16));
    ASSERT_TRUE(Shrunk != nullptr);
    bool bIntact = true;
    for (size_t Index = 0; Index < 16; ++Index) {
        bIntact = bIntact && Shrunk[Index] == 0x5C;
    }
    EXPECT_TRUE(bIntact);
    EXPECT_EQ(Malloc.GetAllocationSize(Shrunk), size_t{16});
    Malloc.Free(Shrunk);
}

TEST(SystemMalloc, ReallocNullActsLikeMalloc) {
    FSystemMalloc Malloc;
    void* Pointer = Malloc.Realloc(nullptr, 40, 16);
    ASSERT_TRUE(Pointer != nullptr);
    EXPECT_EQ(Malloc.GetStats().LiveAllocations, int64{1});
    Malloc.Free(Pointer);
}

TEST(SystemMalloc, ReallocToZeroFrees) {
    FSystemMalloc Malloc;
    void* Pointer = Malloc.Malloc(40, 16);
    ASSERT_TRUE(Pointer != nullptr);
    EXPECT_TRUE(Malloc.Realloc(Pointer, 0, 16) == nullptr);
    EXPECT_EQ(Malloc.GetStats().LiveAllocations, int64{0});
    EXPECT_EQ(Malloc.GetStats().BytesInUse, int64{0});
}

TEST(SystemMalloc, ReallocKeepsLargeAlignment) {
    FSystemMalloc Malloc;
    void* Pointer = Malloc.Malloc(10, 256);
    ASSERT_TRUE(Pointer != nullptr);
    void* Grown = Malloc.Realloc(Pointer, 5000, 256);
    ASSERT_TRUE(Grown != nullptr);
    EXPECT_TRUE(FMemoryUtil::IsPointerAligned(Grown, 256));
    Malloc.Free(Grown);
}

TEST(SystemMalloc, ReallocFailureKeepsOldBlock) {
    FSystemMalloc Malloc;
    uint8* Bytes = static_cast<uint8*>(Malloc.Malloc(32, 16));
    ASSERT_TRUE(Bytes != nullptr);
    std::memset(Bytes, 0x11, 32);
    EXPECT_TRUE(Malloc.Realloc(Bytes, std::numeric_limits<size_t>::max(), 16) == nullptr);
    EXPECT_EQ(Malloc.GetAllocationSize(Bytes), size_t{32});
    EXPECT_EQ(Bytes[31], uint8{0x11});
    Malloc.Free(Bytes);
}

TEST(SystemMalloc, StatsTrackBytesAndCounts) {
    FSystemMalloc Malloc;
    void* A = Malloc.Malloc(100, 16);
    void* B = Malloc.Malloc(50, 16);
    FMallocStats Stats = Malloc.GetStats();
    EXPECT_EQ(Stats.BytesInUse, int64{150});
    EXPECT_EQ(Stats.LiveAllocations, int64{2});
    EXPECT_EQ(Stats.TotalAllocations, uint64{2});
    Malloc.Free(A);
    Stats = Malloc.GetStats();
    EXPECT_EQ(Stats.BytesInUse, int64{50});
    EXPECT_EQ(Stats.LiveAllocations, int64{1});
    EXPECT_EQ(Stats.TotalAllocations, uint64{2});
    Malloc.Free(B);
}

TEST(SystemMalloc, PeakSurvivesFree) {
    FSystemMalloc Malloc;
    void* A = Malloc.Malloc(1000, 16);
    void* B = Malloc.Malloc(500, 16);
    Malloc.Free(A);
    Malloc.Free(B);
    const FMallocStats Stats = Malloc.GetStats();
    EXPECT_EQ(Stats.BytesInUse, int64{0});
    EXPECT_EQ(Stats.PeakBytesInUse, int64{1500});
}

TEST(SystemMalloc, ReportsName) {
    FSystemMalloc Malloc;
    EXPECT_STREQ(Malloc.GetName(), "SystemMalloc");
}

TEST(SystemMalloc, PublishedStatsFollowAllocations) {
    // The counters appear with the first allocation made through a publishing allocator.
    void* Warmup = FMemory::Malloc(8);
    FStatCounter* Bytes = FStatRegistry::Find("Malloc.BytesInUse");
    FStatCounter* Live = FStatRegistry::Find("Malloc.LiveAllocations");
    FStatCounter* Total = FStatRegistry::Find("Malloc.TotalAllocations");
    ASSERT_TRUE(Bytes != nullptr);
    ASSERT_TRUE(Live != nullptr);
    ASSERT_TRUE(Total != nullptr);

    const int64 BytesBefore = Bytes->Get();
    const int64 LiveBefore = Live->Get();
    const int64 TotalBefore = Total->Get();
    void* Pointer = FMemory::Malloc(256);
    EXPECT_EQ(Bytes->Get(), BytesBefore + 256);
    EXPECT_EQ(Live->Get(), LiveBefore + 1);
    EXPECT_EQ(Total->Get(), TotalBefore + 1);
    FMemory::Free(Pointer);
    EXPECT_EQ(Bytes->Get(), BytesBefore);
    EXPECT_EQ(Live->Get(), LiveBefore);
    EXPECT_EQ(Total->Get(), TotalBefore + 1);
    FMemory::Free(Warmup);
}

TEST(SystemMalloc, NonPublishingInstanceLeavesStatCountersAlone) {
    void* Warmup = FMemory::Malloc(8);
    FStatCounter* Total = FStatRegistry::Find("Malloc.TotalAllocations");
    ASSERT_TRUE(Total != nullptr);
    const int64 Before = Total->Get();
    FSystemMalloc Local(false);
    void* Pointer = Local.Malloc(64, 16);
    EXPECT_EQ(Total->Get(), Before);
    Local.Free(Pointer);
    FMemory::Free(Warmup);
}

TEST(SystemMalloc, ConcurrentAllocFreeBalances) {
    FSystemMalloc Malloc;
    constexpr int ThreadCount = 4;
    constexpr int Rounds = 2000;
    std::vector<std::thread> Threads;
    for (int Index = 0; Index < ThreadCount; ++Index) {
        Threads.emplace_back([&Malloc, Index] {
            for (int Round = 0; Round < Rounds; ++Round) {
                const size_t Size = static_cast<size_t>(16 + (Round + Index) % 200);
                void* Pointer = Malloc.Malloc(Size, 16);
                if (Pointer != nullptr) {
                    std::memset(Pointer, 0x77, Size);
                    Malloc.Free(Pointer);
                }
            }
        });
    }
    for (std::thread& Thread : Threads) {
        Thread.join();
    }
    const FMallocStats Stats = Malloc.GetStats();
    EXPECT_EQ(Stats.BytesInUse, int64{0});
    EXPECT_EQ(Stats.LiveAllocations, int64{0});
    EXPECT_EQ(Stats.TotalAllocations, uint64{ThreadCount} * Rounds);
}

TEST(GlobalMalloc, DefaultIsAvailable) {
    LMalloc& Active = GetGlobalMalloc();
    EXPECT_STREQ(Active.GetName(), "SystemMalloc");
}

TEST(GlobalMalloc, SetGlobalMallocRedirectsFMemory) {
    FSystemMalloc Custom;
    LMalloc* Previous = SetGlobalMalloc(&Custom);
    EXPECT_TRUE(&GetGlobalMalloc() == &Custom);
    void* Pointer = FMemory::Malloc(64);
    EXPECT_EQ(Custom.GetStats().LiveAllocations, int64{1});
    FMemory::Free(Pointer);
    EXPECT_EQ(Custom.GetStats().LiveAllocations, int64{0});
    LMalloc* Returned = SetGlobalMalloc(Previous);
    EXPECT_TRUE(Returned == &Custom);
    EXPECT_TRUE(&GetGlobalMalloc() == Previous);
}

TEST(GlobalMalloc, NullRestoresTheDefault) {
    FSystemMalloc Custom;
    LMalloc* Default = SetGlobalMalloc(&Custom);
    SetGlobalMalloc(nullptr);
    EXPECT_TRUE(&GetGlobalMalloc() == Default);
}

TEST(FMemoryFrontEnd, ReallocAndSizeGoThroughTheActiveAllocator) {
    void* Pointer = FMemory::Malloc(10);
    ASSERT_TRUE(Pointer != nullptr);
    EXPECT_EQ(FMemory::GetAllocationSize(Pointer), size_t{10});
    Pointer = FMemory::Realloc(Pointer, 200);
    ASSERT_TRUE(Pointer != nullptr);
    EXPECT_EQ(FMemory::GetAllocationSize(Pointer), size_t{200});
    FMemory::Free(Pointer);
}
