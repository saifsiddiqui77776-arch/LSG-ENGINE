#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <limits>
#include <random>
#include <set>
#include <vector>

#include "Assert.h"
#include "Memory/FrameAllocator.h"
#include "Memory/LinearAllocator.h"
#include "Memory/PoolAllocator.h"

namespace {

struct FPlainVector {
    float X = 0.0f;
    float Y = 0.0f;
    float Z = 0.0f;
    FPlainVector() = default;
    FPlainVector(float InX, float InY, float InZ) : X(InX), Y(InY), Z(InZ) {}
};

struct alignas(64) FCacheLineBlock {
    uint8 Data[64];
};

int GLiveTracked = 0;

struct FTracked {
    int Value;
    explicit FTracked(int InValue) : Value(InValue) { ++GLiveTracked; }
    ~FTracked() { --GLiveTracked; }
};

/** Hands out one fixed buffer that is pre-filled with the pool's "freed" marker pattern. */
class FStaleMemoryMalloc final : public LMalloc {
public:
    FStaleMemoryMalloc() {
        const uint64 Marker = 0x4C53475052454544ull;
        for (size_t Offset = 0; Offset + sizeof(Marker) <= sizeof(Buffer); Offset += sizeof(Marker)) {
            std::memcpy(Buffer + Offset, &Marker, sizeof(Marker));
        }
    }
    void* Malloc(size_t Size, size_t) override { return Size <= sizeof(Buffer) ? Buffer : nullptr; }
    void* Realloc(void*, size_t, size_t) override { return nullptr; }
    void Free(void*) override {}
    size_t GetAllocationSize(const void*) const override { return 0; }
    FMallocStats GetStats() const override { return FMallocStats(); }
    const char* GetName() const override { return "StaleMemoryMalloc"; }

private:
    alignas(64) uint8 Buffer[1024];
};

bool AllBytesEqual(const void* Memory, uint8 Expected, size_t Size) {
    const uint8* Bytes = static_cast<const uint8*>(Memory);
    for (size_t Index = 0; Index < Size; ++Index) {
        if (Bytes[Index] != Expected) {
            return false;
        }
    }
    return true;
}

}  // namespace

// ---------------------------------------------------------------- FLinearAllocator

TEST(LinearAllocator, OwnedBlockHasRequestedCapacity) {
    FLinearAllocator Allocator(1024);
    EXPECT_EQ(Allocator.GetCapacity(), size_t{1024});
    EXPECT_EQ(Allocator.GetUsed(), size_t{0});
    EXPECT_EQ(Allocator.GetRemaining(), size_t{1024});
}

TEST(LinearAllocator, AllocReturnsAlignedMemory) {
    FLinearAllocator Allocator(4096);
    void* A = Allocator.Alloc(3, 1);
    void* B = Allocator.Alloc(10, 16);
    void* C = Allocator.Alloc(5, 64);
    ASSERT_TRUE(A != nullptr);
    ASSERT_TRUE(B != nullptr);
    ASSERT_TRUE(C != nullptr);
    EXPECT_TRUE(FMemoryUtil::IsPointerAligned(B, 16));
    EXPECT_TRUE(FMemoryUtil::IsPointerAligned(C, 64));
}

TEST(LinearAllocator, AllocationsDoNotOverlap) {
    FLinearAllocator Allocator(256);
    uint8* A = static_cast<uint8*>(Allocator.Alloc(40, 8));
    uint8* B = static_cast<uint8*>(Allocator.Alloc(40, 8));
    ASSERT_TRUE(A != nullptr);
    ASSERT_TRUE(B != nullptr);
    std::memset(A, 0xAA, 40);
    std::memset(B, 0xBB, 40);
    EXPECT_TRUE(AllBytesEqual(A, 0xAA, 40));
    EXPECT_TRUE(AllBytesEqual(B, 0xBB, 40));
    EXPECT_GE(static_cast<size_t>(B - A), size_t{40});
}

TEST(LinearAllocator, ReturnsNullWhenFull) {
    FLinearAllocator Allocator(100);
    EXPECT_TRUE(Allocator.Alloc(64, 1) != nullptr);
    EXPECT_TRUE(Allocator.Alloc(64, 1) == nullptr);
    EXPECT_EQ(Allocator.GetUsed(), size_t{64});
}

