# LSG ENGINE — Project state

**Current phase: 6 — continue the RHI/Vulkan implementation on `feature/phase-6-rhi`.
Host Vulkan queues, aliases, repeated frame slots and 20 surface recovery cycles pass with zero validation errors.
Android APK is green; the cache payload compatibility fix and depth-format selection await final CI.**
Phase 1, 2 and 4 are complete. Phase 3 phone tests and Phase 5 hardware checks remain pending.
The Phase 6 scope, implementation and acceptance plan is in [Phase 6 plan](Docs/Phase6Plan.md).
Build only on GitHub Actions; create a PR after both workflows succeed and do not merge it.

## CONTINUE FROM
- Continue `feature/phase-6-rhi`; repair the failed CI, review frame/resource synchronization and swapchain recovery, then verify both workflows on the final pushed commit.
- Current review adds physical-resource graph state tracking, lifetime-safe alias slots, per-frame depth/graphs/queries, synchronized validation, cache integrity and a selectable GLES diagnostic route; run the new regressions on GitHub Actions.
- Queue interfaces and real alias-render/readback regressions are added; graphics and transfer share one ordered Vulkan queue family, with compute advertised only if supported by that family.
- Remote main changed during this session: PR #7 was merged externally with the earlier Core API fixes. Keep the remaining changes on the feature branch, integrate that main history, and create a new unmerged PR after both final workflows pass.
- Latest host run passes 953 tests with one cache failure and one ASTC capability skip; fix the overly strict cache payload-header assumption while retaining envelope integrity and driver identity checks. Device depth support now selects D32/D24/D16 rather than hard-coding D32.
- Phone verification for the Vulkan cube, sustained 60 FPS, validation errors, ASTC, pre-rotation, pipeline cache and surface recreation remains pending.

