# LSGCore benchmark log

- Date: Dec  8 2026
- Platform: Android arm64
- Build: Release (NDEBUG)
- Hardware threads: 8 (CPU topology: 2 performance, 6 efficiency)
- Method: best of 7 runs, nanoseconds per operation (lower is better)

| Group | Benchmark | ns/op | ops per run |
|---|---|---:|---:|
| Array | TArray<int32>::Add | 7.59 | 1000000 |
| Array | TArray<int32>::Add (Reserve) | 4.68 | 1000000 |
| Array | TArray<int32> iterate+sum | 0.41 | 1000000 |
| Array | TArray<uint8>::SetNum(1 MiB) | 511153.85 | 20 |
| Map | TMap<int32,int32>::Add | 184.12 | 200000 |
| Map | TMap<int32,int32>::Find | 43.18 | 1000000 |
| Set | TSet<int32>::Add | 144.23 | 200000 |
| SparseArray | TSparseArray<int32> Add+Remove | 12.52 | 200000 |
| String | LString concat (short) | 34.72 | 500000 |
| String | LString::Printf | 685.50 | 300000 |
| String | LString::Split (8 parts) | 6405.70 | 100000 |
| Name | LName(const char*) existing | 188.17 | 1000000 |
| Math | FVector dot+cross+add | 5.07 | 5000000 |
| Math | FMatrix multiply | 5.93 | 2000000 |
| Math | FMatrix::TransformPosition | 7.37 | 5000000 |
| Math | FQuat multiply+RotateVector | 13.13 | 5000000 |
| Memory | std::malloc+free (64 B) | 109.40 | 2000000 |
| Memory | FMemory::Malloc+Free (64 B) | 3341.88 | 2000000 |
| Memory | FPoolAllocator Alloc+Free (64 B) | 9.02 | 2000000 |
| Memory | FLinearAllocator Alloc (64 B) | 5.97 | 2000000 |
| Memory | FFrameAllocator Alloc (64 B) | 7.73 | 2000000 |
| Delegate | Multicast Broadcast (4 listeners) | 23.43 | 2000000 |
| Jobs | Schedule+WaitForAll (empty job) | 668.59 | 100000 |
| Jobs | Schedule+Wait one job (latency) | 9245.57 | 20000 |
| Jobs | ParallelFor 1M elements (sqrt) | 1.85 | 1048576 |
| Files | VFS ReadAll memory mount (4 KiB) | 928.66 | 200000 |
| Files | FVfsPath::Normalize | 805.10 | 1000000 |
| Files | FPlatformFile::WriteFile 1 MiB (fsync) | 4003930.70 | 10 |
| Files | FPlatformFile::ReadFile 1 MiB | 510906.14 | 50 |
| Files | FAsyncFileIO ReadAsync 1 MiB (queue+wait) | 4130338.46 | 50 |
| Config | FConfigFile::ApplyText (1000 keys) | 954719.20 | 20 |
| Config | FConfigFile::GetInt (lookup) | 249.24 | 1000000 |
| Config | FConfigFile::ToText (1000 keys) | 89800.00 | 20 |
| Console | TConsoleVariable<int32> read | 2.98 | 20000000 |
| Console | TConsoleVariable<float>::Set | 745.15 | 1000000 |
| Console | FConsoleManager::Execute "bench.int 7" | 669.92 | 200000 |
| Console | FConsoleManager::FindVariable | 84.57 | 2000000 |
| CommandLine | FCommandLine::Parse (8 options) | 4629.79 | 100000 |
