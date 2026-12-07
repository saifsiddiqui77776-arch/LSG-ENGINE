#pragma once

#include <new>
#include <utility>

#include "Containers/Array.h"
#include "CoreTypes.h"
#include "Memory/LMalloc.h"
#include "Memory/MemoryUtils.h"

/**
 * Fixed-size block allocator: Alloc and Free are O(1) and blocks never fragment. Memory is
 * taken from LMalloc in chunks; each new chunk holds twice as many blocks as the previous one
 * (up to MaxBlocksPerChunk), so the number of chunks stays small. Blocks of a fresh chunk are
 * handed out one by one, so untouched pages are never written.
 *
 * Blocks are at least 16 bytes and aligned to max(alignment, 16). A freed block stores a free
 * list link and a marker in its first 16 bytes; Free detects foreign pointers and double
 * frees with ensure() and ignores such calls. In debug builds the rest of a freed block is
 * filled with PoisonByte.
 *
 * Not thread-safe. Destroying the pool (or Clear) releases all memory without running any
 * destructors; use TPoolAllocator<T> to construct and destroy objects.
 */
class FPoolAllocator {
public:
    static constexpr uint32 DefaultBlocksPerChunk = 64;
    static constexpr uint32 MaxBlocksPerChunk = 65536;
    static constexpr uint8 PoisonByte = 0xDD;

    /**
     * @param InBlockSize size in bytes of one block (must be > 0).
     * @param InBlockAlignment power of two; raised to FMemoryUtil::DefaultAlignment if smaller.
     * @param InFirstChunkBlocks number of blocks in the first chunk (clamped to 1..Max).
     */
    explicit FPoolAllocator(size_t InBlockSize,
                            size_t InBlockAlignment = FMemoryUtil::DefaultAlignment,
                            uint32 InFirstChunkBlocks = DefaultBlocksPerChunk);
    ~FPoolAllocator();

    FPoolAllocator(const FPoolAllocator&) = delete;
    FPoolAllocator& operator=(const FPoolAllocator&) = delete;

    /** One uninitialized block, or nullptr when the system is out of memory. */
    void* Alloc();

    /** Returns a block. nullptr is ignored; foreign pointers and double frees are ensure()d. */
    void Free(void* Pointer);

    /** True when Pointer is the start of a block inside one of the chunks. */
    bool Owns(const void* Pointer) const;

    /** Releases all chunks. Every pointer handed out becomes invalid. */
    void Clear();

    size_t GetBlockSize() const { return BlockSize; }
    /** Distance in bytes between two neighbouring blocks. */
    size_t GetStride() const { return Stride; }
    size_t GetLiveBlockCount() const { return LiveCount; }
    size_t GetCapacityBlocks() const { return CapacityBlocks; }
    int32 GetChunkCount() const { return Chunks.Num(); }

private:
    struct FChunk {
        uint8* Data;
        size_t BlockCount;
    };
    struct FFreeNode {
        FFreeNode* Next;
        uint64 Marker;
    };

    bool AddChunk();

    LMalloc* Source = nullptr;
    size_t BlockSize = 0;
    size_t Alignment = 0;
    size_t Stride = 0;
    uint32 FirstChunkBlocks = 0;
    uint32 NextChunkBlocks = 0;
    TArray<FChunk> Chunks;
    FFreeNode* FreeHead = nullptr;
    uint8* BumpNext = nullptr;
    uint8* BumpEnd = nullptr;
    size_t LiveCount = 0;
    size_t CapacityBlocks = 0;
};

/** Typed front end for FPoolAllocator: constructs on New and destroys on Delete. */
template <typename T>
class TPoolAllocator {
public:
    explicit TPoolAllocator(uint32 InFirstChunkBlocks = FPoolAllocator::DefaultBlocksPerChunk)
        : Pool(sizeof(T), alignof(T), InFirstChunkBlocks) {}

    /** Constructs a T in a pool block. Returns nullptr when out of memory. */
    template <typename... Args>
    T* New(Args&&... InArgs) {
        void* Memory = Pool.Alloc();
        return Memory != nullptr ? ::new (Memory) T(std::forward<Args>(InArgs)...) : nullptr;
    }

    /** Destroys an object made by New and returns its block. nullptr is ignored. */
    void Delete(T* Object) {
        if (Object == nullptr) {
            return;
        }
        Object->~T();
        Pool.Free(Object);
    }

    size_t GetLiveCount() const { return Pool.GetLiveBlockCount(); }
    FPoolAllocator& GetPool() { return Pool; }

private:
    FPoolAllocator Pool;
};
