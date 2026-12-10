# Object-model validation (Phase 4.9)

This step checks the implemented Phase 4 APIs together and adds a one-million-object GC test.
All C++ builds and executions run on GitHub Actions; the phone is used for editing and pushing.

## One-million-object test

`ObjectModelStressTests.MillionObjectsRetainReachableRingAndReclaimAllOwnedPayloads` creates
exactly 1,000,000 reflected objects in a registry, split into two disjoint 500,000-object rings.
Each object owns a dynamically allocated two-integer payload. Most edges use an inherited
object property; every 1024th edge instead uses an inline struct's array, with duplicate and
null entries. Only the first ring has a root. Names are deterministic, GUIDs use the normal
object constructor, and weak references sample both rings, including their ends.

The test cancels an initial partial root scan and restarts incremental GC with a 4096-object
budget. It requires exactly 500,000 objects to survive, exactly 500,000 destructors to run,
and all sampled garbage weak references to expire. It then traverses the entire retained
ring, checking every payload and path lookup. After removing the root at a safe point, it
requires an empty registry, exactly 1,000,000 destructions and expired survivor weak references.
Finally, it creates and clears a fresh object to verify registry reuse.

Collection loops have bounds derived from three passes over the initial object count, and
CTest enforces a 300-second timeout. The test logs construction, retain-and-verify and reclaim
wall times plus incremental call counts. Timings are diagnostics, not performance thresholds
or device benchmarks. A finite object budget is not a wall-clock/frame-time guarantee.

## API integration test

`ObjectModelStressTests.ArchivesMetadataModificationAndGarbageCollectionWorkTogether` creates
a package and nested cyclic graph with inherited properties and arrays inside inline structs.
A modification handler captures an array before editing. Both binary and JSON archives must
preserve the edited values, GUIDs, local outers and shared/cyclic links. The loaded class must
expose inherited fields and Details metadata. Loaded graphs survive while rooted and become
fully collectible after the root is removed. Full undo history remains Phase 11 work.

## CI and leak evidence

Both tests are manually registered through `ObjectModelStressTests.cpp` in the core test target.
CTest runs the stress suite in its own process as `LSGObjectModelStress`; `LSGCoreTests` runs
the remaining tests. The Host tests workflow uploads `host-test-log`, including successful
stress output, and retains the existing Release benchmark artifact.

The additional `object-sanitizers` job builds first-party core, tests and GoogleTest with
`-fsanitize=address -fno-omit-frame-pointer` through `LSG_ENABLE_ASAN=ON`. It runs the object,
reflection, archives, metadata, modification, scanner integration, GC and stress tests with
`ASAN_OPTIONS=detect_leaks=1:halt_on_error=1` and a nonzero LeakSanitizer error exit code. It
uploads GoogleTest XML as `object-sanitizers`. This job is part of the Host tests workflow;
the workflow cannot succeed if sanitizer validation fails. No suppressions are installed.

Destructor counts establish that registry-owned objects are reclaimed. AddressSanitizer
checks instrumented memory access, while LeakSanitizer checks unreachable allocations at
process exit. Names and reflection descriptors intentionally remain globally reachable until
shutdown; an empty registry does not imply that process RSS or allocator capacity returns to
its starting value. Passing these tests is evidence for the exercised paths, not a general
proof that all future engine code is leak-free.

## Verified run (`339dad6`)

[Host tests and sanitizers](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48487456234)
and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48487456362)
passed. The regular stress CTest completed in 9.38 seconds. The instrumented job passed
100 tests from 12 suites with no ASan/LSan errors reported. Its million-object diagnostic was:

```text
[Stress] objects=1000000 budget=4096 build=26.694s retain_and_verify=5.396s reclaim=0.933s steps=611/245
```

These are GitHub runner measurements with sanitizer overhead, not Android timings.

## Remaining limits

The established phase scope covers the current reflected value types. Maps and weak/soft
properties still lack reflection descriptors, and function invocation remains unimplemented.
Asset loading, redirects and editor undo history belong to later phases. These limits remain
explicit in PROJECT_STATE rather than being marked complete by a stress-test result.

Real arm64 device tests, Android sanitizers, thermal behavior and resident-memory measurements
remain open. Android APK success verifies packaging/build compatibility; the current app does
not link/run LSGCore. Phase 5 follows this host validation; device validation remains a tracked
follow-up from Phase 3.
