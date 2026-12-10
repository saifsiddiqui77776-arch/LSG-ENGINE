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
  - `Public/RenderGraph.h`, `Private/RenderGraph.cpp`: DAG scheduling, dead-pass culling, lifetime analysis, interval-coloring transient resource aliasing, automatic resource barriers, execution.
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
