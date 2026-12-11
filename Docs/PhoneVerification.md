# Phone Verification Log
Device: realme RMX3785, Android 15, Mali-G57 MC2, 2400x1080

## Passed (11 Dec 2026)
| Check | Result | Ref |
|---|---|---|
| Vulkan render | 57-61 FPS, validationErrors=0 | Phase 6 |
| Resume cycles | PASS | Phase 6 |
| Pre-rotation 180 | PASS, preTransform 1<->3, cube correct | Phase 6 |
| Recreate focus fix (INPUT/CUBE) | 34 FPS lines in 40s logcat, focus 0->1 on every recreate, Vulkan + GLES both render | PR #10, cc396db |
| Unicode test | 10/10 with 500ms wait after setText | PR #9 |
| Phase5DeviceTest suite | 6 tests OK on 6ae3eb4 (clipboard failed once, then 3/3) | Phase 5 |
| CI | Host tests #107, Android APK #112 green | PR #10 |

## Phase 3 (11 Dec)

Device: realme RMX3785, Android 15, arm64. Artifact: `lsg-core-android-arm64`
from PR #14, source commit `af049e3cbe5afb13d5bc359f78de050f695c28ae`.
The saved phone reports in `/data/local/tmp/lsg/` confirm:

| Check | Result |
|---|---|
| Core tests (CTest filter, Debug) | 893 PASS, zero failures/errors/disabled tests, 2.099 s |
| Object stress tests (separate CTest filter, Debug) | 2 PASS, zero failures/errors/disabled tests, 22.902 s |
| Full Core speed benchmark (Release) | PASS, exit code 0 |
| Combined runner | `core=0 stress=0 benchmark=0`, `RESULT: PASS` |

Evidence: `core.txt`, `core-tests.xml`, `core-stress.xml` and
`benchmark-log-android-arm64.md`. The XML timestamps are 11 Dec 2026,
18:27:22 for Core and 18:27:24 for stress. These are results read from
the saved phone run; documentation work did not rerun the binaries.

Benchmark build: Release (`NDEBUG`), Android arm64, 8 hardware threads
(2 performance, 6 efficiency). Method: best of 7 runs, nanoseconds per
operation; lower is better. Full table from the phone report:

| Group | Benchmark | ns/op | ops per run |
|---|---|---:|---:|
| Array | TArray<int32>::Add | 7.02 | 1000000 |
| Array | TArray<int32>::Add (Reserve) | 4.54 | 1000000 |
| Array | TArray<int32> iterate+sum | 0.32 | 1000000 |
| Array | TArray<uint8>::SetNum(1 MiB) | 400780.75 | 20 |
| Map | TMap<int32,int32>::Add | 217.83 | 200000 |
| Map | TMap<int32,int32>::Find | 43.55 | 1000000 |
| Set | TSet<int32>::Add | 162.05 | 200000 |
| SparseArray | TSparseArray<int32> Add+Remove | 14.07 | 200000 |
| String | LString concat (short) | 37.23 | 500000 |
| String | LString::Printf | 724.91 | 300000 |
| String | LString::Split (8 parts) | 6436.00 | 100000 |
| Name | LName(const char*) existing | 192.98 | 1000000 |
| Math | FVector dot+cross+add | 5.26 | 5000000 |
| Math | FMatrix multiply | 6.20 | 2000000 |
| Math | FMatrix::TransformPosition | 7.72 | 5000000 |
| Math | FQuat multiply+RotateVector | 13.77 | 5000000 |
| Memory | std::malloc+free (64 B) | 114.71 | 2000000 |
| Memory | FMemory::Malloc+Free (64 B) | 3221.47 | 2000000 |
| Memory | FPoolAllocator Alloc+Free (64 B) | 9.43 | 2000000 |
| Memory | FLinearAllocator Alloc (64 B) | 6.24 | 2000000 |
| Memory | FFrameAllocator Alloc (64 B) | 9.23 | 2000000 |
| Delegate | Multicast Broadcast (4 listeners) | 23.56 | 2000000 |
| Jobs | Schedule+WaitForAll (empty job) | 648.77 | 100000 |
| Jobs | Schedule+Wait one job (latency) | 7090.07 | 20000 |
| Jobs | ParallelFor 1M elements (sqrt) | 1.89 | 1048576 |
| Files | VFS ReadAll memory mount (4 KiB) | 960.66 | 200000 |
| Files | FVfsPath::Normalize | 808.07 | 1000000 |
| Files | FPlatformFile::WriteFile 1 MiB (fsync) | 4762430.80 | 10 |
| Files | FPlatformFile::ReadFile 1 MiB | 404449.22 | 50 |
| Files | FAsyncFileIO ReadAsync 1 MiB (queue+wait) | 3701421.54 | 50 |
| Config | FConfigFile::ApplyText (1000 keys) | 796353.85 | 20 |
| Config | FConfigFile::GetInt (lookup) | 261.11 | 1000000 |
| Config | FConfigFile::ToText (1000 keys) | 94646.15 | 20 |
| Console | TConsoleVariable<int32> read | 3.35 | 20000000 |
| Console | TConsoleVariable<float>::Set | 785.01 | 1000000 |
| Console | FConsoleManager::Execute "bench.int 7" | 693.64 | 200000 |
| Console | FConsoleManager::FindVariable | 91.69 | 2000000 |
| CommandLine | FCommandLine::Parse (8 options) | 4385.62 | 100000 |

Performance follow-up: `FMemory::Malloc+Free (64 B)` measured 3221.47 ns/op
versus 114.71 ns/op for `std::malloc+free`. Async 1 MiB read with queue/wait
measured 3701421.54 ns/op versus 404449.22 ns/op for the synchronous read.
These paths need later profiling and optimization; no performance fix is
included here. Phase 3 correctness and benchmark recording are complete.

## Pending
- Pipeline cache "loaded/rejected" log missing
- "Vulkan unavailable" logged even when GLES chosen on purpose
- Docs/DesignNotes.md tech-debt line outdated
- Phase 5 hardware: tablet, stylus, OTG/Bluetooth
