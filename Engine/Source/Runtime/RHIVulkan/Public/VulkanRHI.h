#pragma once

#include "Containers/LString.h"
#include "CoreTypes.h"
#include "RHIDevice.h"
#include "Templates/SmartPointers.h"

/** Configuration for creating the Vulkan 1.1 RHI device. */
struct FVulkanRHICreateInfo {
    LString AppName = "LSG ENGINE";
    bool bEnableValidation = false;
    bool bRequireSurfaceSupport = false;
    LString PipelineCachePath;
};

#if defined(LSG_VULKAN_XCB)
/** Linux host native window descriptor passed through FRHISwapchainDesc. */
struct FVulkanXcbWindow {
    void* Connection = nullptr;
    uint32 Window = 0;
};
#endif

/** Probes whether a Vulkan 1.1+ loader and at least one physical device are present. */
bool IsVulkan11Available();

/** Creates a Vulkan 1.1 IRHIDevice with VMA, pipeline cache, timestamps and debug markers. */
TUniquePtr<IRHIDevice> CreateVulkanRHIDevice(const FVulkanRHICreateInfo& CreateInfo);
