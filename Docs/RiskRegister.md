# Risk register

## Roadmap risks ([Master Prompt, Part C](LSG_ENGINE_MASTER_PROMPT.md#honest-risks-read-before-starting))

| Risk | Response |
| --- | --- |
| Scope is multi-year and multi-engineer; generated code still needs debugging. | Review each phase, budget fix iterations and test on real devices. |
| Later editors depend on the UI, RHI and viewport. | Finish foundations (phases 1–16) before specialized editors. |
| Compiling gameplay C++ on a phone is impractical. | Use Blueprint first; keep external compilation optional in Phase 35. |
| Memory pressure and thermal throttling distort phone performance. | Redraw on demand when idle, cap FPS and profile mid-range hardware. |
| Play distribution may restrict downloaded executable code. | Check current policy before relying on runtime-loaded `.so` files; evaluate direct APK distribution. |
| Copied Unreal material creates legal risk. | Work clean-room; keep Unreal source out of prompts and the repo, and do not reuse assets, icons or fonts. |

## Open engineering items at 4.5

| Area | Known exposure / follow-up |
| --- | --- |
| Android shell | SAF bridge, crash handlers, splash and release/profile builds are implemented and CI-green; imports copy into app-private storage, tree grants are not consumed by an asset provider yet, release builds are unminified, and native crash frames are unsymbolized. |
| Device validation | App does not link LSGCore. Run LSGCoreTests and LSGCoreBench on real arm64, exercise NEON, core detection, job scaling and affinity; record device numbers alongside host results. |
| Object lifetime | Registry-local incremental GC requires a quiescent graph between steps; cancel before editing roots/links, and root targets held by external owners. Budgets count objects, not elapsed time; frame scheduling, write barriers and the 1M-object stress test remain open. Destructors run under the registry lock and must not reenter it or dereference other garbage. Raw pointers expire on collection/destroy/clear. Keep weak resolution and path reads on the game thread. Soft paths have no redirect or asset-loading support; persistence and undo are pending. |
| Reflection | Native pointer properties now resolve lazily. Static archives can still drop registrations unless the module registration function is referenced. HeaderTool handles a limited declaration grammar and records function names only; invocation and reference-class enforcement remain open. |
| Property representation | Enum values above INT64_MAX, non-default-constructible array elements and strings containing NUL have representation limits. |
| Allocation | Containers bypass LMalloc; allocators are thread-local in usage, lack leak tracking, and pool double-free checks can false-positive. Profile the measured allocation overhead (~63 ns vs ~7 ns for libc) before heavy renderer use. |
| Jobs | Shared priority queues lack work stealing, per-thread queues and thread priorities. Validate contention on big.LITTLE hardware. |
| Files and I/O | Linux/Android native mounts can follow symlinks outside their root. Asset and pak providers are missing; the new SAF bridge copies imports instead of mounting a tree. Async reads allocate a new array; no caller buffers or read-ahead. |
| Strings and delegates | No Unicode case folding or code-point API. Delegates are game-thread only, require copyable callables and lack BindUObject/dynamic binding. |
| Math, GUIDs and time | Gimbal case at pitch ±90°; no double vectors or look-at/ortho builders. GUIDs are non-cryptographic. DateTime is UTC-only (trailing Z), with no leap seconds. Timers use linear lookup. |
| Config and console | INI lookups scan; cache/config are not thread-safe. No multiline values or inline comments. No cheat behavior, comma escaping in `-CVars`, or history/completion UI; `-ExecCmds` splits on semicolons. |
| Builds and tests | Keep LObject virtuals inline for mixed RTTI linkage. Disable vptr checks for sanitizer runs; huge allocations need `ASAN_OPTIONS=allocator_may_return_null=1`. GCC -O3 can falsely warn in TArray relocation; CI tests are Debug. Full-calendar test costs ~0.25 s in Debug. |

See [Design notes](DesignNotes.md) for the original constraints, measurements and historical test evidence.
