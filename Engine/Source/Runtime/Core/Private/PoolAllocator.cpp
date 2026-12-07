#include "Memory/PoolAllocator.h"

#include <algorithm>
#include <cstring>
#include <limits>

#include "Assert.h"
#include "Logging.h"

namespace {
constexpr uint64 FreedMarker = 0x4C53475052454544ull;  // "LSGPREED"
}

FPoolAllocator::FPoolAllocator(size_t InBlockSize, size_t InBlockAlignment,
                               uint32 InFirstChunkBlocks)
    : Source(&GetGlobalMalloc()) {
    check(InBlockSize > 0);
    check(FMemoryUtil::IsPowerOfTwo(InBlockAlignment));

    BlockSize = InBlockSize;
    Alignment = std::max(InBlockAlignment, FMemoryUtil::DefaultAlignment);
    Stride = FMemoryUtil::AlignUp(std::max(InBlockSize, sizeof(FFreeNode)), Alignment);
    FirstChunkBlocks = std::clamp<uint32>(InFirstChunkBlocks, 1, MaxBlocksPerChunk);
    NextChunkBlocks = FirstChunkBlocks;
}

FPoolAllocator::~FPoolAllocator() {
    if (LiveCount != 0) {
        LOG(LogCore, Warning, "FPoolAllocator destroyed with %zu live blocks", LiveCount);
    }
    Clear();
}

bool FPoolAllocator::AddChunk() {
    const size_t Count = NextChunkBlocks;
    if (Stride > std::numeric_limits<size_t>::max() / Count) {
        return false;
    }
    uint8* Data = static_cast<uint8*>(Source->Malloc(Stride * Count, Alignment));
    if (Data == nullptr) {
        return false;
    }
    Chunks.Add(FChunk{Data, Count});
    BumpNext = Data;
    BumpEnd = Data + Stride * Count;
    CapacityBlocks += Count;
    NextChunkBlocks = std::min<uint32>(NextChunkBlocks * 2, MaxBlocksPerChunk);
    return true;
}

void* FPoolAllocator::Alloc() {
    if (FreeHead != nullptr) {
        FFreeNode* Node = FreeHead;
        FreeHead = Node->Next;
        Node->Marker = 0;
        ++LiveCount;
        return Node;
    }
    if (BumpNext == BumpEnd && !AddChunk()) {
        return nullptr;
    }
    // Fresh chunk memory is uninitialized and may still hold a stale free marker from an earlier
    // owner of the same heap memory; clear it so Free cannot mistake a live block for a freed one.
    FFreeNode* Node = reinterpret_cast<FFreeNode*>(BumpNext);
    Node->Marker = 0;
    BumpNext += Stride;
    ++LiveCount;
    return Node;
}

bool FPoolAllocator::Owns(const void* Pointer) const {
    const std::uintptr_t Address = reinterpret_cast<std::uintptr_t>(Pointer);
    for (const FChunk& Chunk : Chunks) {
        const std::uintptr_t Begin = reinterpret_cast<std::uintptr_t>(Chunk.Data);
        const std::uintptr_t End = Begin + Chunk.BlockCount * Stride;
        if (Address >= Begin && Address < End) {
            return (Address - Begin) % Stride == 0;
        }
    }
    return false;
}

void FPoolAllocator::Free(void* Pointer) {
    if (Pointer == nullptr) {
        return;
    }
    if (!ensure(Owns(Pointer))) {
        return;  // not a block of this pool
    }
    uint8* Bytes = static_cast<uint8*>(Pointer);
    // Blocks of the current chunk that were never handed out cannot be freed.
    if (!ensure(!(Bytes >= BumpNext && Bytes < BumpEnd))) {
        return;
    }
    FFreeNode* Node = static_cast<FFreeNode*>(Pointer);
    if (!ensure(Node->Marker != FreedMarker)) {
        return;  // double free
    }

#if !defined(NDEBUG)
    std::memset(Bytes + sizeof(FFreeNode), PoisonByte, Stride - sizeof(FFreeNode));
#endif
    Node->Marker = FreedMarker;
    Node->Next = FreeHead;
    FreeHead = Node;
    --LiveCount;
}

void FPoolAllocator::Clear() {
    for (const FChunk& Chunk : Chunks) {
        Source->Free(Chunk.Data);
    }
    Chunks.Reset();
    FreeHead = nullptr;
    BumpNext = nullptr;
    BumpEnd = nullptr;
    LiveCount = 0;
    CapacityBlocks = 0;
    NextChunkBlocks = FirstChunkBlocks;
}
