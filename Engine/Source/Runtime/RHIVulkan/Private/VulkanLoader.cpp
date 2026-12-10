#include "VulkanLoader.h"

#include <dlfcn.h>

namespace {

template <typename FnType>
void LoadGlobalFn(PFN_vkGetInstanceProcAddr GetInstProc, FnType& OutFn, const char* Name) {
    OutFn = reinterpret_cast<FnType>(GetInstProc(VK_NULL_HANDLE, Name));
}

template <typename FnType>
void LoadInstanceFn(PFN_vkGetInstanceProcAddr GetInstProc, VkInstance Instance, FnType& OutFn,
                    const char* Name) {
    OutFn = reinterpret_cast<FnType>(GetInstProc(Instance, Name));
}

template <typename FnType>
void LoadDeviceFn(PFN_vkGetDeviceProcAddr GetDevProc, VkDevice Device, FnType& OutFn,
                  const char* Name) {
    OutFn = reinterpret_cast<FnType>(GetDevProc(Device, Name));
}

}  // namespace

bool FVulkanDispatch::LoadLibrary() {
    if (LibraryHandle != nullptr && GetInstanceProcAddr != nullptr) {
        return true;
    }
    LibraryHandle = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    if (LibraryHandle == nullptr) {
        LibraryHandle = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    }
    if (LibraryHandle == nullptr) {
        return false;
    }
    GetInstanceProcAddr =
        reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(LibraryHandle, "vkGetInstanceProcAddr"));
    if (GetInstanceProcAddr == nullptr) {
        Unload();
        return false;
    }

    LoadGlobalFn(GetInstanceProcAddr, EnumerateInstanceVersion, "vkEnumerateInstanceVersion");
    LoadGlobalFn(GetInstanceProcAddr, EnumerateInstanceLayerProperties,
                 "vkEnumerateInstanceLayerProperties");
    LoadGlobalFn(GetInstanceProcAddr, EnumerateInstanceExtensionProperties,
                 "vkEnumerateInstanceExtensionProperties");
    LoadGlobalFn(GetInstanceProcAddr, CreateInstance, "vkCreateInstance");
    return CreateInstance != nullptr;
}

