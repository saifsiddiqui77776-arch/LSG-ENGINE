# Renderer

## Status

No renderer code exists yet. This document records the target direction; it does not claim Vulkan support is implemented.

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
