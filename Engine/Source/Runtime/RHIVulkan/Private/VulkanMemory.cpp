#define VMA_IMPLEMENTATION
#include "VulkanMemory.h"

VmaAllocator CreateVulkanMemoryAllocator(VkInstance Instance, VkPhysicalDevice PhysicalDevice,
                                         VkDevice Device, const FVulkanDispatch& Vk) {
    VmaVulkanFunctions Functions{};
    Functions.vkGetInstanceProcAddr = Vk.GetInstanceProcAddr;
    Functions.vkGetDeviceProcAddr = Vk.GetDeviceProcAddr;

    VmaAllocatorCreateInfo CreateInfo{};
    CreateInfo.vulkanApiVersion = VK_API_VERSION_1_1;
    CreateInfo.physicalDevice = PhysicalDevice;
    CreateInfo.device = Device;
    CreateInfo.instance = Instance;
    CreateInfo.pVulkanFunctions = &Functions;

    VmaAllocator Allocator = VK_NULL_HANDLE;
    if (vmaCreateAllocator(&CreateInfo, &Allocator) != VK_SUCCESS) {
        return VK_NULL_HANDLE;
    }
    return Allocator;
}

void DestroyVulkanMemoryAllocator(VmaAllocator Allocator) {
    if (Allocator != VK_NULL_HANDLE) {
        vmaDestroyAllocator(Allocator);
    }
}