TEST(LinearAllocator, ExactFitSucceeds) {
    FLinearAllocator Allocator(128);
    EXPECT_TRUE(Allocator.Alloc(128, 1) != nullptr);
    EXPECT_EQ(Allocator.GetRemaining(), size_t{0});
    EXPECT_TRUE(Allocator.Alloc(1, 1) == nullptr);
}

TEST(LinearAllocator, ZeroSizeAndHugeSizeReturnNull) {
    FLinearAllocator Allocator(128);
    EXPECT_TRUE(Allocator.Alloc(0, 16) == nullptr);
    EXPECT_TRUE(Allocator.Alloc(std::numeric_limits<size_t>::max(), 16) == nullptr);
    EXPECT_EQ(Allocator.GetUsed(), size_t{0});
}

TEST(LinearAllocator, ResetReusesTheBlockFromTheStart) {
    FLinearAllocator Allocator(256);
    void* First = Allocator.Alloc(100, 16);
    Allocator.Reset();
    EXPECT_EQ(Allocator.GetUsed(), size_t{0});
    void* Second = Allocator.Alloc(100, 16);
    EXPECT_TRUE(First == Second);
}

TEST(LinearAllocator, MarkAndRewindFreeTheTail) {
    FLinearAllocator Allocator(256);
    void* Keep = Allocator.Alloc(32, 16);
    const size_t Marker = Allocator.Mark();
    void* Temporary = Allocator.Alloc(64, 16);
    Allocator.Rewind(Marker);
    EXPECT_EQ(Allocator.GetUsed(), Marker);
    void* Again = Allocator.Alloc(64, 16);
    EXPECT_TRUE(Again == Temporary);
    EXPECT_TRUE(Keep != nullptr);
}

TEST(LinearAllocator, PeakSurvivesResetAndRewind) {
    FLinearAllocator Allocator(512);
    const size_t Marker = Allocator.Mark();
    Allocator.Alloc(200, 1);
    Allocator.Rewind(Marker);
    Allocator.Alloc(50, 1);
    EXPECT_EQ(Allocator.GetPeakUsed(), size_t{200});
    Allocator.Reset();
    EXPECT_EQ(Allocator.GetPeakUsed(), size_t{200});
}

TEST(LinearAllocator, CallerBufferIsUsedAndNotFreed) {
    alignas(16) uint8 Storage[128];
    {
        FLinearAllocator Allocator(Storage, sizeof(Storage));
        void* Pointer = Allocator.Alloc(32, 1);
        ASSERT_TRUE(Pointer != nullptr);
        EXPECT_TRUE(Allocator.Owns(Pointer));
        EXPECT_TRUE(Pointer == Storage);
    }
    Storage[0] = 1;  // still valid after the allocator is gone
    EXPECT_EQ(Storage[0], uint8{1});
}

TEST(LinearAllocator, NullCallerBufferHasNoCapacity) {
    FLinearAllocator Allocator(nullptr, 100);
    EXPECT_EQ(Allocator.GetCapacity(), size_t{0});
    EXPECT_TRUE(Allocator.Alloc(1, 1) == nullptr);
}

TEST(LinearAllocator, OwnsOnlyPointersInsideTheBlock) {
    FLinearAllocator Allocator(64);
    int Outside = 0;
    void* Inside = Allocator.Alloc(8, 1);
    EXPECT_TRUE(Allocator.Owns(Inside));
    EXPECT_FALSE(Allocator.Owns(&Outside));
    EXPECT_FALSE(Allocator.Owns(nullptr));
}

TEST(LinearAllocator, NewConstructsObjects) {
    FLinearAllocator Allocator(256);
    FPlainVector* Vector = Allocator.New<FPlainVector>(1.0f, 2.0f, 3.0f);
    ASSERT_TRUE(Vector != nullptr);
    EXPECT_EQ(Vector->Y, 2.0f);
    EXPECT_TRUE(FMemoryUtil::IsPointerAligned(Vector, alignof(FPlainVector)));
}

TEST(LinearAllocator, NewHonorsOverAlignedTypes) {
    FLinearAllocator Allocator(1024);
    Allocator.Alloc(1, 1);
    FCacheLineBlock* Block = Allocator.New<FCacheLineBlock>();
    ASSERT_TRUE(Block != nullptr);
    EXPECT_TRUE(FMemoryUtil::IsPointerAligned(Block, 64));
}

