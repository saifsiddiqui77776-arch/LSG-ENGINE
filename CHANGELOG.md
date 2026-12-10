# Changelog
- Android foundation repair (`fix/android-foundation`): restore the current Core CMake target with PIC and a Core startup log; require persistent signing credentials from GitHub Secrets with explicit missing-secret errors and temporary keystore cleanup; enable sensor landscape. Added Termux signing setup instructions. CI verification pending; Phase 5 remains unstarted.
- Phase 4.9: added a one-million-object incremental GC stress test with separate reachable/unreachable rings, owned array payloads, inherited/nested references, bounded collection, weak expiration, exact destruction counts and registry reuse. A second test validates binary/JSON, metadata, pre-edit capture and GC together. Host CI gains a separate stress CTest process/log artifact and AddressSanitizer/LeakSanitizer object-model job with XML results. Host CTest, 100 ASan/LSan tests, Release benchmarks and Android APK passed for `339dad6`; real-device validation remains open.
- Phase 4.8: HeaderTool accepts quoted Category/DisplayName/Tooltip/ClampMin/ClampMax metadata with duplicate/unsafe annotation diagnostics. Property accessors expose Details hints and finite numeric bounds. `LObject::Modify()` forwards pre-edit capture for eligible Transactional objects through a scoped thread-local `IObjectModificationHandler`, with nested restoration, suspension and recursion suppression. Added 8 C++ and 3 Python tests plus editing API documentation. Full undo/redo remains Phase 11. Host tests, scanner tests, Release benchmarks and Android APK passed for `32f343a`.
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
- Phase 4.5: `FObjectRegistry::CollectGarbageStep` incrementally scans explicit roots, marks reflected strong links and local outers, and sweeps unreachable objects within an object budget. Registry mutations cancel pending work; callers cancel before editing roots/links. Ordered path storage keeps children alive only as needed and destroys them before their outers, including explicit removal and shutdown. Added 12 GC regression tests covering cycles, nested references, weak/soft expiration, registry isolation, cancellation, budgets and a 4097-object graph.
- Phase 4.6: `FBinaryWriter`/`FBinaryReader` encode all current reflected value types, structs and nested arrays using bounded little-endian data and tagged fields. `FBinaryObjectArchive` snapshots persistent registry objects with stable GUIDs, classes, local outers and cyclic/forward references; staged loads reject malformed data and destination conflicts before ownership transfer. Unknown fields are skipped, missing fields retain defaults and incompatible known types fail. Disk saves use atomic file replacement. `LPackage` now reports its reflected class. Added 21 binary archive regression tests and format/API documentation; Host tests (including Release benchmarks) and Android APK passed for `52ac495`.
- Phase 4.7: `FJsonObjectArchive` adds readable deterministic versioned UTF-8 JSON snapshots with typed fields, exact 64-bit integer tokens, round-trip floats and nonfinite bit strings, Unicode/control escaping, bounded strict parsing and atomic file saves. Imports reuse binary schema validation and staged graph loading. Added 11 regression tests, including truncated files and reflected-array limits independent of structural JSON arrays, and JSON API/format documentation; Host tests (including Release benchmarks) and Android APK passed for `843ee64`.
