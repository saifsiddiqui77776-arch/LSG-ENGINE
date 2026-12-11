# Phase 7 validation

Implementation under test: `f23114380d8e956df19a94a839614f520b1178b3`.
Builds run only on GitHub Actions. No new phone installation or hardware testing
is included in this implementation step. PR #15 stays unmerged.

## Shared shaders and GLES RHI

[Host workflow](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48806547626):
completed successfully, including the rendering tests, shader validation,
Release benchmarks, ASan/LSan assertions and artifact uploads.

The downloaded `host-test-log/LastTest.log` records 961 Core/platform/RHI tests
passed and one Vulkan ASTC capability skip, plus two object stress tests and two
GLES input-overlay tests passed. All six new GLES RHI tests passed:

| Case | Evidence / scope |
| --- | --- |
| Device creation | Requires a current EGL context; reports GLES 3.2 and unsupported compute/timestamps honestly |
| Deferred buffers/fences | Recording does not execute the copy; offset copy, fence wait/reset and resubmission pass |
| Texture upload/readback | RGBA8 mip-one upload and byte-for-byte readback pass |
| Cube parity | Same scene at times 0, 0.75 and 2 seconds, each at 96x64 and 64x96, matches Vulkan/Lavapipe |
| Surface recovery | 20 rendered/presented frames with real pbuffer replacements on the same EGL context pass |
| Rejection paths | Bad shader, duplicate layout slot, foreign device resource, unbalanced commands and zero extents fail as expected |

The parity test uses fixed thresholds: mean absolute RGB error <= 2/255 and no
more than 1% of pixels with any RGB channel error > 16/255. It also requires
non-background pixels covering > 5% of each image and opaque alpha throughout.
GL readback rows are flipped to the same top-left image order as Vulkan. No
threshold was relaxed after running the comparison.

Shader CI also validates Vulkan 1.1 modules, generated GLES source, resource
reflection and hashes, a non-default permutation and a real compile failure.
The six local Python preprocessing regressions pass. Existing host Release
benchmarks pass.

[Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48806550229)
completed successfully for the same implementation commit: Android unit tests,
debug/device-test/signed release APK builds, validation-layer packaging checks
and standalone arm64 Core tool builds/package checks passed. This confirms
compilation and existing automated tests, not a new Android device run.

## Pending acceptance

- Phone: launch the explicit GLES cube, observe the same textured scene, record
  FPS/errors and exercise pause/resume, native-window recreation and orientation.
- Exercise automatic Vulkan-to-GLES fallback on supporting hardware.
- Runtime async shader compilation with a persistent program cache and live
  shader edits; retain the last working pipeline and show compile errors.
- Global fullscreen/UI/mesh/post shaders and automatic reflection-driven RHI
  descriptor-layout construction.

Host EGL/Mesa evidence does not certify Android compositor/driver recovery or
phone performance. Phase 7 is still in progress.