TEST(LinearAllocator, NewArrayValueInitializes) {
    FLinearAllocator Allocator(1024);
    int32* Numbers = Allocator.NewArray<int32>(10);
    ASSERT_TRUE(Numbers != nullptr);
    bool bAllZero = true;
    for (int Index = 0; Index < 10; ++Index) {
        bAllZero = bAllZero && Numbers[Index] == 0;
    }
    EXPECT_TRUE(bAllZero);
    EXPECT_TRUE(Allocator.NewArray<int32>(0) == nullptr);
    EXPECT_TRUE(Allocator.NewArray<int32>(std::numeric_limits<size_t>::max() / 2) == nullptr);
}

TEST(LinearAllocator, OwnedBlockReturnsToLMallocOnDestruction) {
    FSystemMalloc Custom;
    LMalloc* Previous = SetGlobalMalloc(&Custom);
    {
        FLinearAllocator Allocator(512);
        EXPECT_EQ(Custom.GetStats().LiveAllocations, int64{1});
        EXPECT_EQ(Custom.GetStats().BytesInUse, int64{512});
    }
    EXPECT_EQ(Custom.GetStats().LiveAllocations, int64{0});
    SetGlobalMalloc(Previous);
}

// --------------------------------------------------------------- FFrameAllocator

TEST(FrameAllocator, StartsEmptyWithoutAllocatingMemory) {
    FFrameAllocator Allocator(1024);
    EXPECT_EQ(Allocator.GetBlockCount(), 0);
    EXPECT_EQ(Allocator.GetCapacity(), size_t{0});
    EXPECT_EQ(Allocator.GetUsedBytes(), size_t{0});
    EXPECT_EQ(Allocator.GetFrameNumber(), uint64{0});
}

TEST(FrameAllocator, FirstAllocCreatesABlock) {
    FFrameAllocator Allocator(1024);
    void* Pointer = Allocator.Alloc(100, 16);
    ASSERT_TRUE(Pointer != nullptr);
    EXPECT_EQ(Allocator.GetBlockCount(), 1);
    EXPECT_EQ(Allocator.GetCapacity(), size_t{1024});
    EXPECT_EQ(Allocator.GetUsedBytes(), size_t{100});
}

TEST(FrameAllocator, ZeroSizeReturnsNull) {
    FFrameAllocator Allocator(1024);
    EXPECT_TRUE(Allocator.Alloc(0, 16) == nullptr);
    EXPECT_EQ(Allocator.GetBlockCount(), 0);
}

TEST(FrameAllocator, AlignmentIsHonored) {
    FFrameAllocator Allocator(4096);
    Allocator.Alloc(3, 1);
    void* A = Allocator.Alloc(10, 32);
    void* B = Allocator.Alloc(10, 256);
    EXPECT_TRUE(FMemoryUtil::IsPointerAligned(A, 32));
    EXPECT_TRUE(FMemoryUtil::IsPointerAligned(B, 256));
}

TEST(FrameAllocator, GrowsWithMoreBlocksAndKeepsDataIntact) {
    FFrameAllocator Allocator(256);
    std::vector<uint8*> Pointers;
    for (int Index = 0; Index < 50; ++Index) {
        uint8* Pointer = static_cast<uint8*>(Allocator.Alloc(100, 8));
        ASSERT_TRUE(Pointer != nullptr);
        std::memset(Pointer, Index + 1, 100);
        Pointers.push_back(Pointer);
    }
    EXPECT_GT(Allocator.GetBlockCount(), 1);
    bool bIntact = true;
    for (int Index = 0; Index < 50; ++Index) {
        bIntact = bIntact && AllBytesEqual(Pointers[Index], static_cast<uint8>(Index + 1), 100);
    }
    EXPECT_TRUE(bIntact);
    EXPECT_EQ(Allocator.GetUsedBytes(), size_t{5000});
}

TEST(FrameAllocator, GrowthKeepsBlockCountSmall) {
    FFrameAllocator Allocator(64);
    for (int Index = 0; Index < 4096; ++Index) {
        ASSERT_TRUE(Allocator.Alloc(64, 16) != nullptr);
    }
    EXPECT_LT(Allocator.GetBlockCount(), 16);
}

TEST(FrameAllocator, OversizedRequestGetsItsOwnBigBlock) {
    FFrameAllocator Allocator(128);
    uint8* Big = static_cast<uint8*>(Allocator.Alloc(100000, 64));
    ASSERT_TRUE(Big != nullptr);
    EXPECT_TRUE(FMemoryUtil::IsPointerAligned(Big, 64));
    std::memset(Big, 0x42, 100000);
    EXPECT_GE(Allocator.GetCapacity(), size_t{100000});
}

