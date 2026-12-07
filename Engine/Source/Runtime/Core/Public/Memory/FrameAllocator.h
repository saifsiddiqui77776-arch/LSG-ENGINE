#pragma once

#include <new>
#include <type_traits>
#include <utility>

#include "Containers/Array.h"
#include "CoreTypes.h"
#include "Memory/LMalloc.h"
#include "Memory/MemoryUtils.h"

/**
 * Per-frame scratch allocator. Everything allocated during a frame is thrown away at once by
 * NewFrame(). Unlike FLinearAllocator it grows: when the current block is full it adds a
 * bigger one, so Alloc only returns nullptr when the system is out of memory (or Size is 0).
 *
 * At NewFrame, if the frame needed several blocks they are replaced by one block big enough
 * for that usage (plus 12.5 %), so a steady workload settles into a single block and stops
 * calling the heap. In debug builds the used memory is filled with FrameAllocator::PoisonByte
 * at NewFrame to expose pointers kept across frames.
 *
 * - Objects made with New must be trivially destructible: no destructor ever runs.
 * - Not thread-safe; use one allocator per thread (for example per worker).
 */
class FFrameAllocator {
public:
    static constexpr size_t DefaultBlockSize = 64 * 1024;
    static constexpr uint8 PoisonByte = 0xDD;

    explicit FFrameAllocator(size_t InInitialBlockSize = DefaultBlockSize);
    ~FFrameAllocator();

    FFrameAllocator(const FFrameAllocator&) = delete;
    FFrameAllocator& operator=(const FFrameAllocator&) = delete;

    /** Uninitialized memory aligned to Alignment (power of two), valid until NewFrame(). */
    void* Alloc(size_t Size, size_t Alignment = FMemoryUtil::DefaultAlignment);

    /** Constructs one T that lives until NewFrame(). */
    template <typename T, typename... Args>
    T* New(Args&&... InArgs) {
        static_assert(std::is_trivially_destructible_v<T>,
                      "FFrameAllocator never runs destructors");
        void* Memory = Alloc(sizeof(T), alignof(T));
        return Memory != nullptr ? ::new (Memory) T(std::forward<Args>(InArgs)...) : nullptr;
    }

    /** Invalidates everything allocated this frame and starts the next frame. */
    void NewFrame();

    /** Bytes handed out (including alignment padding) since the last NewFrame. */
    size_t GetUsedBytes() const { return FrameUsed; }
    /** Highest GetUsedBytes() reached in any frame. */
    size_t GetPeakFrameBytes() const { return PeakFrameUsed; }
    /** Total size of all blocks currently held. */
    size_t GetCapacity() const { return TotalCapacity; }
    int32 GetBlockCount() const { return Blocks.Num(); }
    /** Number of NewFrame calls so far. */
    uint64 GetFrameNumber() const { return FrameNumber; }

private:
    struct FBlock {
        uint8* Data;
        size_t Size;
        size_t Used;
    };

    static void* TryAllocFromBlock(FBlock& Block, size_t Size, size_t Alignment);
    bool AddBlock(size_t MinimumSize);
    void PoisonUsedMemory();

    LMalloc* Source = nullptr;
    size_t InitialBlockSize = 0;
    TArray<FBlock> Blocks;
    int32 CurrentBlock = 0;
    size_t TotalCapacity = 0;
    size_t FrameUsed = 0;
    size_t PeakFrameUsed = 0;
    uint64 FrameNumber = 0;
};
