# Phase 7 validation

## Phase 7 acceptance — passed

All five requested closure items pass for implementation
`81fdc7ff31122591277ee4c923b6c1c2b906569a` on `feature/phase-7-shaders`.
PR #15 stays open and unmerged; Phase 8 is unstarted. The full recorded evidence,
artifact identities and selected capture hashes are in
[the acceptance record](Evidence/Phase7-81fdc7f.txt).

1. Exact-commit [Host tests](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48839779041)
   and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48839779055)
   succeeded, confirmed with `gh run list`. Host: 968 passed, one Vulkan ASTC
   capability skip; two stress, two overlay and 100 sanitizer cases pass. Android
   unit XML: 33 tests, zero failures/errors/skips. Builds ran only in Actions.
2. Both artifact ZIP SHA-256 digests matched GitHub metadata before extraction.
   Extracted and installed app APK SHA-256:
   `3ccc6789d01f9d1c0851187ffede590e708bfba23f1c158dbfd98bfb6181cef9`.
   Device-test APK SHA-256:
   `d7e13444777b27a1c504865c184903bf1ff1c96890840ccb50a2e1f062eeb9ee`.
   Installed bytes were independently hashed again after installation.
3. The strengthened `Phase7ShaderDeviceTest` reports `OK (2 tests)` in 17.548 s
   on RMX3785 / Android 15. Both backends pass actual live-edit pixels, retained
   revision on compile failure, red compositor pixels, and byte-identical repair.
   Independent screenshot counts: Vulkan 126,500 and GLES 126,508 red samples
   (required >1,000). Actual rotation is **1→3 on Vulkan and fallback GLES**;
   debug failure injected after real Vulkan creation selects GLES automatically.
4. Fixed-time 512x384 phone image mean RGB error is
   **0.000011867947048611111/255**, bad-pixel fraction **0.0**. Thresholds are
   unchanged: mean <=2/255 and <=1% pixels with any channel error >16/255.
   Raw evidence is in `/sdcard/Download/lsg-phase7-81fdc7f/`; all 16 exported
   capture/report hashes match their app-private originals. The shader matches
   `cache/Phase7Original.frag` before/after testing with SHA-256
   `1151b47152783da9f9dc5d91c886fa2ec0268ab991c4f885d18950ada08bc2f2`.
5. The actual shared scene renders **LitCube → Post → Fullscreen → final target**,
   with reflected descriptor layouts, separate frame-slot resources and graph
   barriers. The new CPU-reference/Vulkan/GLES image test passes at 96x64
   (mean RGB 0/255) and 64x96 (mean RGB 0.0000542535/255), both with zero bad
   pixels. Phone output also matches the CPU tone-map reference against the
   verified direct-cube baseline: maximum channel error **0 on both backends**,
   with 99.809265% of pixels changed by more than two channel units.

**MeshBase is currently the LitCube shader program**, not a separate general
mesh/material renderer. UI remains compile/reflection tested. These limits are
explicit scope boundaries; Fullscreen and Post now execute in real scene passes.

## Historical runtime phone baseline — passed (2026-12-11)

Tested implementation: `915aaa1015d8421fcf37453006d27a8fb4c51c8b`, on
`feature/phase-7-shaders`, RMX3785 / Android 15. Matching
[Host tests](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48832701713)
and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48832701639)
succeeded. Downloaded logs record 967 host tests passed, one Vulkan ASTC capability
skip, two stress tests and two overlay tests passed; Android unit XML records 33
tests with zero failures, errors or skips. Both Host workflow jobs, including
object sanitizers, succeeded. No local build ran.

Executed `/sdcard/Download/phase7_phone.sh` with user-authorized Shizuku.
All four artifact ZIP digests matched the script's fixed expected values. Installed
debug APK SHA-256 is `0c321f71ac9e7bb5eb2bbf42c4969261c65e7ea2d7a7a480e248367db9fafbe3`;
device-test APK is `d7e13444777b27a1c504865c184903bf1ff1c96890840ccb50a2e1f062eeb9ee`.
Both installed hashes match the downloaded APKs.

Instrumentation reports `OK (2 tests)` in 18.245 seconds:

- Vulkan and GLES live edits change actual fixed-time pixels; deliberate compiler
  errors retain the last working revision and display a red banner. Both saved
  compositor screenshots pass the existing red-pixel assertion and visual review.