## Previous phase verification
Phase 2 shell closure (2026-12-10): the SAF bridge imports a picked document
into `files/imported`, exports editor text through `ACTION_CREATE_DOCUMENT` and
persists a document-tree grant; native and Java crash handlers write bounded
reports below `files/crash` and replay the previous one at startup; the app
starts on a splash theme and has debug, release and profile build types. CI now
builds a signed release APK. Trigger and limits are in [Android shell](Docs/AndroidShell.md).
Device validation continuation (2026-12-10): installed APK SHA-256 matches the
CI artifact for `76f8d02` (same input implementation as `f1f0e96`). Agent observed
60–61 FPS, drag end, ACTIVE 0, STALE 0 and Latin Backspace on RMX3785 / Android 15.
Add a debug-only locked native snapshot and six physical-device instrumentation
tests for gestures, Unicode/JNI, clipboard/Back/haptic requests, injected device
mapping and 20 Home/resume/landscape cycles. CI builds the test APK; execution
results are pending. Injected events do not certify tablet or physical peripherals.
Device access checkpoint (2026-12-10): user authorized Shizuku testing;
`rish -c 'id'` succeeded with `uid=2000(shell)`. Shell access is verified;
app input, FPS, IME/layout and peripheral acceptance remain pending.
Follow-up review: focused key dispatch and soft-IME DEL bypass GameActivity and
reach the real editable. Robolectric regressions on API 28/35 cover Latin/Hindi,
emoji, selection, composition and surrounding-text deletion. Native layout
reserves the header, actual editable bottom and footer; three host regressions
cover density/insets and small IME viewports. `DEVICES` was a processed-event
counter, now named `PLATFORM EVENTS`; layout control messages are excluded.
Follow-up code `f1f0e96` passed [Host tests, ASan/LSan and benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48506221156)
and [Android editable tests + signed APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48506221134).
Android XML confirms 8 tests, zero skipped/failures/errors across API 28/35.
No new hardware pass is claimed; actual phone Backspace/layout retest is pending.
User authorized completing all Phase 5 work on 2026-12-10. Work remains on
`feature/phase-5-input`; no merge has been requested. The old Batch A stop is
superseded. Batch B adds keyboard/mouse/gamepad/hover events, real Android IME
composition/selection, clipboard/haptic diagnostic controls, system Back,
device hotplug, memory and thermal events, and priority action/axis contexts.
Nine regressions cover mapping edges, repeat, priorities, dead zones, cancellation
and Hindi/emoji/NUL/malformed-surrogate text conversion. First Batch B commit
`ac0ed5b` passed Host tests, object ASan/LSan, benchmarks and signed Android APK;
Final code `bfb7852` passed [Host tests, object ASan/LSan and benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48503963884)
and [signed Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48503963889).
Queued system notifications wake the paused native loop; device reconfiguration
also resets mouse button history.
Build only on GitHub Actions. The phone instrumentation suite is green on the
RMX3785 device (commit `27873af`, `OK (6 tests)`): tap/double-tap/hold/drag,
pinch/rotate/two-finger swipe, Unicode editing/backspace, clipboard/Back/haptic
requests, injected mappings and 20 pause/resume plus landscape cycles at 60/61 FPS.
The OEM gesture monitor cancels three-finger streams before native recognition,
so that single hardware case is an environment skip; tablets, stylus and physical
peripherals remain open. Core startup log observed on the phone.
Batch A adds `LSGPlatform`: window/surface snapshots, density/safe areas, raw
multi-touch with pressure/tilt, all eight gesture types and a bitmap diagnostic
overlay. Platform-independent gestures/window metrics have host tests.
Phone validation is recorded in [test steps and matrix](Docs/Phase5InputValidation.md).
Batch A [Host tests, ASan/LSan and benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48496857103)
and [signed Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48496857286)
passed for code commit `3921fe7` (21 new platform/gesture tests). Android discards
packets predating lifecycle cancellation. Batch A is at the phone-test checkpoint;
Phase 5 remains incomplete until its phone/tablet/peripheral hardware checks pass.
Phone screenshots confirm landscape overlay, 2400x1080, DPI 480 and safe-area
border, but show 12 FPS and RAW/GESTURES 0; the user reports no visible touch
response. Root cause: GameActivity 3.0.5 current eventTime is milliseconds,
while historicalEventTimesNanos is nanoseconds. The previous adapter treated
both as nanoseconds, rejecting live touches after lifecycle cancellation.
Fixes add explicit unit conversion with three host regressions, packet/stale
counters, a release marker lasting 0.75 s and one atlas-backed GL draw for
bitmap text/shapes instead of thousands of per-pixel clears. Host CI adds two
Mesa offscreen GLES tests for actual shader/atlas rendering, safe-area clipping
and resource recreation. Fix [Host tests, ASan/LSan and benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48500333216)
and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48500333134)
passed for `09a490f`, including all three timestamp and two offscreen rendering
regressions. The phone retest now passes through the instrumentation suite at
60/61 FPS; gestures are device-verified except the OEM-canceled three-finger
swipe. Batch B is implemented and its clipboard/Back/haptic and Unicode paths
are covered on the phone; physical peripheral checks remain open.
**Phase 4 is complete** (`339dad6` CI/stress/sanitizers). Android foundation fix
is merged into main as `b502120`; the user confirms the app runs landscape on
the phone. Core startup log observation passed on 2026-12-10. Fixed signing secrets
are configured and NDK r29 is pinned; see [signing setup](Docs/AndroidSigning.md).

