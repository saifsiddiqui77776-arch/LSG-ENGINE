# Renderer

## Status

Step 9 adds a Vulkan RHI foundation for Android instance/device/surface/swapchain initialization, surface resize/recreation, image enumeration, and an in-memory pipeline cache. Step 10 adds a build-time GLSL-to-SPIR-V custom target when `glslangValidator` or `glslc` is available, plus host-side structural validation of SPIR-V blobs. CI verifies shader compilation and Android compilation; no device shader-module creation is implemented or validated. Acquire/submit/present, frame synchronization, pipeline creation/cache persistence, and device-loss recovery are still missing. Step 11 adds a CPU render-graph dependency/state planner with cycle and read-before-write checks, plus a bounded CPU cluster-light assignment utility over pre-projected inclusive bounds. No Vulkan barriers, graph resource allocation, command execution, projection/depth slicing, GPU cluster buffers, or actual lighting are implemented. The renderer must not be presented as drawing or as device-validated.

## Target pipeline

- Android Vulkan RHI with surface/swapchain handling, rotation, resources, and pipeline cache.
- Build-time SPIR-V shader pipeline; later, an on-device compiler for Material Editor iteration.
- Render graph and clustered forward rendering.
- Camera and static-mesh rendering, instancing, and frustum culling.
- PBR materials, ASTC textures, image-based lighting, sky, and editable directional/point/spot lights.
- Cascaded sun shadows with limited local shadows.
- Toggleable tonemapping, exposure, bloom, anti-aliasing, SSAO, and fog.
- LOD, occlusion culling, dynamic resolution, stats overlay, and Low/Medium/High presets.

## Constraints and validation

Target Android phone GPUs, including the Mali-G57 in the test phone. Handle unsupported capabilities and Vulkan errors without presenting a broken viewport. Plan for thermal throttling, 60 FPS, and less than 1.5 GB total app memory. Graphics validation and device profiling are Phase H work; compile checks do not prove device stability.