TEST(FrameAllocator, HugeRequestReturnsNull) {
    FFrameAllocator Allocator(128);
    EXPECT_TRUE(Allocator.Alloc(std::numeric_limits<size_t>::max(), 16) == nullptr);
    EXPECT_TRUE(Allocator.Alloc(std::numeric_limits<size_t>::max() / 2, 16) == nullptr);
    EXPECT_EQ(Allocator.GetUsedBytes(), size_t{0});
}

TEST(FrameAllocator, NewFrameResetsUsageAndCountsFrames) {
    FFrameAllocator Allocator(1024);
    Allocator.Alloc(500, 1);
    Allocator.NewFrame();
    EXPECT_EQ(Allocator.GetUsedBytes(), size_t{0});
    EXPECT_EQ(Allocator.GetFrameNumber(), uint64{1});
    Allocator.NewFrame();
    EXPECT_EQ(Allocator.GetFrameNumber(), uint64{2});
}

TEST(FrameAllocator, NewFrameReusesTheSameMemory) {
    FFrameAllocator Allocator(1024);
    void* First = Allocator.Alloc(100, 16);
    Allocator.NewFrame();
    void* Second = Allocator.Alloc(100, 16);
    EXPECT_TRUE(First == Second);
}

TEST(FrameAllocator, NewFrameMergesBlocksIntoOne) {
    FFrameAllocator Allocator(256);
    for (int Index = 0; Index < 50; ++Index) {
        Allocator.Alloc(100, 8);
    }
    ASSERT_GT(Allocator.GetBlockCount(), 1);
    Allocator.NewFrame();
    EXPECT_EQ(Allocator.GetBlockCount(), 1);
    EXPECT_GE(Allocator.GetCapacity(), size_t{5000});

    // The same workload now fits without touching the heap again.
    for (int Index = 0; Index < 50; ++Index) {
        EXPECT_TRUE(Allocator.Alloc(100, 8) != nullptr);
    }
    EXPECT_EQ(Allocator.GetBlockCount(), 1);
}

TEST(FrameAllocator, PeakFrameBytesKeepsTheBiggestFrame) {
    FFrameAllocator Allocator(1024);
    Allocator.Alloc(300, 1);
    Allocator.NewFrame();
    Allocator.Alloc(100, 1);
    EXPECT_EQ(Allocator.GetPeakFrameBytes(), size_t{300});
    Allocator.NewFrame();
    EXPECT_EQ(Allocator.GetPeakFrameBytes(), size_t{300});
}

TEST(FrameAllocator, NewConstructsObjects) {
    FFrameAllocator Allocator(1024);
    FPlainVector* Vector = Allocator.New<FPlainVector>(4.0f, 5.0f, 6.0f);
    ASSERT_TRUE(Vector != nullptr);
    EXPECT_EQ(Vector->Z, 6.0f);
}

#if !defined(NDEBUG)
TEST(FrameAllocator, DebugBuildPoisonsMemoryAtNewFrame) {
    FFrameAllocator Allocator(1024);
    uint8* Pointer = static_cast<uint8*>(Allocator.Alloc(64, 16));
    ASSERT_TRUE(Pointer != nullptr);
    std::memset(Pointer, 0x00, 64);
    Allocator.NewFrame();
    EXPECT_TRUE(AllBytesEqual(Pointer, FFrameAllocator::PoisonByte, 64));
}
#endif

TEST(FrameAllocator, BlocksReturnToLMallocOnDestruction) {
    FSystemMalloc Custom;
    LMalloc* Previous = SetGlobalMalloc(&Custom);
    {
        FFrameAllocator Allocator(256);
        for (int Index = 0; Index < 20; ++Index) {
            Allocator.Alloc(100, 8);
        }
        EXPECT_GT(Custom.GetStats().LiveAllocations, int64{1});
    }
    EXPECT_EQ(Custom.GetStats().LiveAllocations, int64{0});
    SetGlobalMalloc(Previous);
}

// --------------------------------------------------------------- FPoolAllocator