## Completed milestones
- 1: repository, tooling and docs, including the risk register and optional clang-tidy config.
- 2: Android skeleton (GameActivity, EGL/GLES3 clear screen and FPS); platform follow-ups: SAF document bridge, crash handlers, splash and release/profile builds implemented on `feature/phase-2-shell` and CI-green; minification and packaging remain Phase 36.
- 3.1–3.5: core types, assertions/logging, containers, hashing, strings, names and delegates.
- 3.6–3.8: math, GUIDs, clocks, timers, stat counters and allocators.
- 3.9–3.12: jobs, file systems, async I/O, config, console and command line. Host benchmarks recorded.
- 4.1: object identity, names, containment, packages and owning registry; CI green.
- 4.2: enum, struct, class and property descriptions; CI green (Host tests #33, Android APK #38).
- 4.3a: native class registration and property deduction, plus reflection markers for later code generation.
- 4.3b: HeaderTool generates explicit per-module registration from annotated headers; both workflows passed for `4487ece`.
- 4.4: class default objects and weak/soft references; both workflows passed for `804b810`.
- 4.5: reflected reference traversal and registry-local incremental mark-and-sweep, with child-before-outer destruction and 12 GC regression tests.
- 4.6: bounded little-endian readers/writers, tagged versioned object graphs, schema compatibility, staged load and atomic disk save; 21 regression tests added. Host tests and Android APK passed for `52ac495`.
- 4.7: `FJsonObjectArchive` adds deterministic readable JSON, strict bounded parsing, exact numeric conversion, Unicode escaping, binary-backed staged import and atomic file wrappers; 11 regression tests added, including truncated files and separate reflected-array/structural JSON limits. Host tests and Android APK passed for `843ee64`.

- 4.8: metadata annotation generation/accessors and a thread-local RAII modification handler; 8 C++ and 3 Python regression tests. Host tests and Android APK passed for `32f343a`.
- 4.9: 1M-object incremental GC stress and cross-API integration tests, separate stress CTest process, host log artifact and instrumented object-model CI job. Host CTest, 100 ASan/LSan tests, Release benchmarks and Android APK passed for `339dad6`; [validation scope and timings](Docs/ObjectModelValidation.md).

## Modules
- `app`: Kotlin Android shell; `app/src/main/cpp/main.cpp` provides the native entry point. Storage, crash and splash details are in [Android shell](Docs/AndroidShell.md).
- `LSGCore`: core runtime, jobs, I/O, config and console; `Objects` and `Reflection` implement Phase 4.
- `LSGPlatform`: platform-independent surface metrics and touch gestures; Android adapter/debug drawing in `app/src/main/cpp/AndroidInput.*`.
- `LSGCoreTests`: host unit tests. Register sources by hand in `Engine/Source/Runtime/Core/Tests/CMakeLists.txt`.
- `LSGObjectModelStress`: separate CTest invocation of the stress/integration suite from `LSGCoreTests`.
- `LSGCoreBench`: Release benchmark executable; [benchmark log](Docs/BenchmarkLog.md).

## Build and verification
Build only on GitHub Actions. Pushes to any branch trigger both workflows;
Phase 6 work stays on `feature/phase-6-rhi`; finish with a PR and do not merge.
Commands below describe the runners; do not run them on the phone.

- [Android APK](.github/workflows/android.yml): `gradle testDebugUnitTest assembleDebug assembleDebugAndroidTest assembleRelease` → `lsg-debug-apk`, `lsg-release-apk`, `lsg-input-device-tests-apk` and unit-test XML.
- [Host tests](.github/workflows/host-tests.yml):
  ```sh
  cmake -S Engine -B build -DCMAKE_BUILD_TYPE=Debug
  cmake --build build -j
  ctest --test-dir build --output-on-failure
  cmake -S Engine -B build-rel -DCMAKE_BUILD_TYPE=Release -DLSG_BUILD_TESTS=OFF
  cmake --build build-rel --target LSGCoreBench -j
  build-rel/Source/Runtime/Core/Benchmarks/LSGCoreBench --out=benchmark-log.md
  ```
  The Release benchmark log is uploaded as `benchmark-log-host`.
- Host tests also runs `object-sanitizers`: host Debug with `-DLSG_ENABLE_ASAN=ON -DLSG_BUILD_BENCHMARKS=OFF`, then selected object-model tests including 1M GC with AddressSanitizer/LeakSanitizer. Artifacts: `host-test-log`, `object-sanitizers`.
- Phase 4.6 verification (`52ac495`): [Host tests, including Release benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48483018447) and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48483018405) succeeded. Real-device Core validation remains open below.
- Phase 4.7 verification (`843ee64`): [Host tests, including Release benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48485027846) and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48485027896) succeeded.
- Phase 4.8 verification (`32f343a`): [Host tests, scanner tests and Release benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48486008990) and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48486008957) succeeded.
- Check: `gh run list --limit 3 --json status,conclusion,name`.
- Phase 4.9 verification (`339dad6`): [Host tests, stress test, ASan/LSan and Release benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48487456234) and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48487456362) succeeded. Sanitizers ran 100 tests from 12 suites with no memory errors or leaks reported.
- Android foundation verification (`c1ee7fc`, merged into main as `b502120`): [Host tests, ASan/LSan and benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48492583094) and [signed Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48492583177) succeeded. Main `b502120` also passed both workflows. User confirms landscape launch on the phone; the startup log line was observed on 2026-12-10.
- Failure log: `gh run view <id> --log-failed | tail -n 150`.

