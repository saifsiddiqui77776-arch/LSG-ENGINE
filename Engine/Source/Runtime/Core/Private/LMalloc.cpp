#include "Memory/LMalloc.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <limits>

#include "Assert.h"
#include "Stats.h"

namespace {

constexpr uint64 LiveMagic = 0x4C53474D414C4C43ull;  // "LSGMALLC"
constexpr uint64 DeadMagic = 0xDEADDEADDEADDEADull;

/** Sits directly in front of every user pointer. 24 bytes, 8-byte aligned. */
struct FHeader {
    void* Raw;     // pointer returned by std::malloc
    size_t Size;   // size requested by the caller
    uint64 Magic;  // LiveMagic while allocated
};

FHeader* HeaderOf(const void* UserPointer) {
    return reinterpret_cast<FHeader*>(
        reinterpret_cast<std::uintptr_t>(UserPointer) - sizeof(FHeader));
}

/** Stat counters mirrored by the process default allocator. Leaked on purpose. */
struct FMallocStatCounters {
    FStatCounter BytesInUse{"Malloc.BytesInUse", "Memory"};
    FStatCounter LiveAllocations{"Malloc.LiveAllocations", "Memory"};
    FStatCounter TotalAllocations{"Malloc.TotalAllocations", "Memory"};
};

FMallocStatCounters& GetMallocStatCounters() {
    static FMallocStatCounters* Counters = new FMallocStatCounters();
    return *Counters;
}

LMalloc& GetDefaultMalloc() {
    static FSystemMalloc* Default = new FSystemMalloc(true);
    return *Default;
}

std::atomic<LMalloc*> GActiveMalloc{nullptr};

}  // namespace

void FSystemMalloc::RecordAlloc(size_t Size) {
    const int64 Delta = static_cast<int64>(Size);
    const int64 NewBytes = BytesInUse.fetch_add(Delta, std::memory_order_relaxed) + Delta;
    int64 Peak = PeakBytesInUse.load(std::memory_order_relaxed);
    while (NewBytes > Peak &&
           !PeakBytesInUse.compare_exchange_weak(Peak, NewBytes, std::memory_order_relaxed)) {
    }
    LiveAllocations.fetch_add(1, std::memory_order_relaxed);
    TotalAllocations.fetch_add(1, std::memory_order_relaxed);

    if (bPublishStats) {
        FMallocStatCounters& Counters = GetMallocStatCounters();
        Counters.BytesInUse.Add(Delta);
        Counters.LiveAllocations.Increment();
        Counters.TotalAllocations.Increment();
    }
}

void FSystemMalloc::RecordFree(size_t Size) {
    const int64 Delta = static_cast<int64>(Size);
    BytesInUse.fetch_sub(Delta, std::memory_order_relaxed);
    LiveAllocations.fetch_sub(1, std::memory_order_relaxed);

    if (bPublishStats) {
        FMallocStatCounters& Counters = GetMallocStatCounters();
        Counters.BytesInUse.Add(-Delta);
        Counters.LiveAllocations.Decrement();
    }
}

void* FSystemMalloc::Malloc(size_t Size, size_t Alignment) {
    if (Size == 0) {
        return nullptr;
    }
    check(FMemoryUtil::IsPowerOfTwo(Alignment));
    Alignment = std::max(Alignment, FMemoryUtil::DefaultAlignment);

    const size_t Overhead = Alignment + sizeof(FHeader);
    if (Size > std::numeric_limits<size_t>::max() - Overhead) {
        return nullptr;
    }
    void* Raw = std::malloc(Size + Overhead);
    if (Raw == nullptr) {
        return nullptr;
    }

    const std::uintptr_t Start = reinterpret_cast<std::uintptr_t>(Raw) + sizeof(FHeader);
    const std::uintptr_t User = FMemoryUtil::AlignUp(static_cast<size_t>(Start), Alignment);
    FHeader* Header = HeaderOf(reinterpret_cast<void*>(User));
    Header->Raw = Raw;
    Header->Size = Size;
    Header->Magic = LiveMagic;

    RecordAlloc(Size);
    return reinterpret_cast<void*>(User);
}

void FSystemMalloc::Free(void* Pointer) {
    if (Pointer == nullptr) {
        return;
    }
    FHeader* Header = HeaderOf(Pointer);
    check(Header->Magic == LiveMagic);  // foreign pointer, corrupted header or double free
    void* Raw = Header->Raw;
    const size_t Size = Header->Size;
    Header->Magic = DeadMagic;
    RecordFree(Size);
    std::free(Raw);
}

void* FSystemMalloc::Realloc(void* Pointer, size_t NewSize, size_t Alignment) {
    if (Pointer == nullptr) {
        return Malloc(NewSize, Alignment);
    }
    if (NewSize == 0) {
        Free(Pointer);
        return nullptr;
    }
    const size_t OldSize = GetAllocationSize(Pointer);
    void* NewPointer = Malloc(NewSize, Alignment);
    if (NewPointer == nullptr) {
        return nullptr;
    }
    std::memcpy(NewPointer, Pointer, std::min(OldSize, NewSize));
    Free(Pointer);
    return NewPointer;
}

size_t FSystemMalloc::GetAllocationSize(const void* Pointer) const {
    if (Pointer == nullptr) {
        return 0;
    }
    const FHeader* Header = HeaderOf(Pointer);
    check(Header->Magic == LiveMagic);
    return Header->Size;
}

FMallocStats FSystemMalloc::GetStats() const {
    FMallocStats Stats;
    Stats.BytesInUse = BytesInUse.load(std::memory_order_relaxed);
    Stats.PeakBytesInUse = PeakBytesInUse.load(std::memory_order_relaxed);
    Stats.LiveAllocations = LiveAllocations.load(std::memory_order_relaxed);
    Stats.TotalAllocations = TotalAllocations.load(std::memory_order_relaxed);
    return Stats;
}

LMalloc& GetGlobalMalloc() {
    LMalloc* Active = GActiveMalloc.load(std::memory_order_acquire);
    return Active != nullptr ? *Active : GetDefaultMalloc();
}

LMalloc* SetGlobalMalloc(LMalloc* NewMalloc) {
    LMalloc* Previous = GActiveMalloc.exchange(NewMalloc, std::memory_order_acq_rel);
    return Previous != nullptr ? Previous : &GetDefaultMalloc();
}