TEST(PoolAllocator, TinyBlocksAreRoundedUp) {
    FPoolAllocator Pool(1);
    EXPECT_EQ(Pool.GetBlockSize(), size_t{1});
    EXPECT_GE(Pool.GetStride(), size_t{16});
    EXPECT_TRUE(FMemoryUtil::IsSizeAligned(Pool.GetStride(), FMemoryUtil::DefaultAlignment));
}

TEST(PoolAllocator, StrideIsAMultipleOfTheAlignment) {
    FPoolAllocator Pool(100, 64);
    EXPECT_EQ(Pool.GetStride(), size_t{128});
}

TEST(PoolAllocator, AllocReturnsAlignedDistinctBlocks) {
    FPoolAllocator Pool(40, 32, 8);
    std::set<void*> Seen;
    for (int Index = 0; Index < 20; ++Index) {
        void* Block = Pool.Alloc();
        ASSERT_TRUE(Block != nullptr);
        EXPECT_TRUE(FMemoryUtil::IsPointerAligned(Block, 32));
        EXPECT_TRUE(Seen.insert(Block).second);
    }
    EXPECT_EQ(Pool.GetLiveBlockCount(), size_t{20});
}

TEST(PoolAllocator, BlocksHoldTheirFullSizeWithoutOverlap) {
    FPoolAllocator Pool(48, 16, 4);
    std::vector<uint8*> Blocks;
    for (int Index = 0; Index < 30; ++Index) {
        uint8* Block = static_cast<uint8*>(Pool.Alloc());
        ASSERT_TRUE(Block != nullptr);
        std::memset(Block, Index + 1, 48);
        Blocks.push_back(Block);
    }
    bool bIntact = true;
    for (int Index = 0; Index < 30; ++Index) {
        bIntact = bIntact && AllBytesEqual(Blocks[Index], static_cast<uint8>(Index + 1), 48);
    }
    EXPECT_TRUE(bIntact);
}

TEST(PoolAllocator, FreedBlockIsReusedFirst) {
    FPoolAllocator Pool(32, 16, 8);
    void* A = Pool.Alloc();
    void* B = Pool.Alloc();
    Pool.Free(A);
    Pool.Free(B);
    EXPECT_TRUE(Pool.Alloc() == B);
    EXPECT_TRUE(Pool.Alloc() == A);
}

TEST(PoolAllocator, LiveCountFollowsAllocAndFree) {
    FPoolAllocator Pool(32);
    void* A = Pool.Alloc();
    void* B = Pool.Alloc();
    EXPECT_EQ(Pool.GetLiveBlockCount(), size_t{2});
    Pool.Free(A);
    EXPECT_EQ(Pool.GetLiveBlockCount(), size_t{1});
    Pool.Free(B);
    EXPECT_EQ(Pool.GetLiveBlockCount(), size_t{0});
}

TEST(PoolAllocator, GrowsInChunksThatDouble) {
    FPoolAllocator Pool(32, 16, 4);
    EXPECT_EQ(Pool.GetChunkCount(), 0);
    std::set<void*> Seen;
    for (int Index = 0; Index < 4; ++Index) {
        Seen.insert(Pool.Alloc());
    }
    EXPECT_EQ(Pool.GetChunkCount(), 1);
    EXPECT_EQ(Pool.GetCapacityBlocks(), size_t{4});
    Seen.insert(Pool.Alloc());
    EXPECT_EQ(Pool.GetChunkCount(), 2);
    EXPECT_EQ(Pool.GetCapacityBlocks(), size_t{12});  // 4 + 8
    EXPECT_EQ(Seen.size(), size_t{5});
}

TEST(PoolAllocator, ManyBlocksUseFewChunks) {
    FPoolAllocator Pool(16, 16, 1);
    std::set<void*> Seen;
    for (int Index = 0; Index < 10000; ++Index) {
        void* Block = Pool.Alloc();
        ASSERT_TRUE(Block != nullptr);
        Seen.insert(Block);
    }
    EXPECT_EQ(Seen.size(), size_t{10000});
    EXPECT_LE(Pool.GetChunkCount(), 14);
}

TEST(PoolAllocator, FirstChunkSizeIsClamped) {
    FPoolAllocator Zero(16, 16, 0);
    Zero.Alloc();
    EXPECT_EQ(Zero.GetCapacityBlocks(), size_t{1});
    FPoolAllocator Huge(16, 16, 0xFFFFFFFFu);
    Huge.Alloc();
    EXPECT_EQ(Huge.GetCapacityBlocks(), static_cast<size_t>(FPoolAllocator::MaxBlocksPerChunk));
}

