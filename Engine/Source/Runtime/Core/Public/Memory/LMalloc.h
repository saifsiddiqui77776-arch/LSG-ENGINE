#pragma once

#include <atomic>

#include "CoreTypes.h"
#include "Memory/MemoryUtils.h"

/** Snapshot of the counters an allocator keeps about itself. */
struct FMallocStats {
    int64 BytesInUse = 0;       ///< Sum of the sizes of all live allocations.
    int64 PeakBytesInUse = 0;   ///< Highest BytesInUse seen so far.
    int64 LiveAllocations = 0;  ///< Number of allocations not freed yet.
    uint64 TotalAllocations = 0;///< Number of successful Malloc calls (Realloc counts too).
};

/**
 * Interface of the engine's general purpose allocator. Everything in the engine that needs raw
 * memory goes through the active LMalloc (see GetGlobalMalloc), so tools such as leak tracking
 * or a different backend can be swapped in at startup.
 *
 * Rules shared by all implementations:
 * - Alignment must be a power of two; values below FMemoryUtil::DefaultAlignment are raised to it.
 * - Malloc(0) returns nullptr. Malloc returns nullptr when the system is out of memory.
 * - Free(nullptr) does nothing.
 * - Memory must be freed by the same allocator that returned it.
 * - All methods are thread-safe.
 */
class LMalloc {
public:
    virtual ~LMalloc() = default;

    virtual void* Malloc(size_t Size, size_t Alignment) = 0;

    /**
     * Resizes an allocation, keeping min(old, new) bytes. Realloc(nullptr, N) is Malloc(N),
     * Realloc(P, 0) frees P and returns nullptr. On failure returns nullptr and leaves P valid.
     */
    virtual void* Realloc(void* Pointer, size_t NewSize, size_t Alignment) = 0;

    virtual void Free(void* Pointer) = 0;

    /** Size that was requested for a live allocation (not the padded size); 0 for nullptr. */
    virtual size_t GetAllocationSize(const void* Pointer) const = 0;

    virtual FMallocStats GetStats() const = 0;
    virtual const char* GetName() const = 0;
};

/**
 * Default allocator, a thin layer over the C heap. Every allocation carries a small header
 * (original pointer, requested size, magic) in front of the user pointer, so any alignment
 * works on every platform and Free can verify the pointer: a pointer that did not come from
 * this allocator (or was already freed and its header overwritten) stops the program with
 * check(). Double free detection is best effort.
 */
class FSystemMalloc final : public LMalloc {
public:
    /**
     * @param bInPublishStats when true, every allocation also updates the "Malloc.*" stat
     *        counters of group "Memory" (see Stats.h). Only the process default uses this.
     */
    explicit FSystemMalloc(bool bInPublishStats = false) : bPublishStats(bInPublishStats) {}

    void* Malloc(size_t Size, size_t Alignment) override;
    void* Realloc(void* Pointer, size_t NewSize, size_t Alignment) override;
    void Free(void* Pointer) override;
    size_t GetAllocationSize(const void* Pointer) const override;
    FMallocStats GetStats() const override;
    const char* GetName() const override { return "SystemMalloc"; }

private:
    void RecordAlloc(size_t Size);
    void RecordFree(size_t Size);

    std::atomic<int64> BytesInUse{0};
    std::atomic<int64> PeakBytesInUse{0};
    std::atomic<int64> LiveAllocations{0};
    std::atomic<uint64> TotalAllocations{0};
    bool bPublishStats;
};

/** The active allocator. Never null; the process default FSystemMalloc unless replaced. */
LMalloc& GetGlobalMalloc();

/**
 * Installs a new active allocator (nullptr restores the default) and returns the previous one.
 * Call it at startup before other threads allocate. Memory handed out by the old allocator
 * must still be freed through it, and the new allocator must outlive all its allocations.
 */
LMalloc* SetGlobalMalloc(LMalloc* NewMalloc);

/** Convenience front end for the active allocator. */
struct FMemory {
    static void* Malloc(size_t Size, size_t Alignment = FMemoryUtil::DefaultAlignment) {
        return GetGlobalMalloc().Malloc(Size, Alignment);
    }
    static void* Realloc(void* Pointer, size_t NewSize,
                         size_t Alignment = FMemoryUtil::DefaultAlignment) {
        return GetGlobalMalloc().Realloc(Pointer, NewSize, Alignment);
    }
    static void Free(void* Pointer) { GetGlobalMalloc().Free(Pointer); }
    static size_t GetAllocationSize(const void* Pointer) {
        return GetGlobalMalloc().GetAllocationSize(Pointer);
    }
};
