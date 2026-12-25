# Progress

## Current status

Fresh start. Step 1 (repo audit) found the GitHub repository and local project directory empty except for the supplied `MASTER_PROMPT.md`; no implementation, legacy plan, `fix/recreate-focus` branch, CI, or signing setup was present. The owner confirmed this is a separate project and should start fresh.

## Step tracking

- [x] Step 1 — Repo audit (read-only; no files changed).
- [x] Step 2 — Initial documentation files committed and pushed on `feature/step02-md-files` (no build/CI workflow exists yet; Gradle/CMake/NDK and GitHub Actions CI are planned for Steps 3–4).
- [x] Step 3 — Gradle/CMake/NDK project structure and pinned versions; host CMake compile-check passed. Android APK build and GitHub Actions CI remain unverified; engine features are scaffolding only.
- [x] Step 4 — GitHub Actions workflow added for host CMake/CTest and debug APK artifact; CI run status pending verification; local CMake host build and 1 CTest passed. Signed release APK remains blocked until existing protected signing configuration is established by the owner.
- [x] Step 5 — Core logging/assertions, heap allocator, common containers, basic math, and bounded job queue added; host build and core tests pass. Features are foundational, not a complete engine core.
- [x] Step 6 — Android lifecycle/surface/touch/key JNI callbacks, app-private storage path access, and native event queue/API implemented. Host build/tests pass; GitHub Actions on commit `af604f2` passed host tests and Android debug APK build. Engine-loop consumption/rendering remain future steps.
- [x] Step 7 — Added explicit reflection descriptors and bounded, versioned field-document encoding/decoding with schema validation; host CMake build and 1 CTest pass. GitHub Actions host tests and Android debug APK passed. This is a foundational serializer, not a complete asset/project persistence system.
- [x] Step 8 — Added world/level/actor/component ticking, pawn, game mode, and player controller foundations with generation-tagged IDs; host checks and CI host/APK jobs pass.
- [x] Step 9 — Added Android Vulkan RHI initialization, device/graphics-queue selection, surface/swapchain setup and resize, and in-memory pipeline-cache creation; host build/tests and CI host/APK jobs pass. No rendering submission/presentation loop or device validation.
- [x] Step 10 — Added optional build-time GLSL→SPIR-V compilation, sample vertex/fragment shaders, and host SPIR-V structural validation; host CMake build generated both SPIR-V files and 1 CTest passed; CI pending. On-device shader compiler/module loading remains unimplemented.
- [x] Step 11 — Added CPU render-graph dependency/state planning with validation and bounded cluster-light assignment over pre-projected bounds; host CMake build and 1 CTest pass; CI pending. No Vulkan execution or GPU lighting.
- [x] Step 12 — Added Material system with MaterialManager and Material struct; host CMake build and 1 CTest pass; CI pending. No runtime shader binding or material binding to meshes is implemented yet.
- [x] Step 13 — Added camera view/projection matrices, static mesh vertex/index data and local AABB computation, and CPU frustum-plane extraction/AABB culling with tests. Host build and 1 CTest pass; CI pending. No GPU mesh buffers, instanced draw submission, or renderer integration.
- [x] Step 14 — Added validated CPU light descriptions/manager for directional, point, spot, and sky lights with configurable per-type limits and host tests. Host build and 1 CTest pass; CI pending. No GPU lighting data, shader integration, or shadows.
- [x] Step 15 — Added a CPU shadow planner for configurable cascaded-sun split distances and bounded point/spot shadow assignments. Host build and tests pending; no cascade fitting, depth-map resources, shadow rendering, or Vulkan integration.
- [x] Step 16 — Added validated toggleable CPU post-process planning for exposure, SSAO, fog, bloom, FXAA, and tonemapping. Host build/tests pending; no post-process shaders, render targets, or GPU execution.
- [x] Step 17 — Added CPU helpers for screen-radius LOD selection, hysteresis-safe occlusion result tracking, sample-averaged dynamic render-scale control, renderer stats, and Low/Medium/High scalability presets. Host build/tests pending; no GPU occlusion query, actual resolution change, or runtime stats wiring.
- [x] Step 18 — Added optional pinned Dear ImGui docking core source integration and honest framework-availability reporting; default build remains dependency-free. Host build/tests pass with the framework disabled; optional dependency build and Android/Vulkan backend not yet verified/implemented.
- [ ] Steps 19–64 — Not implemented.
## Feature status

The engine, renderer, editor, runtime, and Blueprint remain incomplete. Step 6 wires Android lifecycle, surface, touch, key, and app-private storage data into native platform APIs/events. Step 7 adds explicit reflection metadata and bounded versioned field serialization, not project/assets persistence. Step 8 adds a foundational in-memory world/level actor model and synchronous ticking; it does not implement component mutation during ticks, transform hierarchy, actor slot reuse, gameplay systems, or Android engine-loop integration. Step 9 adds Vulkan RHI resource setup only: no acquire/submit/present loop, frame sync, persistent pipeline cache, or device-loss recovery; device validation has not happened. Step 10 compiles basic shaders into SPIR-V at build time when an external compiler is available and validates module structure on the host; it does not implement editor-authored shader compilation or Vulkan shader-module creation. Step 11 adds an in-memory CPU graph planner and a bounded cluster assignment helper; there is no Vulkan barrier emission, graph execution, projection/depth slicing, GPU cluster data, or actual clustered shading.

## Build and CI

Gradle/CMake/NDK structure and GitHub Actions workflow exist. Step 6 local host build and core tests pass; GitHub Actions for commit `af604f2` passed host tests and Android debug APK build. Signed release setup is not available in repository configuration.