TEST(PoolAllocator, OwnsRecognizesBlockStartsOnly) {
    FPoolAllocator Pool(32, 16, 8);
    uint8* Block = static_cast<uint8*>(Pool.Alloc());
    int Outside = 0;
    EXPECT_TRUE(Pool.Owns(Block));
    EXPECT_FALSE(Pool.Owns(Block + 1));
    EXPECT_FALSE(Pool.Owns(&Outside));
    EXPECT_FALSE(Pool.Owns(nullptr));
}

TEST(PoolAllocator, FreeNullIsIgnored) {
    FPoolAllocator Pool(32);
    const uint32 Before = EnsureFailureCount();
    Pool.Free(nullptr);
    EXPECT_EQ(EnsureFailureCount(), Before);
}

TEST(PoolAllocator, DoubleFreeIsDetectedAndIgnored) {
    FPoolAllocator Pool(32, 16, 8);
    void* A = Pool.Alloc();
    void* B = Pool.Alloc();
    Pool.Free(A);
    const uint32 Before = EnsureFailureCount();
    Pool.Free(A);
    EXPECT_EQ(EnsureFailureCount(), Before + 1);
    EXPECT_EQ(Pool.GetLiveBlockCount(), size_t{1});
    // The free list is still sound: A comes back once, then a fresh block.
    void* First = Pool.Alloc();
    void* Second = Pool.Alloc();
    EXPECT_TRUE(First == A);
    EXPECT_TRUE(Second != A);
    EXPECT_TRUE(Second != B);
}

TEST(PoolAllocator, ForeignPointerIsDetectedAndIgnored) {
    FPoolAllocator Pool(32);
    Pool.Alloc();
    int Foreign = 0;
    const uint32 Before = EnsureFailureCount();
    Pool.Free(&Foreign);
    EXPECT_EQ(EnsureFailureCount(), Before + 1);
    EXPECT_EQ(Pool.GetLiveBlockCount(), size_t{1});
}

TEST(PoolAllocator, FreeingAnUntouchedBlockIsDetected) {
    FPoolAllocator Pool(32, 16, 8);
    uint8* First = static_cast<uint8*>(Pool.Alloc());
    const uint32 Before = EnsureFailureCount();
    Pool.Free(First + 2 * Pool.GetStride());  // inside the chunk but never handed out
    EXPECT_EQ(EnsureFailureCount(), Before + 1);
    EXPECT_EQ(Pool.GetLiveBlockCount(), size_t{1});
}

TEST(PoolAllocator, StaleFreeMarkerInFreshMemoryIsNotMistakenForADoubleFree) {
    FStaleMemoryMalloc Stale;
    LMalloc* Previous = SetGlobalMalloc(&Stale);
    {
        FPoolAllocator Pool(32, 16, 4);  // chunk memory is full of "freed" markers
        void* Block = Pool.Alloc();
        ASSERT_TRUE(Block != nullptr);
        const uint32 Before = EnsureFailureCount();
        Pool.Free(Block);
        EXPECT_EQ(EnsureFailureCount(), Before);
        EXPECT_EQ(Pool.GetLiveBlockCount(), size_t{0});
    }
    SetGlobalMalloc(Previous);
}

#if !defined(NDEBUG)
TEST(PoolAllocator, DebugBuildPoisonsFreedBlocks) {
    FPoolAllocator Pool(64, 16, 4);
    uint8* Block = static_cast<uint8*>(Pool.Alloc());
    std::memset(Block, 0x00, 64);
    Pool.Free(Block);
    EXPECT_TRUE(AllBytesEqual(Block + 16, FPoolAllocator::PoisonByte, 48));
}
#endif

TEST(PoolAllocator, ClearReleasesEverythingAndPoolStaysUsable) {
    FSystemMalloc Custom;
    LMalloc* Previous = SetGlobalMalloc(&Custom);
    {
        FPoolAllocator Pool(32, 16, 4);
        for (int Index = 0; Index < 20; ++Index) {
            Pool.Alloc();
        }
        EXPECT_GT(Custom.GetStats().LiveAllocations, int64{0});
        Pool.Clear();
        EXPECT_EQ(Custom.GetStats().LiveAllocations, int64{0});
        EXPECT_EQ(Pool.GetLiveBlockCount(), size_t{0});
        EXPECT_EQ(Pool.GetCapacityBlocks(), size_t{0});
        EXPECT_EQ(Pool.GetChunkCount(), 0);
        EXPECT_TRUE(Pool.Alloc() != nullptr);
        EXPECT_EQ(Pool.GetCapacityBlocks(), size_t{4});  // growth restarts at the first size
    }
    EXPECT_EQ(Custom.GetStats().LiveAllocations, int64{0});
    SetGlobalMalloc(Previous);
}

