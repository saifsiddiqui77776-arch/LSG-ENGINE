# Android arm64 Core command-line tools

The `Android APK` workflow also builds the `lsg-core-android-arm64` artifact.
All compilation happens on GitHub Actions with NDK `29.0.14206865`, Android
API 26 and `arm64-v8a`. Both executables statically link the C++ runtime, so
they need only Android system libraries, with no separate `libc++_shared.so`.

- `LSGCoreTests`: Debug build of the existing Core test target, including the
  object/reflection/archive tests and the separate CTest object stress filter.
- `LSGCoreBench`: Release build of the existing full speed benchmark.
- `RunDeviceCore.sh`: runs both CTest filters in separate processes, then runs
  the full benchmark even if a test fails; saves stdout, stderr and all exit
  codes to `core.txt` and returns nonzero if any of the three processes fail.
- `BuildInfo.txt`, `SHA256SUMS` and `GoogleTest-LICENSE.txt`: source/build identity,
  file integrity and the bundled test framework's license.

`LSG_BUILD_CORE_ONLY=ON` selects the existing Core sources without building
the platform, app or graphics test modules. The default host configuration
retains all of those tests. The Android-only test entry point mirrors Core
log messages to stderr through the existing log sink, so the unchanged death
tests can match their error text. Engine behavior, test assertions and
benchmark algorithms are unchanged.

## Install and run

Download the artifact from the desired commit's successful `Android APK`
run with `gh run download <run-id> -n lsg-core-android-arm64 -D <directory>`.
Verify `SHA256SUMS` before copying it to the phone. From a location readable
by the Shizuku shell (for example a temporary directory below
`/sdcard/Download`), use `rish` to create `/data/local/tmp/lsg`, copy the files
there and `chmod +x` both executables. Shared storage itself is not used to
execute binaries.

After copying, use this single command:

```sh
rish -c 'cd /data/local/tmp/lsg && sh ./RunDeviceCore.sh'
```

The complete report is `/data/local/tmp/lsg/core.txt`. The runner also writes
`core-tests.xml`, `core-stress.xml` and `benchmark-log-android-arm64.md` there.
Temporary test/benchmark files use `/data/local/tmp/lsg/tmp`. Each invocation
replaces the previous reports. A build or `--gtest_list_tests` smoke check
does not establish a passing device test run; record device results only
after the full command finishes.

## Installation verification (2026-12-11)

Tool implementation `6b18909` passed [Host tests](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48785955387)
and [Android APK, including the arm64 Core job](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48785955719).
The downloaded artifact's checksums matched both before and after copying
through shared storage into `/data/local/tmp/lsg` with `rish`. Both executables
and the runner have mode 755. On the Android 15 arm64 phone, the test binary
listed 895 tests and the benchmark reached its existing argument/usage handler
(unsupported `--help`, expected exit 2), verifying both executables load.

Runner shell syntax and stubbed success/Core-failure/stress-failure/benchmark-failure
paths were checked; each runs all three commands and preserves their exit codes
in the report. These checks do not run the real tests or speed measurements.
The subsequent saved phone run for artifact `af049e3` passed 893 Core tests,
2 stress tests and the full Release benchmark, with all three exit codes zero.
See [phone verification](PhoneVerification.md) for the complete benchmark table
and report evidence. Memory allocation and async file read need later performance
work. [PR #14](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/pull/14)
is authorized to merge after the new documentation commit passes Host tests
and Android APK.
