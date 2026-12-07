#include "Memory/LinearAllocator.h"

#include <algorithm>

#include "Assert.h"

FLinearAllocator::FLinearAllocator(size_t InCapacity)
    : Source(&GetGlobalMalloc()), bOwnsBuffer(true) {
    Buffer = static_cast<uint8*>(Source->Malloc(InCapacity, FMemoryUtil::DefaultAlignment));
    Capacity = Buffer != nullptr ? InCapacity : 0;
}

FLinearAllocator::FLinearAllocator(void* InBuffer, size_t InCapacity)
    : Buffer(static_cast<uint8*>(InBuffer)), Capacity(InBuffer != nullptr ? InCapacity : 0) {}

FLinearAllocator::~FLinearAllocator() {
    if (bOwnsBuffer && Buffer != nullptr) {
        Source->Free(Buffer);
    }
}

void* FLinearAllocator::Alloc(size_t Size, size_t Alignment) {
    if (Size == 0 || Buffer == nullptr) {
        return nullptr;
    }
    check(FMemoryUtil::IsPowerOfTwo(Alignment));

    // Alignment is relative to the real address, not to the start of the block.
    const size_t Current = reinterpret_cast<std::uintptr_t>(Buffer) + Offset;
    const size_t Padding = FMemoryUtil::AlignUp(Current, Alignment) - Current;
    const size_t Remaining = Capacity - Offset;
    if (Padding > Remaining || Size > Remaining - Padding) {
        return nullptr;
    }

    void* Result = Buffer + Offset + Padding;
    Offset += Padding + Size;
    Peak = std::max(Peak, Offset);
    return Result;
}

void FLinearAllocator::Rewind(size_t Marker) {
    check(Marker <= Offset);
    Offset = Marker;
}

bool FLinearAllocator::Owns(const void* Pointer) const {
    const std::uintptr_t Address = reinterpret_cast<std::uintptr_t>(Pointer);
    const std::uintptr_t Begin = reinterpret_cast<std::uintptr_t>(Buffer);
    return Buffer != nullptr && Address >= Begin && Address < Begin + Capacity;
}