- Repair restores each backend's baseline RGBA bytes exactly. The fragment hash
  before and after is `1151b47152783da9f9dc5d91c886fa2ec0268ab991c4f885d18950ada08bc2f2`.
- Fixed-time 512x384 top-left RGBA comparison: mean RGB error
  `0.0000152587890625/255`, bad-pixel fraction `0.0`. Independent review of exported
  revisions 1/2/3 confirms opaque, nontrivial baselines, changed edit pixels,
  byte-identical repair and the same parity result. Original thresholds remain
  mean <= 2/255 and <= 1% pixels with any channel error > 16/255.
- Actual display rotation changes 1→3 for Vulkan and automatic-fallback GLES,
  retaining the selected backend without shader errors. Fallback is exercised by
  the debug-only injected failure after real Vulkan scene creation.

Evidence: `/sdcard/Download/lsg-phase7-915aaa1/`, containing original `report.txt`,
`instrument.txt`, `evidence/Comparison.txt`, `evidence/Orientation.txt`, eight RGBA
captures and six screenshots. The script's evidence export initially produced
zero-byte copies because `cat` redirection ran outside `run-as`; its final PASS
line alone was therefore insufficient. Re-exported all 16 original files using
`run-as ... base64`, decoded locally and verified every SHA-256 against the app's
source file. `EvidenceSHA256.txt` and `EvidenceReview.txt` record this recovery;
the original report is retained unchanged. No test or threshold was changed.

Fresh agent retest after restoring `cache/Phase7Original.frag`: installed both
digest-verified `915aaa1` APKs again and rechecked their installed SHA-256 values.
The same strengthened suite passed `OK (2 tests)` in 16.987 seconds. Its fresh
captures and reports are in `AgentRetest/` below the evidence directory above:
mean RGB `0.0000152587890625/255`, bad-pixel fraction `0.0`, and actual rotation
1→3 for both Vulkan and fallback GLES. An independent PNG pixel decode counted
126,500 Vulkan and 126,508 GLES red samples under the test's sampling rule
(required >1,000). Both screenshots are 2400x1080. Repaired revision 3 is
byte-identical to revision 1 and the restored fragment still matches the original.

Runtime compiler/cache/reload and reflected global shader code is CI verified.
Phone acceptance above covers the cube, live reload, error recovery, parity,
rotation and injected fallback; it does not establish long-duration performance
or a standalone cold-start cache acceptance run. This baseline predates Step 5;
the complete three-pass acceptance is recorded above. Keep PR #15 unmerged
and do not start Phase 8.

## Runtime test procedure

Step 5 implementation now records scene → Post → Fullscreen on the actual shared
cube path. CI and matching phone verification for that change passed above.
The new `GlesRHITests.GlobalFullscreenAndPostMatchVulkanAndCpuReference` checks
three executed graph passes, a CPU tone-map reference (maximum channel error 2),
changed scene pixels, alpha, validation counts and the original Vulkan/GLES
thresholds at 96x64 and 64x96. No new test source file was added; the regression
is in the already registered `GlesRHITests.cpp`.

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
Keep PR #15 unmerged. Both baseline and three-pass executions above pass.

Historical GLES implementation: `5cacc2346f01c0589239d6f5bed0e27e6c9775f9`.
Builds run only on GitHub Actions. Phone testing below used user-authorized
Shizuku on RMX3785 / Android 15. PR #15 stays unmerged.

## Historical GLES phone verification (2026-12-11)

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
prove an actual display transform change in this historical run. Actual rotation
1→3 on both backends is verified in the closure record above.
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

## Remaining scope and evidence limits

- Step 5 implementation is committed as `81fdc7ff31122591277ee4c923b6c1c2b906569a`:
  scene texture, real Post/Fullscreen passes and CPU-reference/backend image tests.
  Its CI and matching APK phone acceptance pass in the closure record above.
- Cube live edit/error/repair, fixed-time parity, actual rotation on both backends
  and injected automatic fallback passed in the current run above.
- Earlier GLES foreground and 20 Home/resume evidence remains historical; this
  short suite does not certify long-duration performance, physical peripherals,
  arbitrary hardware-failure fallback or a separate cold-start cache run.

Phase 7 acceptance passes for the tested implementation. PR #15 stays open and
unmerged; Phase 8 is unstarted.
