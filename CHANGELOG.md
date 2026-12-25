# Changelog

Not yet released.

## Unreleased

- Step 18: enabled Dear ImGui docking core plus Android/Vulkan backends behind `LSG_ENABLE_IMGUI` (ON in Android APK Gradle build, OFF default for host). Extended Vulkan RHI with render pass, swapchain image views/framebuffers, command buffers, fences/semaphores, clear presentation and resize. Added near-black/dark-grey/blue density-scaled touch theme, Android UI host render thread, synchronous surface detach/lifecycle pause, and tap-vs-drag touch scrolling test list. Editor panels, docking layout, and on-device checks remain unimplemented.
- Step 18 blank-window hardening: wait/retry for non-zero Android surface extent, retry Vulkan init with visible status, treat swapchain acquire timeout as non-fatal, handle out-of-date resize, add detailed RHI error strings, Android logcat sink (`LSG`), JNI UI status, and temporary on-screen diagnostics overlay until first presented frame (`READY`). Root cause of the Phase H blank screen is not yet confirmed; device retest pending.

- Step 17: added CPU LOD selection, conservative occlusion-result tracking, dynamic-resolution scale control, stats data, and three scalability presets. No GPU occlusion queries, actual render-target resizing, or runtime metrics wiring.

- Step 16: added a validated ordered CPU post-process plan for exposure, SSAO, fog, bloom, FXAA, and tonemapping. No shader or GPU execution is implemented.

- Step 15: added CPU cascade split planning and a capped local point/spot shadow assignment list. No depth maps, cascade fitting, shadow passes, or Vulkan integration.

- Step 14: added CPU light descriptions and capacity-limited manager for directional, point, spot, and sky lights, with validation and host tests. GPU upload, shader lighting, and shadows remain unimplemented.

- Step 13: added camera transforms/projection, static CPU mesh data and bounds, and conservative CPU frustum culling with host tests. No GPU upload, instanced draw submission, or renderer integration.

- Step 12: added a Material system (Material struct with albedo/roughness/metallic parameters and named-texture slots, plus a MaterialManager with create/get/release). Host build/tests pending; no runtime shader binding or mesh association yet.
- Step 11: added a CPU render-graph planner for explicit dependencies, topological ordering, resource state transitions, and validation; added bounded CPU cluster-light assignment for pre-projected bounds. No Vulkan graph execution or GPU clustered lighting.
- Step 10: added optional CMake build-time GLSL-to-SPIR-V compilation using host `glslangValidator`/`glslc`, basic vertex/fragment shaders, and bounded structural SPIR-V validation with host tests; local host build generated both `.spv` files. CI installs `glslang-tools`; editor-authored compilation and Vulkan module loading remain unimplemented.
- Step 9: added Android Vulkan RHI setup for instance, graphics/present-capable device and queue selection, native surface, FIFO swapchain with resize/recreation, image listing, and in-memory pipeline-cache creation. Local host build and 1 CTest pass; Android CI pending; no frame submission/presentation or device test.
- Step 8: added in-memory world/level/actor/component foundations, synchronous enabled-component ticking, pawn, game mode, player controller, and generation-tagged actor IDs with host tests. Android engine-loop integration and broader gameplay systems remain unimplemented.
- Step 7: added explicit type/property reflection descriptors and a bounded little-endian versioned document format with duplicate/size checks and schema validation. Host build/tests pending; persistence integration remains unimplemented.
- Step 6: added Android lifecycle, native-window surface/extent, touch/key, and app-private storage-path callbacks through JNI into a thread-safe native event queue. Host build/tests and GitHub Actions host/Android APK jobs passed. Event consumption by an engine loop and rendering remain unimplemented future systems.
- Step 5: added core logging/assertions, a heap allocator adapter, bounded stack/common container aliases, basic vector/matrix math, and a bounded thread-safe job queue. Added host tests for core behavior; local CMake build and 1 CTest pass. Step 5 GitHub Actions run pending.
- Step 4: added GitHub Actions host CMake/CTest and Android debug APK artifact jobs, plus a host scaffold smoke test. Local host CMake build and 1 CTest passed; CI status pending actual workflow run. Signed release APK setup was not available and was not guessed or configured.
- Step 3: added pinned Gradle/Android/Kotlin/CMake/NDK project scaffolding, thin landscape Android shell, and CMake module targets for core, platform, renderer, runtime, and editor. Host CMake compile-check passed; no APK or GitHub Actions build is available yet. Engine/editor functionality remains not implemented.
- Step 2: added initial project documentation for the fresh-start LSG ENGINE repository, architecture, roadmap, UI, build, renderer, Blueprint, assets, testing, contribution, and security policies, and pushed `feature/step02-md-files` to GitHub (no build or CI workflow exists yet; planned for Steps 3–4).
- Step 1: completed read-only repository audit; confirmed the project starts fresh. No files changed in that step.
