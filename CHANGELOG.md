# Changelog
## 0.1.0
- Phase 2: Android skeleton, GLES3 clear screen, FPS counter
## 0.1.1
- Phase 3.8: stat counters (FStatCounter, FStatRegistry, FScopedStatTimer) and memory (LMalloc, FSystemMalloc, FLinearAllocator, FFrameAllocator, FPoolAllocator, TPoolAllocator) with 105 tests
## 0.1.2
- Phase 3.9: job system (FJobSystem, FJobHandle, FCpuTopology): priorities, prerequisites, ParallelFor, big.LITTLE aware workers
- Phase 3.10: FPlatformFile, virtual file system (FVfsPath, FVirtualFileSystem, disk and memory mounts), FAsyncFileIO
- Phase 3.11: FParse, INI config (FConfigFile, FConfigCache), console variables and commands (FConsoleManager)
- Phase 3.12: FCommandLine with -CVars and -ExecCmds
- Benchmarks: LSGCoreBench and Docs/BenchmarkLog.md; Host tests workflow uploads a Release benchmark log
- TArray::SetNum zero-fills trivial types with memset (about 30x faster for byte buffers)
- 298 new tests (786 in total)
## 0.1.3
- Phase 4.1: LObject identity and containment, LPackage, FObjectRegistry
- Phase 4.2: runtime reflection types (LEnum, LStruct, LClass), typed properties with text import/export, FReflectionRegistry, ReflectionTests
- Phase 4.3a: native reflection macros, GetClass and Cast; GetClass stays inline for RTTI-enabled callers.
- Housekeeping: moved the master prompt to Docs, added agent instructions, an opt-in clang-tidy configuration and a risk register; condensed the project state and archived its design details.
- Phase 4.3b: build-time HeaderTool generates module registration for classes, structs, enums, properties and function names. Native object-pointer properties resolve their class lazily.
- Phase 4.4: lazy class default objects supply reflected instance defaults; game-thread weak pointers track identity and typed soft pointers resolve a stored path in an object registry.
- Phase 4.5 (first step): reflection enumerates direct strong object references through inherited fields, inline structs and nested arrays for GC marking.
