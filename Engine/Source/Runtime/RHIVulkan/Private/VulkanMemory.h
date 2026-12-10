#pragma once

#include "VulkanLoader.h"

#if !defined(VMA_STATIC_VULKAN_FUNCTIONS)
#define VMA_STATIC_VULKAN_FUNCTIONS 0
#endif
#if !defined(VMA_DYNAMIC_VULKAN_FUNCTIONS)
#define VMA_DYNAMIC_VULKAN_FUNCTIONS 1
#endif

#include "vk_mem_alloc.h"

VmaAllocator CreateVulkanMemoryAllocator(VkInstance Instance, VkPhysicalDevice PhysicalDevice,
                                         VkDevice Device, const FVulkanDispatch& Vk);
void DestroyVulkanMemoryAllocator(VmaAllocator Allocator);