bool FVulkanDispatch::LoadInstance(VkInstance Instance) {
    if (GetInstanceProcAddr == nullptr || Instance == VK_NULL_HANDLE) {
        return false;
    }
    LoadInstanceFn(GetInstanceProcAddr, Instance, GetDeviceProcAddr, "vkGetDeviceProcAddr");
    LoadInstanceFn(GetInstanceProcAddr, Instance, DestroyInstance, "vkDestroyInstance");
    LoadInstanceFn(GetInstanceProcAddr, Instance, EnumeratePhysicalDevices,
                   "vkEnumeratePhysicalDevices");
    LoadInstanceFn(GetInstanceProcAddr, Instance, GetPhysicalDeviceProperties,
                   "vkGetPhysicalDeviceProperties");
    LoadInstanceFn(GetInstanceProcAddr, Instance, GetPhysicalDeviceProperties2,
                   "vkGetPhysicalDeviceProperties2");
    LoadInstanceFn(GetInstanceProcAddr, Instance, GetPhysicalDeviceFeatures,
                   "vkGetPhysicalDeviceFeatures");
    LoadInstanceFn(GetInstanceProcAddr, Instance, GetPhysicalDeviceFormatProperties,
                   "vkGetPhysicalDeviceFormatProperties");
    LoadInstanceFn(GetInstanceProcAddr, Instance, GetPhysicalDeviceMemoryProperties,
                   "vkGetPhysicalDeviceMemoryProperties");
    LoadInstanceFn(GetInstanceProcAddr, Instance, GetPhysicalDeviceQueueFamilyProperties,
                   "vkGetPhysicalDeviceQueueFamilyProperties");
    LoadInstanceFn(GetInstanceProcAddr, Instance, EnumerateDeviceExtensionProperties,
                   "vkEnumerateDeviceExtensionProperties");
    LoadInstanceFn(GetInstanceProcAddr, Instance, CreateDevice, "vkCreateDevice");

    LoadInstanceFn(GetInstanceProcAddr, Instance, DestroySurfaceKHR, "vkDestroySurfaceKHR");
    LoadInstanceFn(GetInstanceProcAddr, Instance, GetPhysicalDeviceSurfaceSupportKHR,
                   "vkGetPhysicalDeviceSurfaceSupportKHR");
    LoadInstanceFn(GetInstanceProcAddr, Instance, GetPhysicalDeviceSurfaceCapabilitiesKHR,
                   "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
    LoadInstanceFn(GetInstanceProcAddr, Instance, GetPhysicalDeviceSurfaceFormatsKHR,
                   "vkGetPhysicalDeviceSurfaceFormatsKHR");
    LoadInstanceFn(GetInstanceProcAddr, Instance, GetPhysicalDeviceSurfacePresentModesKHR,
                   "vkGetPhysicalDeviceSurfacePresentModesKHR");
#if defined(__ANDROID__)
    LoadInstanceFn(GetInstanceProcAddr, Instance, CreateAndroidSurfaceKHR,
                    "vkCreateAndroidSurfaceKHR");
#elif defined(LSG_VULKAN_XCB)
    LoadInstanceFn(GetInstanceProcAddr, Instance, CreateXcbSurfaceKHR, "vkCreateXcbSurfaceKHR");
#endif

    LoadInstanceFn(GetInstanceProcAddr, Instance, CreateDebugUtilsMessengerEXT,
                   "vkCreateDebugUtilsMessengerEXT");
    LoadInstanceFn(GetInstanceProcAddr, Instance, DestroyDebugUtilsMessengerEXT,
                   "vkDestroyDebugUtilsMessengerEXT");
    LoadInstanceFn(GetInstanceProcAddr, Instance, SetDebugUtilsObjectNameEXT,
                   "vkSetDebugUtilsObjectNameEXT");
    LoadInstanceFn(GetInstanceProcAddr, Instance, CmdBeginDebugUtilsLabelEXT,
                   "vkCmdBeginDebugUtilsLabelEXT");
    LoadInstanceFn(GetInstanceProcAddr, Instance, CmdEndDebugUtilsLabelEXT,
                   "vkCmdEndDebugUtilsLabelEXT");
    LoadInstanceFn(GetInstanceProcAddr, Instance, CmdInsertDebugUtilsLabelEXT,
                   "vkCmdInsertDebugUtilsLabelEXT");

    return DestroyInstance != nullptr && EnumeratePhysicalDevices != nullptr &&
           GetPhysicalDeviceProperties != nullptr && CreateDevice != nullptr &&
           GetDeviceProcAddr != nullptr;
}

bool FVulkanDispatch::LoadDevice(VkDevice Device) {
    if (GetDeviceProcAddr == nullptr || Device == VK_NULL_HANDLE) {
        return false;
    }
    LoadDeviceFn(GetDeviceProcAddr, Device, DestroyDevice, "vkDestroyDevice");
    LoadDeviceFn(GetDeviceProcAddr, Device, GetDeviceQueue, "vkGetDeviceQueue");
    LoadDeviceFn(GetDeviceProcAddr, Device, DeviceWaitIdle, "vkDeviceWaitIdle");
    LoadDeviceFn(GetDeviceProcAddr, Device, QueueSubmit, "vkQueueSubmit");
    LoadDeviceFn(GetDeviceProcAddr, Device, QueueWaitIdle, "vkQueueWaitIdle");
    LoadDeviceFn(GetDeviceProcAddr, Device, CreateCommandPool, "vkCreateCommandPool");
    LoadDeviceFn(GetDeviceProcAddr, Device, DestroyCommandPool, "vkDestroyCommandPool");
    LoadDeviceFn(GetDeviceProcAddr, Device, AllocateCommandBuffers, "vkAllocateCommandBuffers");
    LoadDeviceFn(GetDeviceProcAddr, Device, FreeCommandBuffers, "vkFreeCommandBuffers");
    LoadDeviceFn(GetDeviceProcAddr, Device, ResetCommandBuffer, "vkResetCommandBuffer");
    LoadDeviceFn(GetDeviceProcAddr, Device, BeginCommandBuffer, "vkBeginCommandBuffer");
    LoadDeviceFn(GetDeviceProcAddr, Device, EndCommandBuffer, "vkEndCommandBuffer");

    LoadDeviceFn(GetDeviceProcAddr, Device, CreateFence, "vkCreateFence");
    LoadDeviceFn(GetDeviceProcAddr, Device, DestroyFence, "vkDestroyFence");
    LoadDeviceFn(GetDeviceProcAddr, Device, WaitForFences, "vkWaitForFences");
    LoadDeviceFn(GetDeviceProcAddr, Device, ResetFences, "vkResetFences");
    LoadDeviceFn(GetDeviceProcAddr, Device, GetFenceStatus, "vkGetFenceStatus");

    LoadDeviceFn(GetDeviceProcAddr, Device, CreateSemaphore, "vkCreateSemaphore");
    LoadDeviceFn(GetDeviceProcAddr, Device, DestroySemaphore, "vkDestroySemaphore");

    LoadDeviceFn(GetDeviceProcAddr, Device, CreateImageView, "vkCreateImageView");
    LoadDeviceFn(GetDeviceProcAddr, Device, DestroyImageView, "vkDestroyImageView");
    LoadDeviceFn(GetDeviceProcAddr, Device, CreateSampler, "vkCreateSampler");
    LoadDeviceFn(GetDeviceProcAddr, Device, DestroySampler, "vkDestroySampler");
    LoadDeviceFn(GetDeviceProcAddr, Device, CreateShaderModule, "vkCreateShaderModule");
    LoadDeviceFn(GetDeviceProcAddr, Device, DestroyShaderModule, "vkDestroyShaderModule");

    LoadDeviceFn(GetDeviceProcAddr, Device, CreateDescriptorSetLayout, "vkCreateDescriptorSetLayout");
    LoadDeviceFn(GetDeviceProcAddr, Device, DestroyDescriptorSetLayout,
                 "vkDestroyDescriptorSetLayout");
    LoadDeviceFn(GetDeviceProcAddr, Device, CreateDescriptorPool, "vkCreateDescriptorPool");
    LoadDeviceFn(GetDeviceProcAddr, Device, DestroyDescriptorPool, "vkDestroyDescriptorPool");
    LoadDeviceFn(GetDeviceProcAddr, Device, AllocateDescriptorSets, "vkAllocateDescriptorSets");
    LoadDeviceFn(GetDeviceProcAddr, Device, FreeDescriptorSets, "vkFreeDescriptorSets");
    LoadDeviceFn(GetDeviceProcAddr, Device, UpdateDescriptorSets, "vkUpdateDescriptorSets");

    LoadDeviceFn(GetDeviceProcAddr, Device, CreatePipelineLayout, "vkCreatePipelineLayout");
    LoadDeviceFn(GetDeviceProcAddr, Device, DestroyPipelineLayout, "vkDestroyPipelineLayout");
    LoadDeviceFn(GetDeviceProcAddr, Device, CreatePipelineCache, "vkCreatePipelineCache");
    LoadDeviceFn(GetDeviceProcAddr, Device, DestroyPipelineCache, "vkDestroyPipelineCache");
    LoadDeviceFn(GetDeviceProcAddr, Device, GetPipelineCacheData, "vkGetPipelineCacheData");
    LoadDeviceFn(GetDeviceProcAddr, Device, CreateGraphicsPipelines, "vkCreateGraphicsPipelines");
    LoadDeviceFn(GetDeviceProcAddr, Device, DestroyPipeline, "vkDestroyPipeline");

    LoadDeviceFn(GetDeviceProcAddr, Device, CreateRenderPass, "vkCreateRenderPass");
    LoadDeviceFn(GetDeviceProcAddr, Device, DestroyRenderPass, "vkDestroyRenderPass");
    LoadDeviceFn(GetDeviceProcAddr, Device, CreateFramebuffer, "vkCreateFramebuffer");
    LoadDeviceFn(GetDeviceProcAddr, Device, DestroyFramebuffer, "vkDestroyFramebuffer");

    LoadDeviceFn(GetDeviceProcAddr, Device, CreateQueryPool, "vkCreateQueryPool");
    LoadDeviceFn(GetDeviceProcAddr, Device, DestroyQueryPool, "vkDestroyQueryPool");
    LoadDeviceFn(GetDeviceProcAddr, Device, GetQueryPoolResults, "vkGetQueryPoolResults");

    LoadDeviceFn(GetDeviceProcAddr, Device, CmdBeginRenderPass, "vkCmdBeginRenderPass");
    LoadDeviceFn(GetDeviceProcAddr, Device, CmdEndRenderPass, "vkCmdEndRenderPass");
    LoadDeviceFn(GetDeviceProcAddr, Device, CmdSetViewport, "vkCmdSetViewport");
    LoadDeviceFn(GetDeviceProcAddr, Device, CmdSetScissor, "vkCmdSetScissor");
    LoadDeviceFn(GetDeviceProcAddr, Device, CmdBindPipeline, "vkCmdBindPipeline");
    LoadDeviceFn(GetDeviceProcAddr, Device, CmdBindDescriptorSets, "vkCmdBindDescriptorSets");
    LoadDeviceFn(GetDeviceProcAddr, Device, CmdPushConstants, "vkCmdPushConstants");
    LoadDeviceFn(GetDeviceProcAddr, Device, CmdBindVertexBuffers, "vkCmdBindVertexBuffers");
    LoadDeviceFn(GetDeviceProcAddr, Device, CmdBindIndexBuffer, "vkCmdBindIndexBuffer");
    LoadDeviceFn(GetDeviceProcAddr, Device, CmdDraw, "vkCmdDraw");
    LoadDeviceFn(GetDeviceProcAddr, Device, CmdDrawIndexed, "vkCmdDrawIndexed");
    LoadDeviceFn(GetDeviceProcAddr, Device, CmdCopyBuffer, "vkCmdCopyBuffer");
    LoadDeviceFn(GetDeviceProcAddr, Device, CmdCopyBufferToImage, "vkCmdCopyBufferToImage");
    LoadDeviceFn(GetDeviceProcAddr, Device, CmdCopyImageToBuffer, "vkCmdCopyImageToBuffer");
    LoadDeviceFn(GetDeviceProcAddr, Device, CmdPipelineBarrier, "vkCmdPipelineBarrier");
    LoadDeviceFn(GetDeviceProcAddr, Device, CmdResetQueryPool, "vkCmdResetQueryPool");
    LoadDeviceFn(GetDeviceProcAddr, Device, CmdWriteTimestamp, "vkCmdWriteTimestamp");

    LoadDeviceFn(GetDeviceProcAddr, Device, CreateSwapchainKHR, "vkCreateSwapchainKHR");
    LoadDeviceFn(GetDeviceProcAddr, Device, DestroySwapchainKHR, "vkDestroySwapchainKHR");
    LoadDeviceFn(GetDeviceProcAddr, Device, GetSwapchainImagesKHR, "vkGetSwapchainImagesKHR");
    LoadDeviceFn(GetDeviceProcAddr, Device, AcquireNextImageKHR, "vkAcquireNextImageKHR");
    LoadDeviceFn(GetDeviceProcAddr, Device, QueuePresentKHR, "vkQueuePresentKHR");

    return DestroyDevice != nullptr && QueueSubmit != nullptr && CreateCommandPool != nullptr;
}

void FVulkanDispatch::Unload() {
    if (LibraryHandle != nullptr) {
        dlclose(LibraryHandle);
    }
    *this = FVulkanDispatch{};
}