## Known issues
- SAF triggers are debug-shell shortcuts; the editor does not call the bridge yet. Imports copy into app-private storage instead of exposing provider descriptors. Tree grants are persisted but no engine asset path uses them yet.
- Release builds are signed but not minified; packaging, AAB and R8 keep rules remain Phase 36. `profile` is not built in CI.
- Native crash frames are raw program counters (no symbols in the APK). Java crash reporting is not opt-in yet; the Phase 36 crash reporter will add consent.
- Phase 3 device validation is partly open: the restored Core startup log is observed, but arm64 device tests and benchmarks still need a run and benchmark-log update.
- Registry-owned object pointers expire on destruction; lifetime and path reads assume the game thread.
- Native pointer properties resolve classes lazily. Call the generated module registration function to retain static archive registrations.
- Weak references track lifetime on the game thread; soft references resolve a stored path in a supplied registry without loading assets or following renames.
- GC runs at game-thread safe points. Cancel before changing roots/links; registry mutations cancel automatically. External owners must root local targets. Budgets count objects, not elapsed time; there is no write barrier or automatic frame scheduling yet.
- Destructors run under the registry lock and must not reenter it or dereference other garbage. Local children are destroyed before their outers during sweep, subtree removal, clear and registry destruction.
- Binary snapshots include persistent objects from one registry. External/omitted strong references fail; maps and weak/soft properties are not reflected yet. Runtime flags are excluded: root loaded objects before GC. Load adds objects and rejects path/GUID conflicts. Register native classes before loading; use game-thread safe points. See [binary format and API](Docs/BinarySerialization.md).
- JSON shares binary graph limits and lifetime rules. Strings require valid UTF-8; integer-aware editors must preserve 64-bit tokens. Parsing and binary staging have separate allocation budgets. See [JSON format and API](Docs/JsonSerialization.md).
- The scanner handles directly declared members and function names only. Function invocation remains pending.
- Property hints do not enforce assignment/clamps. `Modify()` only forwards pre-edit capture to a scoped handler; snapshots, dirty state and undo/redo history remain Phase 11. Handlers manage GC retention; callers cancel GC before editing roots/links. See [property editing API](Docs/PropertyEditing.md).
- Keep `LObject`-derived virtuals inline: the core uses `-fno-rtti` but tests and tools use RTTI. First-party warnings are errors.

## References and next step
- [Design notes](Docs/DesignNotes.md): original decisions, full API inventory, historical validation and phase-specific limits.
- [Risk register](Docs/RiskRegister.md): roadmap risks and outstanding technical issues.
- [Master prompt](Docs/LSG_ENGINE_MASTER_PROMPT.md) and [simple progress](LSG_PROGRESS.md).
- [HeaderTool usage and supported grammar](Engine/Source/Programs/HeaderTool/README.md).
