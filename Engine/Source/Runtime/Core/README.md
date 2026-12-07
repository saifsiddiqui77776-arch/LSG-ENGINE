# Core (LCore)
Foundation module: base types, assert/ensure, logging. More in Phase 3.x.
Tests: Engine/Source/Runtime/Core/Tests (GoogleTest, run by CI "Host tests").
Stats: `Stats.h` (named atomic counters, registry, scoped timer). Memory: `Memory/LMalloc.h` (global allocator), `Memory/LinearAllocator.h`, `Memory/FrameAllocator.h`, `Memory/PoolAllocator.h`.