TEST(PoolAllocator, RandomAllocFreeKeepsBlocksUnique) {
    FPoolAllocator Pool(24, 16, 8);
    std::mt19937 Random(12345);
    std::vector<uint8*> Live;
    std::set<void*> LiveSet;
    for (int Step = 0; Step < 20000; ++Step) {
        const bool bAlloc = Live.empty() || (Random() % 3) != 0;
        if (bAlloc) {
            uint8* Block = static_cast<uint8*>(Pool.Alloc());
            ASSERT_TRUE(Block != nullptr);
            ASSERT_TRUE(LiveSet.insert(Block).second);
            std::memset(Block, 0x3C, 24);
            Live.push_back(Block);
        } else {
            const size_t Pick = Random() % Live.size();
            uint8* Block = Live[Pick];
            EXPECT_TRUE(AllBytesEqual(Block, 0x3C, 24));
            Pool.Free(Block);
            LiveSet.erase(Block);
            Live[Pick] = Live.back();
            Live.pop_back();
        }
    }
    EXPECT_EQ(Pool.GetLiveBlockCount(), Live.size());
    for (uint8* Block : Live) {
        Pool.Free(Block);
    }
    EXPECT_EQ(Pool.GetLiveBlockCount(), size_t{0});
}

TEST(PoolAllocator, ChunksComeFromLMalloc) {
    FSystemMalloc Custom;
    LMalloc* Previous = SetGlobalMalloc(&Custom);
    {
        FPoolAllocator Pool(32, 16, 4);
        Pool.Alloc();
        EXPECT_EQ(Custom.GetStats().LiveAllocations, int64{1});
        EXPECT_EQ(Custom.GetStats().BytesInUse, static_cast<int64>(Pool.GetStride() * 4));
    }
    EXPECT_EQ(Custom.GetStats().LiveAllocations, int64{0});
    SetGlobalMalloc(Previous);
}

// -------------------------------------------------------------- TPoolAllocator

TEST(TypedPoolAllocator, NewRunsConstructorAndDeleteRunsDestructor) {
    GLiveTracked = 0;
    TPoolAllocator<FTracked> Pool(4);
    FTracked* A = Pool.New(7);
    FTracked* B = Pool.New(9);
    ASSERT_TRUE(A != nullptr);
    ASSERT_TRUE(B != nullptr);
    EXPECT_EQ(A->Value, 7);
    EXPECT_EQ(B->Value, 9);
    EXPECT_EQ(GLiveTracked, 2);
    EXPECT_EQ(Pool.GetLiveCount(), size_t{2});
    Pool.Delete(A);
    EXPECT_EQ(GLiveTracked, 1);
    Pool.Delete(B);
    EXPECT_EQ(GLiveTracked, 0);
    EXPECT_EQ(Pool.GetLiveCount(), size_t{0});
}

TEST(TypedPoolAllocator, DeleteNullIsIgnored) {
    TPoolAllocator<FTracked> Pool;
    Pool.Delete(nullptr);
    EXPECT_EQ(Pool.GetLiveCount(), size_t{0});
}

TEST(TypedPoolAllocator, HonorsOverAlignedTypes) {
    TPoolAllocator<FCacheLineBlock> Pool(4);
    for (int Index = 0; Index < 10; ++Index) {
        FCacheLineBlock* Block = Pool.New();
        ASSERT_TRUE(Block != nullptr);
        EXPECT_TRUE(FMemoryUtil::IsPointerAligned(Block, 64));
    }
}

TEST(TypedPoolAllocator, ReusesDeletedSlots) {
    TPoolAllocator<FPlainVector> Pool(4);
    FPlainVector* First = Pool.New(1.0f, 2.0f, 3.0f);
    Pool.Delete(First);
    FPlainVector* Second = Pool.New(4.0f, 5.0f, 6.0f);
    EXPECT_TRUE(First == Second);
    EXPECT_EQ(Second->X, 4.0f);
    Pool.Delete(Second);
}
