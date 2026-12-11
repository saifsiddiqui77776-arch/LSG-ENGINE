# Phase 6 validation

Build exclusively on GitHub Actions. The phone is used for editing/pushing;
the checks below describe CI evidence and pending device acceptance.

## Verified code

Code `afa9d82` passed [Host tests](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48616222919)
and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48616222903)
on 2026-12-10. Host artifacts confirm 954 passing Core/RHI cases, one ASTC
capability skip, two passing stress cases and two passing GLES overlay cases.
All 20 Phase 6 cases ran; 19 passed and the hardware-dependent ASTC upload case
skipped. Vulkan validation error assertions, 20 XCB recovery cycles, cache
round-trip, queue/fence reuse and actual alias readback pass. Shader validation,
object ASan/LSan and Release benchmarks are green. Android XML confirms 33
passing tests with zero failures, errors or skips; CI also verifies debug-only
validation and license packaging. The phone matrix remains pending.

## Automated scope

`Host tests` installs Lavapipe, the Khronos layer, glslang/SPIRV-Tools and Xvfb.
Vulkan device/validation availability is required; absence fails the suite.
Synchronization validation is enabled through `VK_EXT_validation_features`.

- RHI format/block sizing, ASTC void-extent generation and pre-rotation math.
- Render graph producer reordering, live resource versions, culling, invalid
  handles, missing producers, cycles, physical alias lifetimes, incompatible
  layouts, mip accounting and write-after-write barriers without a state change.
- Actual Vulkan buffer/texture uploads, sampler creation, transfer readback,
  command queues and fence timeout/reset/reuse.
- Actual aliased render targets: clear red/green/blue into one physical texture
  at disjoint lifetimes and read each result into independent CPU buffers.
- Build-time lit cube shaders, pipeline/descriptors/push constants, rendered
  pixels, pre-rotation and GPU timestamps; two frame slots over repeated submits.
- Cache save/load, adapter/driver/ABI/layer/UUID checks, truncated envelopes and corrupt opaque payloads.
- Real XCB swapchain acquire/submit/present plus resize and 20 explicit surface
  detach/restore cycles. Each cycle destroys and recreates `VkSurfaceKHR`, views,
  swapchain and synchronization. This covers the shared recovery path on Linux;
  Android compositor behavior and actual driver-returned surface-loss errors need
  device acceptance.
- Existing Core, one-million-object stress, object ASan/LSan, benchmarks and
  offscreen GLES overlay regressions remain enabled.

Lavapipe does not normally expose ASTC LDR. The ASTC upload integration case
reports a capability skip on that driver; the ASTC block/size tests still run.
Hardware ASTC sampling remains pending when the host driver lacks it.

`Android APK` runs editable/storage/crash unit tests and builds debug, device-test
and signed release APKs. It compiles Vulkan 1.1 SPIR-V with NDK shader tools,
packages the pinned arm64 Khronos layer only in debug, verifies that separation
and includes upstream license notices. Instrumentation APK assembly does not
claim that the physical-device suite ran.

## Phone acceptance — pending

Install the debug APK and its matching device-test APK from the same green CI
commit. Do not mix an old app with a new test artifact. The debug INPUT/CUBE
button switches scenes by recreating the activity; the launch extra
`lsg.renderer=gles` selects input diagnostics, while the normal launch selects
Vulkan. Phase 5 instrumentation explicitly requests GLES and retains its original
six acceptance cases. Release uses Vulkan when available, with GLES fallback.

| Check | Required evidence | Status |
|---|---|---|
| Vulkan scene | Lit textured spinning cube on the phone; `Vulkan 1.1 RHI ready` and adapter name | Pending |
| Debug validation | Startup reports `validation=1`; logs retain zero `validationErrors` and no Khronos error messages | Pending |
| Frame rate | Sustained 60 FPS, with resolution and device/thermal conditions recorded | Pending |
| GPU timing | Repeated finite GPU duration from completed frame-slot timestamps | Pending |
| ASTC | Device reports ASTC support and samples the checkerboard correctly, or records unsupported capability | Pending |
| Pre-rotation | Correct aspect, orientation and culling after orientation changes, with transform and logical/pixel extents logged | Pending |
| Surface lifecycle | 20 Home/resume/rotation cycles and INPUT/CUBE switches without blank frames, stale surface, hangs or validation errors | Pending |
| Cache | Nonempty private cache survives cold restart; unchanged adapter accepts it and the cube renders | Pending |
| GLES/input | Existing six Phase 5 device tests pass with the matching APK, and visible footer/gestures remain usable | Pending |

Phase 3 arm64 Core/device benchmarks and Phase 5 tablet, stylus and physical
keyboard/mouse/gamepad checks retain their existing pending status. No Phase 6
phone performance, validation or lifecycle success is claimed from host CI.
