# LSGRHIVulkan

Vulkan 1.1 backend for `LSGRHI`, featuring:
- Dynamic `libvulkan.so` loader (`VK_NO_PROTOTYPES`)
- Vulkan Memory Allocator (VMA)
- Debug validation layer (`VK_LAYER_KHRONOS_validation`) and `VK_EXT_debug_utils` markers
- Persisted `VkPipelineCache` with hardware/UUID validation
- Swapchain pre-rotation (`preTransform = currentTransform`) and `SURFACE_LOST`/`OUT_OF_DATE` recovery
- GPU timestamp queries and ASTC LDR texture support

Graphics and transfer queues share the ordered graphics family; compute is
exposed when that family supports it. Debug validation is required when requested
and includes synchronization validation. Readback mapping invalidates VMA memory;
updates and unmaps flush CPU writes. GPU resources must outlive their fence.
Host XCB WSI exists for Lavapipe/Xvfb recovery tests; Android retains its native
window through each surface lifetime. Device acceptance remains separately
tracked in [validation scope](../../../../Docs/Phase6Validation.md).
