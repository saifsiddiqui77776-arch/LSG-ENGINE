# LSGRHIVulkan

Vulkan 1.1 backend for `LSGRHI`, featuring:
- Dynamic `libvulkan.so` loader (`VK_NO_PROTOTYPES`)
- Vulkan Memory Allocator (VMA)
- Debug validation layer (`VK_LAYER_KHRONOS_validation`) and `VK_EXT_debug_utils` markers
- Persisted `VkPipelineCache` with hardware/UUID validation
- Swapchain pre-rotation (`preTransform = currentTransform`) and `SURFACE_LOST`/`OUT_OF_DATE` recovery
- GPU timestamp queries and ASTC LDR texture support
