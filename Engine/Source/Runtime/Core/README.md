# Core (LCore)
Foundation module: base types, assert/ensure, logging, containers, math, time, stats, memory, jobs, files, config, console and command line.
Tests: Engine/Source/Runtime/Core/Tests (GoogleTest, run by CI "Host tests"). Benchmarks: Engine/Source/Runtime/Core/Benchmarks (LSGCoreBench, results in Docs/BenchmarkLog.md).

| Area | Headers |
|---|---|
| Base | `CoreTypes.h`, `Assert.h`, `Logging.h`, `Name.h`, `Delegates.h`, `Guid.h`, `Time.h`, `TimerManager.h` |
| Containers | `Containers/Array.h`, `Optional.h`, `SparseArray.h`, `Set.h`, `Map.h`, `Variant.h`, `LString.h` |
| Math | `Math/*.h` (float, NEON on arm64) |
| Stats and memory | `Stats.h`, `Memory/LMalloc.h`, `LinearAllocator.h`, `FrameAllocator.h`, `PoolAllocator.h` |
| Objects and reflection | `Objects/Object.h`, `Reflection/Property.h`, `Reflection/Enum.h`, `Reflection/Struct.h`, `Reflection/Reflection.h` |
| Binary serialization | `Serialization/BinaryArchive.h` (bounded little-endian values and tagged fields), `Serialization/ObjectArchive.h` (versioned registry snapshots and atomic file save); [format/API](../../../../Docs/BinarySerialization.md) |
| Jobs | `Jobs/CpuTopology.h` (big/little cores), `Jobs/JobSystem.h` (FJobSystem: Schedule, prerequisites, ParallelFor, Wait) |
| Files | `Files/PlatformFile.h` (disk), `Files/VirtualFileSystem.h` (mounts, overlay, FVfsPath), `Files/AsyncFileIO.h` (background reads and writes) |
| Config and console | `Config/ConfigFile.h` (INI, layers), `Console/ConsoleManager.h` (variables, commands, Execute), `CommandLine.h`, `Misc/Parse.h` |

Rules worth knowing:
- Threads: containers, strings, delegates, timers, FConfigFile and FConfigCache are game-thread only. FJobSystem, FVirtualFileSystem, FAsyncFileIO, FConsoleManager and the value of a console variable are thread-safe.
- Virtual file paths start with `/`, are case-sensitive and cannot climb above the root with `..`.
- Console variables: `static TConsoleVariable<int32> CVarFoo("r.Foo", 1, "help");` then `CVarFoo.Get()`. A change from a weaker source (config file) never overwrites a stronger one (command line, console).
- LSGCore is built with `-fno-exceptions -fno-rtti`. Keep new public classes without virtual functions unless they are real interfaces, and run sanitizers with `-fno-sanitize=vptr`.
- Binary loading runs at a game-thread safe point, adds objects after full validation and rejects path/GUID conflicts. Root loaded objects before GC; runtime flags are not serialized. Register generated/native classes first.
