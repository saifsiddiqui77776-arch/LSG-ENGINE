# Phase 7 — GLES fallback and shared shader pipeline

Started 2026-12-11 from current `origin/main`, on `feature/phase-7-shaders`.
Build only on GitHub Actions; use feature PRs and keep this PR unmerged.

## Scope and delivery

1. Shared offline shader pipeline (this PR): bounded local includes, deterministic
   `--define NAME[=VALUE]` permutations, Vulkan 1.1 SPIR-V, SPIRV-Cross GLSL ES 3.2
   and reflection manifests. The existing Vulkan cube uses the shared source path.
2. GLES 3.2 backend implementing the existing RHI (implemented; CI passed at `f231143`): resources, descriptors, graphics
   commands, fences and render-graph transitions, EGL lifecycle and capability checks.
   Integrate the same cube scene and explicit backend selection/fallback.
3. Runtime async shader compilation, device/driver/source-keyed persistent program
   cache and live reload. Keep the previous valid pipeline when a reload fails;
   surface an error banner through the diagnostic shell until the editor exists.
4. Fullscreen, UI, mesh base and post global shaders; use reflection to construct
   descriptor layouts with cross-stage compatibility and binding checks.
5. Real Vulkan/GLES image comparison for the same fixed scene/camera/time, a
   documented error threshold, live-edit acceptance and Android lifecycle checks.

## Current implementation

Runtime dependency and publication decisions are recorded in
[runtime shader design](Phase7RuntimeDesign.md). Implementation and acceptance
remain pending until recorded with evidence.

`CompileShader.py` expands quoted includes within the shader root, rejects cycles,
path/symlink escapes and invalid or duplicate defines, and bounds expansion to
32 files deep / 4 MiB. Includes are textual and expanded before GLSL preprocessing;
conditional or macro-generated includes are not supported. The first line must
be `#version 450`; included files must not contain a version directive.

For each stage it writes `.spv`, `.spv.gles`, `.spv.json` and expanded `.spv.glsl`.
The manifest retains SPIRV-Cross reflection, dependency names and source/output
SHA-256 values. These are build artifacts, not a runtime shader cache format.
Push constants become a GLES uniform block bound to the device's last UBO slot.
Generated source and reflected names are embedded for the shared cube. The GLES
backend verifies resource names/slots/types/stage visibility against the RHI layout
before linking, then maps program UBOs and samplers to RHI slots. General automatic
RHI layout generation is still pending.

CMake rebuilds both cube stages when any shared `.glsl` include changes. The
compiler function accepts `--define` arguments for additional named permutations.
Both host and Android runners need the `spirv-cross` executable; Android uses
the NDK shader compiler for SPIR-V and the runner's SPIRV-Cross for GLES output.

## Verification

Local Python preprocessor regressions are allowed; no local Gradle, NDK or CMake
builds. Host CI validates both Vulkan modules, compiles generated ES shaders,
checks UBO/sampler/push-constant reflection and output hashes, builds a non-default
permutation and checks a real compiler failure. Existing Vulkan rendering tests
must remain green. Android CI must build and pass its existing tests for the same
pushed commit. Generated source, SPIR-V and manifests are uploaded for review.

Initial shader-tooling code `60eabb7` passed both workflows. The continuation adds
six fixed-time/aspect comparisons against Vulkan/Lavapipe: mean absolute RGB error
at most 2/255 and at most 1% of pixels with a channel error above 16/255. Both images
must contain foreground and opaque alpha. GL readback rows are explicitly flipped
to the shared top-left image convention. Thresholds allow rasterizer edge/precision
differences while detecting incorrect uniforms, UVs, depth, winding or orientation.
All six comparisons and the 20 EGL surface-replacement cycles passed for
`f231143`, which passed Host tests and Android APK. See [validation evidence](Phase7Validation.md).
No new phone evidence is recorded.

## GLES platform and current limits

`CreateGlesRHIDevice()` borrows the calling thread's current EGL context, requires
ES 3.2 and does not create or terminate EGL. Destroy resources and the device while
that context is current. The platform can replace the EGL surface on the same
context and call `RecoverSurface`; context replacement requires a new device and
resource recreation. Android already tears down RHI resources before EGL and
recreates them on the next native-window initialization. Pbuffer CI tests exercise
20 real surface replacements; Android compositor/driver acceptance is separate.

The first backend supports graphics/transfer on one context, descriptor set zero,
eight non-array slots, 128-byte push constants, triangle draws and zero first
instance. Unsupported creation/commands fail explicitly. Timestamps and compute
are advertised unavailable. Readback currently supports RGBA8; BGRA formats,
descriptor arrays, anisotropy, other readback formats and asynchronous program
compilation/cache are not exposed. All resource lifetimes and queue operations use
the game thread. Commands hold borrowed resources until execution; callers must
retain them until their fence completes. Swapchains own one offscreen color image
and blit to the platform EGL surface on present; callers fence before reusing it.

Android keeps `lsg.renderer=gles` for Phase 5 input diagnostics. Use
`lsg.renderer=gles-cube` to force the shared cube; normal launch selects Vulkan
and uses the GLES cube when Vulkan initialization or rendering fails. No phone
installation or Shizuku operation is part of this implementation step.

Phase 7 is complete only when both backends meet the image threshold and editing
a shader reloads live. Runtime async compilation/cache/reload, error banner and
the global shader library are still open.
