# LSG ENGINE — Project state

**Current phase: 4.9 — final object-model validation and 1M-object GC stress test (implemented; CI green for `339dad6`).**
Two-ring GC stress checks destruction, payloads, weak references and registry reuse at 1M objects.
An integration test covers binary/JSON, metadata, modification capture and GC together; CI adds ASan/LSan.
**Next: Phase 5 — platform layer and input.**
Phase 5 has not started. Android foundation repairs are on `fix/android-foundation`:
current `LSGCore` target linked with PIC and a Core startup log, fixed signing
from required GitHub Secrets, and `sensorLandscape`. Signing secrets are now
configured. Host tests (including ASan/LSan and benchmarks) and the signed
Android APK passed for `c1ee7fc`. Android pins NDK r29
(`29.0.14206865`) for Core's floating-point `std::from_chars`; the previous
implicit NDK 27 could not compile the restored Core. See
[Termux key creation and secret setup](Docs/AndroidSigning.md).

## Completed milestones
- 1: repository, tooling and docs, including the risk register and optional clang-tidy config.
- 2: Android skeleton (GameActivity, EGL/GLES3 clear screen and FPS); platform follow-ups below.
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
- `app`: Kotlin Android shell; `app/src/main/cpp/main.cpp` provides the native entry point.
- `LSGCore`: core runtime, jobs, I/O, config and console; `Objects` and `Reflection` implement Phase 4.
- `LSGCoreTests`: host unit tests. Register sources by hand in `Engine/Source/Runtime/Core/Tests/CMakeLists.txt`.
- `LSGObjectModelStress`: separate CTest invocation of the stress/integration suite from `LSGCoreTests`.
- `LSGCoreBench`: Release benchmark executable; [benchmark log](Docs/BenchmarkLog.md).

## Build and verification
Build only on GitHub Actions. Pushes to any branch trigger both workflows;
Android foundation repairs must stay on `fix/android-foundation`, not `main`.
Commands below describe the runners; do not run them on the phone.

- [Android APK](.github/workflows/android.yml): `gradle assembleDebug` → `lsg-debug-apk`.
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
- Android foundation verification (`c1ee7fc`, branch `fix/android-foundation`): [Host tests, ASan/LSan and benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48492583094) and [signed Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48492583177) succeeded. Missing-secret failure was also observed before secrets were configured. Native Core compilation/linking and APK signing passed; startup log observation and landscape rotation on hardware remain device checks.
- Failure log: `gh run view <id> --log-failed | tail -n 150`.

## Known issues
- Android still needs a launcher icon, SAF bridge, crash handler, splash and release build.
- Phase 3 device validation is open: observe the restored Core startup log, run tests and benchmarks on real arm64 hardware, then update the benchmark log.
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
