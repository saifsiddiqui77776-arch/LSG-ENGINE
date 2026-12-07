#include "Memory/FrameAllocator.h"

#include <algorithm>
#include <cstring>
#include <limits>

#include "Assert.h"

FFrameAllocator::FFrameAllocator(size_t InInitialBlockSize)
    : Source(&GetGlobalMalloc()), InitialBlockSize(std::max<size_t>(InInitialBlockSize, 1)) {}

FFrameAllocator::~FFrameAllocator() {
    for (const FBlock& Block : Blocks) {
        Source->Free(Block.Data);
    }
}

void* FFrameAllocator::TryAllocFromBlock(FBlock& Block, size_t Size, size_t Alignment) {
    const size_t Current = reinterpret_cast<std::uintptr_t>(Block.Data) + Block.Used;
    const size_t Padding = FMemoryUtil::AlignUp(Current, Alignment) - Current;
    const size_t Remaining = Block.Size - Block.Used;
    if (Padding > Remaining || Size > Remaining - Padding) {
        return nullptr;
    }
    void* Result = Block.Data + Block.Used + Padding;
    Block.Used += Padding + Size;
    return Result;
}

bool FFrameAllocator::AddBlock(size_t MinimumSize) {
    // Doubling the total keeps the number of blocks per frame logarithmic.
    const size_t BlockSize = std::max({MinimumSize, InitialBlockSize, TotalCapacity});
    uint8* Data = static_cast<uint8*>(Source->Malloc(BlockSize, FMemoryUtil::DefaultAlignment));
    if (Data == nullptr) {
        return false;
    }
    Blocks.Add(FBlock{Data, BlockSize, 0});
    TotalCapacity += BlockSize;
    CurrentBlock = Blocks.Num() - 1;
    return true;
}

void* FFrameAllocator::Alloc(size_t Size, size_t Alignment) {
    if (Size == 0) {
        return nullptr;
    }
    check(FMemoryUtil::IsPowerOfTwo(Alignment));

    void* Result = nullptr;
    for (int32 Index = CurrentBlock; Index < Blocks.Num() && Result == nullptr; ++Index) {
        Result = TryAllocFromBlock(Blocks[Index], Size, Alignment);
        if (Result != nullptr) {
            CurrentBlock = Index;
        }
    }

    if (Result == nullptr) {
        // A fresh block must fit Size even with the worst-case alignment padding.
        if (Size > std::numeric_limits<size_t>::max() - Alignment) {
            return nullptr;
        }
        if (!AddBlock(Size + Alignment)) {
            return nullptr;
        }
        Result = TryAllocFromBlock(Blocks.Last(), Size, Alignment);
        check(Result != nullptr);
    }

    FrameUsed += Size;
    PeakFrameUsed = std::max(PeakFrameUsed, FrameUsed);
    return Result;
}

void FFrameAllocator::PoisonUsedMemory() {
#if !defined(NDEBUG)
    for (const FBlock& Block : Blocks) {
        std::memset(Block.Data, PoisonByte, Block.Used);
    }
#endif
}

void FFrameAllocator::NewFrame() {
    ++FrameNumber;
    PoisonUsedMemory();

    if (Blocks.Num() > 1) {
        size_t SumUsed = 0;
        for (const FBlock& Block : Blocks) {
            SumUsed += Block.Used;
        }
        const size_t MergedSize = std::max(InitialBlockSize, SumUsed + SumUsed / 8);
        uint8* Merged =
            static_cast<uint8*>(Source->Malloc(MergedSize, FMemoryUtil::DefaultAlignment));
        if (Merged != nullptr) {
            for (const FBlock& Block : Blocks) {
                Source->Free(Block.Data);
            }
            Blocks.Reset();
            Blocks.Add(FBlock{Merged, MergedSize, 0});
            TotalCapacity = MergedSize;
        }
    }

    // Covers the single block case and a failed merge (all blocks are kept and reused).
    for (FBlock& Block : Blocks) {
        Block.Used = 0;
    }
    CurrentBlock = 0;
    FrameUsed = 0;
}
