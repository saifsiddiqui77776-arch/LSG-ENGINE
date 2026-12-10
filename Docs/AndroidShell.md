# Android shell: storage, crashes, splash and build types

Phase 2 leftovers close the gaps listed in `PROJECT_STATE.md`. This page records
what the shell now does and how to check it on a phone.

## Storage Access Framework bridge

The debug footer has five cells: `IME / F2`, `COPY`, `PASTE`, `HAPTIC`, `FILES`.
`FILES` opens the storage menu; the function keys do the same without touch:

| Trigger | Picker | Result |
| --- | --- | --- |
| F3 / *Import document* | `ACTION_OPEN_DOCUMENT` (`*/*`) | copies the document into `files/imported/` under a sanitized, unique name and reports the app-private path |
| F4 / *Export editor text* | `ACTION_CREATE_DOCUMENT` (`text/plain`) | streams the current editor text (or a test line) into the chosen document |
| F5 / *Choose folder* | `ACTION_OPEN_DOCUMENT_TREE` | persists the read/write grant and remembers the tree URI/name in `SharedPreferences` |

Imports are limited to 64 MiB; a partial file is deleted on failure. Copies run
on a single background executor, never on the UI thread. The bridge reports to
native through `nativeStorageResult`, which enqueues a bounded game-thread event;
the loop logs `Storage id=… kind=… ok=… bytes=… path=… uri=…`. The triggers are
part of the temporary diagnostic shell; Phase 11/13 can call the same bridge
from the editor instead.

Native callers receive `FAndroidStorageEvent` from `DrainAndroidStorageEvents()`
(`app/src/main/cpp/AndroidStorage.h`). The queue wakes a paused native loop.

## Native and Java crash reports

Both crash sources write below `files/crash/` and are reported on the next start:

- `native-crash.txt` from `SIGSEGV`, `SIGBUS`, `SIGILL`, `SIGFPE` and `SIGABRT`.
  The handler runs on a 64 KiB alternate stack, writes a fixed header
  (`signal`, `code`, `pid`, `tid`, `fault address`) and raw program counters from
  `_Unwind_Backtrace`, then restores the default action and re-raises so the
  platform tombstone still runs. Resolve the addresses with `ndk-stack` or
  `addr2line` against the unstripped `liblsgengine.so`.
- `java-crash.txt` from the default uncaught-exception handler; the previous
  handler still receives the exception so the system dialog is unchanged.

`ReportPreviousNativeCrash()` and `JavaCrashHandler.reportPrevious()` log the
old report and rename it to `*-reported.txt` so it is not reported twice.
Formatting lives in `Engine/Source/Runtime/Platform/Public/CrashReport.h` and is
host-tested (truncation, INT64_MIN, fixed-width hex, path joining).

## Splash screen and build types

`MainActivity` uses `androidx.core:core-splashscreen`; the manifest starts in
`Theme.LSG.Splash` (icon `@mipmap/ic_launcher`, background
`@color/lsg_splash_background`) and switches to `Theme.LSG` after the first draw.
Android 12+ shows the system splash; older versions use the library's window.

Build types:

- `debug` — device tests and the diagnostic overlay.
- `release` — signed with the fixed CI key, not minified yet.
- `profile` — initialized from release, debuggable, version suffix `-profile`.

CI runs `testDebugUnitTest assembleDebug assembleDebugAndroidTest assembleRelease`
and uploads `lsg-debug-apk`, `lsg-release-apk` and `lsg-input-device-tests-apk`.
R8/minification and release packaging stay with Phase 36.

## Verification

- Host: `LSGCoreTests --gtest_filter=CrashReportTests.*`.
- Android unit tests (Robolectric API 28/35): `StorageBridgeTest`,
  `StorageNamesTest`, `JavaCrashHandlerTest`.
- Phone: footer `FILES` → import a small file, check the toast and
  `adb logcat -s LSG` for `Storage … ok=1`; export the editor text and open it in
  a file manager; pick a folder and relaunch to confirm the grant is retained.
  Force a Java crash only in a scratch build; otherwise rely on the unit tests.
