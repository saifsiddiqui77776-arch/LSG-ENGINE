# Phase 7 runtime shader design

## Decision (2026-12-11)

Link glslang 14.3.0 and SPIRV-Cross vulkan-sdk-1.4.304.1 statically into
the Android app and host tests. Use glslang's C API for GLSL 450 to Vulkan 1.1
SPIR-V and SPIRV-Cross's C API for ES 3.2 and reflection. shaderc is unnecessary:
glslang supplies the compiler without shaderc's extra wrapper/optimizer dependency.
Only permissive BSD, MIT and Apache licenses are allowed; ship upstream notices.
First-party code remains C++20 without exceptions or RTTI. glslang disables both;
SPIRV-Cross keeps internal exceptions behind its C API, which returns failures
instead of aborting on unsupported valid shader constructs. No C++ exception
crosses the boundary. Builds run exclusively in GitHub Actions.

## Compilation and publication

A single owned worker accepts immutable source snapshots, compiles both graphics
stages and links their SPIR-V interfaces. It produces owned SPIR-V, GLES text,
binding names and reflection. Queue at most one replacement snapshot while busy;
generation checks discard superseded results. Destruction joins the worker before
releasing state. Never access GL, Vulkan, Android views or scene objects there.

On the game thread, build candidate shaders and a candidate pipeline against the
active descriptor/push-constant ABI. Reject incompatible hot edits. Publish only
after complete success and device-idle synchronization; preserve all old resources
on any compiler, reflection, backend or link failure. Error text persists in the
diagnostic shell's red banner until a successful edit. Embedded offline shaders
remain the startup fallback.

## Persistence and edits

GLES program binaries use an explicit bounded, versioned, checksummed envelope.
Keys cover vendor, renderer, GL/GLSL versions (driver identity), binary format,
both complete generated sources, reflection and pipeline layout. Atomic replacement
prevents partial writes. Driver rejection or corrupt/wrong-key data is a cache
miss and falls back to source linking. Vulkan retains its existing driver/UUID
validated pipeline cache. CPU compilation is asynchronous; final GPU creation
uses the game thread and may briefly stall it.

Debug Android seeds expanded flat shader snapshots into app-private editable files.
Offline includes are already expanded; runtime editor files cannot use includes.
Poll complete contents every 250 ms; do not rely on timestamp resolution. Atomic
editor saves avoid partial snapshots. The diagnostic shell exposes an editor and compiler status. Production
startup uses embedded shaders until an explicit editable directory is configured.

## Reflection and acceptance

Merge descriptors by set/binding, verify type/count/block ABI across stages and
combine visibility. Verify vertex outputs against fragment inputs and push ranges.
Construct layouts for fullscreen, UI, mesh base and post shaders from reflection.
Current GLES limits (set zero, eight non-array bindings, 128-byte push data) are
validated before GPU creation.

CI must exercise real compilation errors, async replacement, stale generations,
reflection conflicts, cache corruption/rejection and backend reload preservation.
Phone acceptance requires a visible live source edit on both backends, red banner
and recovery, fixed-time Vulkan/GLES images meeting mean RGB <= 2/255 and <= 1%
pixels above 16/255, orientation and automatic Vulkan-to-GLES fallback. CI success
alone does not close Phase 7. PR #15 stays unmerged.

## Step 5 render path

The shared demo now records LitCubeMainPass into a sampled scene texture,
GlobalPostPass into a second texture, then GlobalFullscreenPass into the caller's
final target. Post uses exposure 1 and `1 - exp(-color * exposure)`; Fullscreen
copies that result. Both pipelines construct descriptor layouts from reflection.
Each in-flight slot owns separate scene/post textures, descriptor sets and post
uniforms; the caller must wait for its fence before reuse or resizing. The graph
inserts attachment-to-sampling barriers and transitions the final target.

Fullscreen image passes use a positive viewport to preserve each backend's native
texture row order; cube geometry retains the negative Vulkan viewport. Canonical
top-left readback is unchanged. The host image regression compares the processed
output with CPU tone-map values from an unprocessed render, then compares Vulkan
and GLES outputs at 96x64 and 64x96 with the original acceptance thresholds.
All existing shared-cube tests and phone acceptance captures use these passes by
default. UI is currently compile/reflection tested only. MeshBase is the LitCube
program, not a separate general mesh/material renderer. Passing CI/device
evidence for implementation `81fdc7f` is recorded in
[Phase 7 validation](Phase7Validation.md).
