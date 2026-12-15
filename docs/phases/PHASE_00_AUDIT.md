# LSG ENGINE — PHASE 00 AUDIT

## Scope and prerequisites

Audit the imported engine and establish a baseline before changing features. Use a clean checkout, upstream tree metadata and Actions logs. Build prerequisites are in the [Android guide](../ANDROID_BUILD.md).

| Field | Finding on 2026-12-15 |
| --- | --- |
| Repository | saifsiddiqui77776-arch/LSG-ENGINE |
| Branch | `main` |
| Current commit at audit | `688aa607d34aa9bd720f781787aa6a4b1569b8d1` |
| Godot version | `version.py` reports 4.9.0-dev. The restored tree matches [Godot 2940f795](https://github.com/godotengine/godot/tree/2940f7956aa0a23e7486bacfb6182b2b65f6825a) plus `PROMPT.md`. Import history does not identify the original checkout. |
| Working tree | Clean at entry. Local repairs and docs pending commit. |
| Android package ID | `org.godotengine.editor.v4` with `.debug` for standard debug. `com.lsg.engine` is planned. |
| Android build path | SCons ARM64 editor, then Gradle in `platform/android/java`, output under `bin/android_editor_builds/` |
| Current CI workflows | `runner.yml` gates platform jobs on static checks. Android, Linux, Windows, macOS, iOS, web and visionOS workflow files exist. |
| Current renderer | Mobile RD when enabled, OpenGL Compatibility fallback. Runtime device choice unverified. |
| Editor UI architecture | Shared C++ editor and docks inside an Android Kotlin host |
| GDScript dependency findings | Language registration, `.gd` loading, script tools and Android instrumentation depend on it. Retain for now. |
| C++ integration recommendation | Test a version-matched ARM64 GDExtension sample in CI |
| Blueprint architecture recommendation | GraphEdit authoring over a versioned Resource with a separate C++ executor |
| Build/test baseline | Gradle starts. Initial CI stopped before Android. Local SCons unavailable. No APK or device results. |

## Implementation tasks and completion evidence

1. Compared the import with the recursive Git tree of the linked revision. Found 53 `.trashed-1799888160-` filenames, including 33 Android assets and `main/splash.png` required by `main/SCsub`. Also found 36 executable mode differences.
2. Restored paths only after matching blob hashes and checking for collisions. Restored executable permissions including `platform/android/java/gradlew`. A temporary Git index compared all 14,478 upstream paths, modes and blob IDs successfully before adding docs. No upstream file contents changed.
3. Mapped [architecture](../architecture/OVERVIEW.md), [features](../FEATURE_MATRIX.md) and [build tests](../ANDROID_BUILD.md). Added `docs/README.md`, `docs/PHASE_TRACKER.md`, `docs/SESSION_HANDOFF.md` and this report.

## Major risks

| Risk | Impact | Mitigation |
| --- | --- | --- |
| Mobile file transfers rename resources or strip modes | Native build or resource packaging fails | Use Git checkout and verify paths and modes before builds |
| Development branch drift | Native extensions may fail to load | Pin the tested source and extension bindings together |
| Package change | Existing data and provider authorities may diverge | Audit manifests and test side-by-side installs first |
| Shared UI changes | Docks, saved layouts or input may regress | Isolate theme changes and test reopening scenes and layouts |
| Removing scripting early | Projects and instrumented tests break | Keep loaders and test fixtures until replacements pass |
| GPU or memory limits | Startup failure or slow editing | Test both render paths and measure frame time and memory on device |

## Acceptance and approval

Phase 00 accepts a reproducible build or a precise blocker with no destructive changes. The blockers are documented. Build verification remains open.

First run the restored Android baseline. The recommended first feature slice is a standard Android editor launcher label and original icon in `platform/android/java/editor/src/android/res/`. Verify branding, launch and project opening. Preserve package ID and shared UI for that test. Obtain approval before Phase 01 identity changes or architectural migrations.
