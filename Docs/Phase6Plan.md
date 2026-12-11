# Phase 6 Plan — RHI Core and Vulkan 1.1 Backend

## 1. Scope and Goals
- Build a clean-room, production-quality `LSGRHI` abstraction and `LSGRHIVulkan` backend targeting Vulkan 1.1 on Android arm64 and Linux Host CI (Lavapipe).
- Zero TODOs, zero placeholders, C++20, `-fno-exceptions -fno-rtti`, `-Wall -Wextra -Werror` on all first-party code.
- Preserve existing GLES3 fallback path (`InputDebugOverlay`) and all Phase 5 input/instrumentation tests (`Phase5DeviceTest`, `LSGInputOverlayTests`).

## 2. Module Layout
- `Engine/Source/Runtime/RHI/` (`LSGRHI`, links `LSGCore`):
  - `Public/RHITypes.h`, `Private/RHITypes.cpp`: formats (including ASTC 4x4/6x6/8x8 UNORM/SRGB), usages, states, blend/cull/compare/load/store ops, vertex formats, descriptor types.
  - `Public/RHIResources.h`: descriptors and RAII resource interfaces (`IRHIBuffer`, `IRHITexture`, `IRHISampler`, `IRHIShader`, `IRHIDescriptorSetLayout`, `IRHIDescriptorSet`, `IRHIPipelineLayout`, `IRHIPipeline`, `IRHIFence`, `IRHISwapchain`).
  - `Public/RHICommandList.h`: command recording, render pass, barriers, copy, draw, GPU timestamps, debug markers.
  - `Public/RHIDevice.h`: device creation, capabilities, pipeline cache load/save, timestamp resolution, validation error tracking, device-lost state.
   - `Public/RenderGraph.h`, `Private/RenderGraph.cpp`: DAG scheduling, dead-pass culling, lifetime analysis, compatible physical-resource alias slots, automatic resource barriers, execution. Memory statistics estimate texel payload; incompatible resources never report shared storage.
  - `Public/LitCubeScene.h`, `Private/LitCubeScene.cpp`: 24-vertex lit textured cube mesh, procedural RGBA8 & Khronos-spec ASTC 4x4 void-extent texture generator, RenderGraph pass builder, MVP + directional lighting + pre-rotation calculation.
- `Engine/Shaders/`:
  - `LitCube.vert`, `LitCube.frag` (GLSL 450 -> Vulkan 1.1 SPIR-V at build time).
  - `Engine/Source/Programs/ShaderCompiler/EmbedSpirv.py`: emits `LitCubeShadersSpirv.h` with SPIR-V word arrays.
- `Engine/Source/Runtime/RHIVulkan/` (`LSGRHIVulkan`, links `LSGCore`, `LSGRHI`, VMA `v3.5.0`):
  - `Public/VulkanRHI.h`: factory and Vulkan 1.1 availability probe.
  - `Private/VulkanLoader.h/.cpp`: dynamic `libvulkan.so` loader via `dlopen` + `vkGetInstanceProcAddr`/`vkGetDeviceProcAddr`.
  - `Private/VulkanMemory.h/.cpp`: VMA integration (`VMA_STATIC_VULKAN_FUNCTIONS=0`, `VMA_DYNAMIC_VULKAN_FUNCTIONS=1`).
  - `Private/VulkanDevice.h/.cpp`: Vulkan 1.1 instance/device, `VK_LAYER_KHRONOS_validation` + `VK_EXT_debug_utils` in debug, disk-persisted `VkPipelineCache`, GPU timestamp pool, debug markers.
  - `Private/VulkanResources.h/.cpp`: VMA buffers/textures, staging uploads, ASTC/RGBA formats, samplers, shaders, descriptors, pipelines, fences.
  - `Private/VulkanSwapchain.h/.cpp`: `VK_KHR_android_surface` swapchain, `preTransform = currentTransform` pre-rotation, `OUT_OF_DATE`/`SUBOPTIMAL`/`SURFACE_LOST` recovery, 2 frames in flight.
  - `Private/VulkanCommandList.h/.cpp`: render pass & framebuffer cache, `EResourceState` barriers, timestamps, debug markers.

