# Phase 7 — GLES fallback and shared shader pipeline

Started 2026-12-11 from current `origin/main`, on `feature/phase-7-shaders`.
Build only on GitHub Actions; use feature PRs and keep this PR unmerged.

## Scope and delivery

1. Shared offline shader pipeline (this PR): bounded local includes, deterministic
   `--define NAME[=VALUE]` permutations, Vulkan 1.1 SPIR-V, SPIRV-Cross GLSL ES 3.2
   and reflection manifests. The existing Vulkan cube uses the shared source path.
2. GLES 3.2 backend implementing the existing RHI: resources, descriptors, graphics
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

`CompileShader.py` expands quoted includes within the shader root, rejects cycles,
path/symlink escapes and invalid or duplicate defines, and bounds expansion to
32 files deep / 4 MiB. Includes are textual and expanded before GLSL preprocessing;
conditional or macro-generated includes are not supported. The first line must
be `#version 450`; included files must not contain a version directive.

For each stage it writes `.spv`, `.spv.gles`, `.spv.json` and expanded `.spv.glsl`.
The manifest retains SPIRV-Cross reflection, dependency names and source/output
SHA-256 values. These are build artifacts, not a runtime shader cache format.
Push constants become a GLES uniform block and require explicit backend binding;
this PR does not yet consume the GLES output at runtime. Reflection is retained
for the next descriptor-layout step, not yet used to generate RHI layouts.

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

Phase 7 is complete only when the two backends meet the master prompt's golden
image threshold and editing a shader reloads live. This first PR does not claim
those acceptance checks or new phone testing.
