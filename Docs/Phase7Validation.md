# Phase 7 validation

## Runtime continuation — verification pending

Runtime compiler/cache/reload and reflected global shader implementation is under
CI verification. First runtime commit's Host build failed in upstream glslang
14.3's missing `<cstdint>` include with the runner compiler; the follow-up scopes
an include workaround to its SPIRV target. No new acceptance pass is claimed.

`Phase7ShaderDeviceTest` runs the real phone drivers. It edits expanded fragment
source, waits for asynchronous publication, captures fixed-time 512x384 top-left
RGBA images, checks changed pixels, forces a compile error and checks the visible
red banner and retained revision, repairs the source and compares restored pixels.
It compares Vulkan/GLES images against mean RGB <= 2/255 and <= 1% pixels with
channel error >16/255; it also injects a debug-only failure after real Vulkan scene
creation to exercise automatic GLES fallback, and checks the actual display
rotation changes for reverse landscape. Evidence is written below
`files/shader-acceptance`. These are test procedures, not recorded results.

Run only the matching green CI APK/device-test APK:
`am instrument -w -e class com.lsg.engine.Phase7ShaderDeviceTest com.lsg.engine.test/androidx.test.runner.AndroidJUnitRunner`.
Keep PR #15 unmerged. Phase 7 remains incomplete until this execution passes.

Latest tested implementation: `5cacc2346f01c0589239d6f5bed0e27e6c9775f9`.
Builds run only on GitHub Actions. Phone testing below used user-authorized
Shizuku on RMX3785 / Android 15. PR #15 stays unmerged.

## Phone and current-commit verification (2026-12-11)

[Host tests](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48818335645)
and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48818335738)
both succeeded for the latest implementation above. Downloaded evidence confirms
961 host cases passed, one ASTC capability skip, two stress cases and two overlay
cases passed, all six GLES RHI tests passed, 100 ASan/LSan cases passed and 33
Android unit cases passed with zero failures/errors/skips. Six Python shader
preprocessor regressions were rerun locally and passed; no local native build ran.

The already installed debug APK exactly matches the downloaded CI APK:
`291486a304276a8c89bee8dea957ccfd3feced5b6cf6540eaa54ad56568d99ab`.
The existing Download ZIP also matches GitHub's artifact digest
`b2fb02ba70640232da0e70942fa14796ff415d0b34939e8790c16db7ce6391f1`.

Explicit `gles-cube` launch reports Mali-G57 MC2, OpenGL ES 3.2 v1.r38p1
and the shared GLES RHI cube at 2400x1080. Screenshots confirm the lit checker
texture and changing cube orientation. A fresh isolated capture has 36 FPS
samples; excluding its first startup sample (2 FPS), the following 35 samples
average 60.89 FPS, range 59–63, with zero reported errors throughout. No focus or
pause event appears in that capture; the final resumed activity is LSG ENGINE.
These observations cover this short foreground run, not a long thermal test.

Raw phone evidence is saved under `/sdcard/Download/lsg-phase7-5cacc23/`.
`GlesIsolated.log` and `GlesIsolated.png` are the isolated GLES observations.
The earlier `GlesSteady.log` contains Vulkan activity and focus changes and is
excluded from GLES acceptance statistics.

The isolated `GlesLifecycleRetest.log` records 20 pauses and 20 resumes, the same
PID (5199) at all 20 shell checkpoints, 19 GLES RHI reinitializations and 42 FPS
samples with errors=0. No Vulkan/input-mode transition, native-loop termination,
EGL initialization failure, GLES frame failure or fatal exception appears in this
capture. `GlesLifecycleRetest.png` confirms the cube after the final resume.
This passes 20 Home/resume cycles and demonstrates repeated native-window/EGL
resource recreation; the first short background interval did not recreate EGL.
The first lifecycle attempt mixed renderer selections and is excluded.

Three explicit debug-button taps then exercised GLES cube → input diagnostics →
Vulkan cube → GLES cube. `SwitchInput.png`, `SwitchVulkan.png`, `SwitchGles.png`
and `GlesOrientationSwitch.log` confirm each rendered screen, including 60–61 FPS
Vulkan samples with validationErrors=0 and 61 FPS GLES samples with errors=0.
The previous black-screen switch failure did not reproduce in this sequence.
These are visual smoke checks, not a fixed-time phone image comparison.
Rotation-lock requests (3 then 1) preserved rendering, but the capture does not
prove an actual display transform change; physical orientation remains pending.
The original rotation lock (0) was restored.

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
  FPS/errors, pause/resume and native-window recreation (passed above); physical
  orientation and fixed-time phone Vulkan/GLES image comparison remain pending.
- Exercise automatic Vulkan-to-GLES fallback on supporting hardware.
- Runtime async shader compilation with a persistent program cache and live
  shader edits; retain the last working pipeline and show compile errors.
- Global fullscreen/UI/mesh/post shaders and automatic reflection-driven RHI
  descriptor-layout construction.

Host EGL/Mesa evidence does not certify Android compositor/driver recovery or
long-duration phone performance. The short phone run above adds foreground
rendering/performance evidence. Phase 7 is still in progress: the live shader edit
requirement cannot pass while the runtime compiler/cache/reload is absent.