## 3. Android and CI Integration
- `app/src/main/cpp/VulkanCubeRenderer.h/.cpp` + `main.cpp`: run Vulkan 1.1 `FLitCubeScene` on `ANativeWindow` with pre-rotation, persisted pipeline cache, surface-loss recovery, and clean GLES3 fallback if Vulkan 1.1 is unavailable. Keep `FPlatformWindow`, `FAndroidInput`, `PublishDebugInput`, and `InputDebugOverlay` intact.
- `.github/workflows/android.yml`: download Khronos `Vulkan-ValidationLayers` (`vulkan-sdk-1.4.363.1`) into `app/src/debug/jniLibs/arm64-v8a/` so debug APK bundles `libVkLayer_khronos_validation.so` (excluded from release/profile APKs).
- `.github/workflows/host-tests.yml`: install `libvulkan-dev`, `mesa-vulkan-drivers`, `vulkan-validationlayers`, and `glslang-tools` to compile shaders and run real Vulkan + RenderGraph tests on Lavapipe.
- Update `THIRD_PARTY_LICENSES.md`, `PROJECT_STATE.md`, `CHANGELOG.md`, and `LSG_PROGRESS.md`.

## 4. Continuation and acceptance (2026-12-10)
- Continue the existing `feature/phase-6-rhi` implementation, based on current main; the working tree was clean. The first Host tests and Android APK runs failed compilation, so no runtime success is claimed yet.
- First repair integration with the existing Core string and quaternion APIs, then review resource ownership, frame synchronization, aliasing barriers, query reuse, swapchain recovery and preserved input diagnostics.
- Add regression coverage for invalid graph dependencies, resource reuse, queue submission/fences, pipeline cache rejection and real Vulkan rendering. Host CI must require the Lavapipe ICD and validation layer rather than silently skip the Vulkan suite.
- Compile and validate Vulkan 1.1 SPIR-V during the build. Package the Khronos validation layer in the debug APK only; retain the GLES diagnostic route and Phase 5 unit, offscreen and instrumentation coverage.
- Build exclusively on GitHub Actions. Read failed job logs and fix failures until Host tests (including stress, sanitizers, Vulkan and GLES) and Android APK succeed for the same final commit.
- Record phone-only acceptance separately: sustained 60 FPS, zero validation errors, ASTC sampling, pre-rotation, cache warm restart and 20 background/rotation/surface recreation cycles remain pending until observed on hardware.
- Finish with an open PR to main, no merge, a concise progress file, current license notices and a `CONTINUE FROM` entry in `PROJECT_STATE.md`.

## 5. Review implementation
- Each in-flight frame retains its depth target and graph until its acquire fence completes; queries use two indices per frame slot and resolve before reset, without waiting on unwritten queries.
- Render graph tracks state per physical alias slot, inserts write dependencies even without a layout change, rejects invalid/uninitialized/cyclic graphs and culls unused resource versions. Compatible resources share one VMA image/buffer across disjoint lifetimes.
- Linux XCB WSI under Xvfb exercises the same swapchain implementation through acquire/submit/present, resize and 20 surface detach/recover cycles with synchronization validation enabled. It does not certify Android's compositor or driver.
- Debug shell provides INPUT/CUBE switching. The `lsg.renderer=gles` intent extra explicitly selects the preserved GLES overlay; Phase 5 instrumentation selects this path.
- Pipeline cache envelopes carry size, adapter/driver identity, ABI, validation mode, UUID and payload integrity; driver bytes remain opaque and files are replaced by rename. Unknown/corrupt files rebuild an empty cache.
- RHI exposes graphics/transfer/compute submission queues. Phase 6 maps them to one ordered Vulkan graphics family; compute is advertised only when that family supports it. Queue/fence reuse and actual transient alias render/readback have Vulkan regressions.
- Query depth attachment support and select D32, D24/S8 or D16 for the Android cube, avoiding an unsupported hard-coded depth format on Vulkan 1.1 hardware.

## 6. Implementation result
- The implementation above is complete and code `afa9d82` passed Host tests and Android APK on GitHub Actions. Evidence and the ASTC host capability skip are recorded in `Docs/Phase6Validation.md`.
- Phase 6's physical acceptance target remains open: the phone must demonstrate sustained 60 FPS, zero validation errors and successful Android surface recovery. Phase 3 phone checks and Phase 5 hardware checks are retained.
- Keep the verified follow-up PR open and unmerged; `PROJECT_STATE.md` records the continuation point. No Phase 7 work is included.
