#include "VulkanSwapchain.h"

#include <algorithm>

#include "LitCubeScene.h"
#include "Logging.h"
#include "VulkanDevice.h"
#include "VulkanResources.h"

#if defined(__ANDROID__)
#include <android/native_window.h>
#endif

namespace {

ERHISurfaceTransform MapSurfaceTransform(VkSurfaceTransformFlagBitsKHR Flag) {
    if (Flag == VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR) {
        return ERHISurfaceTransform::Rotate90;
    }
    if (Flag == VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR) {
        return ERHISurfaceTransform::Rotate180;
    }
    if (Flag == VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR) {
        return ERHISurfaceTransform::Rotate270;
    }
    return ERHISurfaceTransform::Identity;
}

VkSurfaceTransformFlagBitsKHR ChoosePreTransform(const VkSurfaceCapabilitiesKHR& Caps) {
    const VkSurfaceTransformFlagBitsKHR Current = Caps.currentTransform;
    if ((Caps.supportedTransforms & Current) != 0 &&
        (Current == VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR ||
         Current == VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR ||
         Current == VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR ||
         Current == VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR)) {
        return Current;
    }
    return VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
}

VkCompositeAlphaFlagBitsKHR ChooseCompositeAlpha(VkCompositeAlphaFlagsKHR Supported) {
    if ((Supported & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR) != 0) {
        return VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
    }
    if ((Supported & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) != 0) {
        return VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    }
    if ((Supported & VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR) != 0)
        return VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR;
    return VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR;
}

ERHISwapchainStatus MapResult(VkResult Result) {
    switch (Result) {
        case VK_SUCCESS:
            return ERHISwapchainStatus::Ok;
        case VK_SUBOPTIMAL_KHR:
            return ERHISwapchainStatus::Suboptimal;
        case VK_ERROR_OUT_OF_DATE_KHR:
            return ERHISwapchainStatus::OutOfDate;
        case VK_ERROR_SURFACE_LOST_KHR:
            return ERHISwapchainStatus::SurfaceLost;
        default:
            return ERHISwapchainStatus::Error;
    }
}

}  // namespace

FVulkanSwapchain::FVulkanSwapchain(FVulkanDevice& InDevice, const FRHISwapchainDesc& InDesc)
    : Device(InDevice), Desc(InDesc) {}

FVulkanSwapchain::~FVulkanSwapchain() { Shutdown(); }

bool FVulkanSwapchain::Initialize() {
    if (!CreateSyncObjects()) {
        return false;
    }
    if (!CreateSurface()) {
        Shutdown();
        return false;
    }
    if (!CreateSwapchainObjects()) {
        Shutdown();
        return false;
    }
    return true;
}

void FVulkanSwapchain::Shutdown() {
    Device.WaitIdle();
    DestroySwapchainObjects();
    DestroySurface();
    DestroySyncObjects();
}

bool FVulkanSwapchain::CreateSurface() {
    DestroySurface();
#if defined(__ANDROID__)
    if (Desc.NativeWindowHandle == nullptr || Device.GetVk().CreateAndroidSurfaceKHR == nullptr) {
        return false;
    }
    VkAndroidSurfaceCreateInfoKHR Info{};
    Info.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
    Info.window = static_cast<ANativeWindow*>(Desc.NativeWindowHandle);
    ANativeWindow_acquire(Info.window);
    RetainedWindow.reset(Info.window);
    const VkResult Res = Device.GetVk().CreateAndroidSurfaceKHR(Device.GetInstance(), &Info,
                                                                nullptr, &Surface);
#elif defined(LSG_VULKAN_XCB)
    if (Desc.NativeWindowHandle == nullptr || Device.GetVk().CreateXcbSurfaceKHR == nullptr)
        return false;
    const auto& Window = *static_cast<const FVulkanXcbWindow*>(Desc.NativeWindowHandle);
    if (Window.Connection == nullptr || Window.Window == 0) return false;
    VkXcbSurfaceCreateInfoKHR Info{};
    Info.sType = VK_STRUCTURE_TYPE_XCB_SURFACE_CREATE_INFO_KHR;
    Info.connection = static_cast<xcb_connection_t*>(Window.Connection);
    Info.window = Window.Window;
    const VkResult Res = Device.GetVk().CreateXcbSurfaceKHR(Device.GetInstance(), &Info, nullptr, &Surface);
#else
    return false;
#endif
#if defined(__ANDROID__) || defined(LSG_VULKAN_XCB)
    if (Res != VK_SUCCESS) {
        LOG(LogRHI, Error, "Vulkan surface creation failed: %d", static_cast<int>(Res));
#if defined(__ANDROID__)
        RetainedWindow.reset();
#endif
        return false;
    }
    VkBool32 bSupported = VK_FALSE;
    if (Device.GetVk().GetPhysicalDeviceSurfaceSupportKHR != nullptr) {
        Device.GetVk().GetPhysicalDeviceSurfaceSupportKHR(
            Device.GetPhysicalDevice(), Device.GetGraphicsQueueFamily(), Surface, &bSupported);
    }
    if (bSupported == VK_FALSE) {
        LOG(LogRHI, Error, "Selected graphics queue does not support the surface");
        DestroySurface();
        return false;
    }
    return true;
#endif
}

void FVulkanSwapchain::DestroySurface() {
    if (Surface != VK_NULL_HANDLE && Device.GetVk().DestroySurfaceKHR != nullptr) {
        Device.GetVk().DestroySurfaceKHR(Device.GetInstance(), Surface, nullptr);
        Surface = VK_NULL_HANDLE;
    }
#if defined(__ANDROID__)
    RetainedWindow.reset();
#endif
}

bool FVulkanSwapchain::CreateSwapchainObjects() {
    if (Surface == VK_NULL_HANDLE || Device.GetVk().CreateSwapchainKHR == nullptr) {
        return false;
    }
    const auto& Vk = Device.GetVk();

    VkSurfaceCapabilitiesKHR Caps{};
    if (Vk.GetPhysicalDeviceSurfaceCapabilitiesKHR(Device.GetPhysicalDevice(), Surface, &Caps) !=
        VK_SUCCESS) {
        return false;
    }

    uint32 FormatCount = 0;
    Vk.GetPhysicalDeviceSurfaceFormatsKHR(Device.GetPhysicalDevice(), Surface, &FormatCount,
                                          nullptr);
    if (FormatCount == 0) {
        return false;
    }
    TArray<VkSurfaceFormatKHR> Formats;
    Formats.SetNum(static_cast<int32>(FormatCount));
    Vk.GetPhysicalDeviceSurfaceFormatsKHR(Device.GetPhysicalDevice(), Surface, &FormatCount,
                                          Formats.GetData());

    VkSurfaceFormatKHR ChosenFormat = Formats[0];
    if (FormatCount == 1 && ChosenFormat.format == VK_FORMAT_UNDEFINED)
        ChosenFormat.format = VK_FORMAT_R8G8B8A8_SRGB;
    for (int32 I = 0; I < Formats.Num(); ++I) {
        if (Formats[I].format == VK_FORMAT_R8G8B8A8_SRGB &&
            Formats[I].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            ChosenFormat = Formats[I];
            break;
        }
        if (Formats[I].format == VK_FORMAT_B8G8R8A8_SRGB &&
            Formats[I].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            ChosenFormat = Formats[I];
        }
    }
    VkColorFormat = ChosenFormat.format;
    ColorFormat = FVulkanDevice::FromVkFormat(VkColorFormat);
    if (ColorFormat == EPixelFormat::Unknown ||
        (Caps.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) == 0) return false;

    uint32 ModeCount = 0;
    Vk.GetPhysicalDeviceSurfacePresentModesKHR(Device.GetPhysicalDevice(), Surface, &ModeCount,
                                               nullptr);
    TArray<VkPresentModeKHR> Modes;
    Modes.SetNum(static_cast<int32>(ModeCount));
    if (ModeCount > 0) {
        Vk.GetPhysicalDeviceSurfacePresentModesKHR(Device.GetPhysicalDevice(), Surface, &ModeCount,
                                                   Modes.GetData());
    }
    VkPresentModeKHR PresentMode = VK_PRESENT_MODE_FIFO_KHR;
    if (!Desc.bVSync) {
        for (int32 I = 0; I < Modes.Num(); ++I) {
            if (Modes[I] == VK_PRESENT_MODE_MAILBOX_KHR ||
                Modes[I] == VK_PRESENT_MODE_IMMEDIATE_KHR) {
                PresentMode = Modes[I];
                break;
            }
        }
    }

    const VkSurfaceTransformFlagBitsKHR TransformFlag = ChoosePreTransform(Caps);
    PreTransform = MapSurfaceTransform(TransformFlag);

    if (Caps.currentExtent.width != UINT32_MAX && Caps.currentExtent.height != UINT32_MAX) {
        LogicalWidth = Caps.currentExtent.width;
        LogicalHeight = Caps.currentExtent.height;
    } else {
        LogicalWidth =
            std::clamp(Desc.Width, Caps.minImageExtent.width, Caps.maxImageExtent.width);
        LogicalHeight =
            std::clamp(Desc.Height, Caps.minImageExtent.height, Caps.maxImageExtent.height);
    }

    ComputeRotatedSwapchainExtent(LogicalWidth, LogicalHeight, PreTransform, PixelWidth,
                                  PixelHeight);
    PixelWidth = std::clamp(PixelWidth, Caps.minImageExtent.width, Caps.maxImageExtent.width);
    PixelHeight = std::clamp(PixelHeight, Caps.minImageExtent.height, Caps.maxImageExtent.height);
    if (PixelWidth == 0 || PixelHeight == 0) {
        return false;
    }

    uint32 ImageCount = std::max(Desc.PreferredImageCount, Caps.minImageCount);
    if (Caps.maxImageCount > 0 && ImageCount > Caps.maxImageCount) {
        ImageCount = Caps.maxImageCount;
    }

    VkSwapchainCreateInfoKHR CreateInfo{};
    CreateInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    CreateInfo.surface = Surface;
    CreateInfo.minImageCount = ImageCount;
    CreateInfo.imageFormat = ChosenFormat.format;
    CreateInfo.imageColorSpace = ChosenFormat.colorSpace;
    CreateInfo.imageExtent = {PixelWidth, PixelHeight};
    CreateInfo.imageArrayLayers = 1;
    CreateInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    CreateInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    CreateInfo.preTransform = TransformFlag;
    CreateInfo.compositeAlpha = ChooseCompositeAlpha(Caps.supportedCompositeAlpha);
    CreateInfo.presentMode = PresentMode;
    CreateInfo.clipped = VK_TRUE;
    CreateInfo.oldSwapchain = VK_NULL_HANDLE;

    VkSwapchainKHR NewSwapchain = VK_NULL_HANDLE;
    const VkResult Res = Vk.CreateSwapchainKHR(Device.GetDevice(), &CreateInfo, nullptr, &NewSwapchain);
    if (Res != VK_SUCCESS) {
        LOG(LogRHI, Error, "vkCreateSwapchainKHR failed: %d", static_cast<int>(Res));
        return false;
    }
    Swapchain = NewSwapchain;

    uint32 ActualCount = 0;
    Vk.GetSwapchainImagesKHR(Device.GetDevice(), Swapchain, &ActualCount, nullptr);
    TArray<VkImage> RawImages;
    RawImages.SetNum(static_cast<int32>(ActualCount));
    Vk.GetSwapchainImagesKHR(Device.GetDevice(), Swapchain, &ActualCount, RawImages.GetData());

    Images.Empty();
    ImagesInFlight.SetNum(static_cast<int32>(ActualCount));
    for (int32 I = 0; I < ImagesInFlight.Num(); ++I) {
        ImagesInFlight[I] = VK_NULL_HANDLE;
    }

    for (uint32 I = 0; I < ActualCount; ++I) {
        VkImageViewCreateInfo ViewInfo{};
        ViewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        ViewInfo.image = RawImages[static_cast<int32>(I)];
        ViewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        ViewInfo.format = VkColorFormat;
        ViewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        ViewInfo.subresourceRange.baseMipLevel = 0;
        ViewInfo.subresourceRange.levelCount = 1;
        ViewInfo.subresourceRange.baseArrayLayer = 0;
        ViewInfo.subresourceRange.layerCount = 1;

        VkImageView View = VK_NULL_HANDLE;
        if (Vk.CreateImageView(Device.GetDevice(), &ViewInfo, nullptr, &View) != VK_SUCCESS) {
            DestroySwapchainObjects();
            return false;
        }

        FTextureDesc ImgDesc;
        ImgDesc.Width = PixelWidth;
        ImgDesc.Height = PixelHeight;
        ImgDesc.MipLevels = 1;
        ImgDesc.Format = ColorFormat;
        ImgDesc.Usage = ETextureUsage::ColorAttachment;
        ImgDesc.DebugName = "SwapchainImage";
        Images.Add(MakeUnique<FVulkanTexture>(Device, ImgDesc, RawImages[static_cast<int32>(I)], View));
    }

    // One render-finished semaphore per swapchain image avoids reuse hazards during presentation.
    for (int32 I = 0; I < RenderFinishedSemaphores.Num(); ++I) {
        if (RenderFinishedSemaphores[I] != VK_NULL_HANDLE) {
            Vk.DestroySemaphore(Device.GetDevice(), RenderFinishedSemaphores[I], nullptr);
        }
    }
    RenderFinishedSemaphores.SetNum(static_cast<int32>(ActualCount));
    for (uint32 I = 0; I < ActualCount; ++I) {
        VkSemaphoreCreateInfo SemInfo{};
        SemInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        if (Vk.CreateSemaphore(Device.GetDevice(), &SemInfo, nullptr,
                               &RenderFinishedSemaphores[static_cast<int32>(I)]) != VK_SUCCESS) {
            DestroySwapchainObjects();
            return false;
        }
    }

    LOG(LogRHI, Display, "Vulkan swapchain ready: logical=%ux%u pixel=%ux%u images=%u preTransform=%d",
        LogicalWidth, LogicalHeight, PixelWidth, PixelHeight, ActualCount,
        static_cast<int>(PreTransform));
    return true;
}

void FVulkanSwapchain::DestroySwapchainObjects() {
    const auto& Vk = Device.GetVk();
    Images.Empty();
    ImagesInFlight.Empty();
    for (int32 I = 0; I < RenderFinishedSemaphores.Num(); ++I) {
        if (RenderFinishedSemaphores[I] != VK_NULL_HANDLE) {
            Vk.DestroySemaphore(Device.GetDevice(), RenderFinishedSemaphores[I], nullptr);
        }
    }
    RenderFinishedSemaphores.Empty();
    if (Swapchain != VK_NULL_HANDLE) {
        Vk.DestroySwapchainKHR(Device.GetDevice(), Swapchain, nullptr);
        Swapchain = VK_NULL_HANDLE;
    }
}

bool FVulkanSwapchain::CreateSyncObjects() {
    const auto& Vk = Device.GetVk();
    for (uint32 I = 0; I < MaxFramesInFlight; ++I) {
        VkSemaphoreCreateInfo SemInfo{};
        SemInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        if (Vk.CreateSemaphore(Device.GetDevice(), &SemInfo, nullptr,
                               &ImageAvailableSemaphores[I]) != VK_SUCCESS) {
            return false;
        }

        VkFenceCreateInfo FenceInfo{};
        FenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        FenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        if (Vk.CreateFence(Device.GetDevice(), &FenceInfo, nullptr, &InFlightFences[I]) !=
            VK_SUCCESS) {
            return false;
        }
    }
    return true;
}

void FVulkanSwapchain::DestroySyncObjects() {
    const auto& Vk = Device.GetVk();
    for (uint32 I = 0; I < MaxFramesInFlight; ++I) {
        if (ImageAvailableSemaphores[I] != VK_NULL_HANDLE) {
            Vk.DestroySemaphore(Device.GetDevice(), ImageAvailableSemaphores[I], nullptr);
            ImageAvailableSemaphores[I] = VK_NULL_HANDLE;
        }
        if (InFlightFences[I] != VK_NULL_HANDLE) {
            Vk.DestroyFence(Device.GetDevice(), InFlightFences[I], nullptr);
            InFlightFences[I] = VK_NULL_HANDLE;
        }
    }
}

ERHISwapchainStatus FVulkanSwapchain::AcquireNextImage(uint32& OutImageIndex) {
    if (Swapchain == VK_NULL_HANDLE) {
        return ERHISwapchainStatus::SurfaceLost;
    }
    const auto& Vk = Device.GetVk();
    const VkResult Wait = Vk.WaitForFences(Device.GetDevice(), 1, &InFlightFences[CurrentFrame],
                                          VK_TRUE, UINT64_MAX);
    if (Wait != VK_SUCCESS) {
        if (Wait == VK_ERROR_DEVICE_LOST) Device.MarkDeviceLost();
        return ERHISwapchainStatus::Error;
    }

    const VkResult Res = Vk.AcquireNextImageKHR(
        Device.GetDevice(), Swapchain, UINT64_MAX, ImageAvailableSemaphores[CurrentFrame],
        VK_NULL_HANDLE, &OutImageIndex);
    if (Res == VK_ERROR_SURFACE_LOST_KHR) {
        return ERHISwapchainStatus::SurfaceLost;
    }
    if (Res == VK_ERROR_OUT_OF_DATE_KHR) {
        return ERHISwapchainStatus::OutOfDate;
    }
    if (Res == VK_ERROR_DEVICE_LOST) {
        Device.MarkDeviceLost();
        return ERHISwapchainStatus::Error;
    }
    if (Res != VK_SUCCESS && Res != VK_SUBOPTIMAL_KHR) {
        return MapResult(Res);
    }

    if (OutImageIndex < static_cast<uint32>(ImagesInFlight.Num()) &&
        ImagesInFlight[static_cast<int32>(OutImageIndex)] != VK_NULL_HANDLE) {
        const VkResult ImageWait = Vk.WaitForFences(
            Device.GetDevice(), 1, &ImagesInFlight[static_cast<int32>(OutImageIndex)], VK_TRUE, UINT64_MAX);
        if (ImageWait != VK_SUCCESS) {
            if (ImageWait == VK_ERROR_DEVICE_LOST) Device.MarkDeviceLost();
            return ERHISwapchainStatus::Error;
        }
    }
    if (OutImageIndex < static_cast<uint32>(ImagesInFlight.Num())) {
        ImagesInFlight[static_cast<int32>(OutImageIndex)] = InFlightFences[CurrentFrame];
    }

    return Res == VK_SUBOPTIMAL_KHR ? ERHISwapchainStatus::Suboptimal : ERHISwapchainStatus::Ok;
}

ERHISwapchainStatus FVulkanSwapchain::Present(uint32 ImageIndex) {
    if (Swapchain == VK_NULL_HANDLE || ImageIndex >= static_cast<uint32>(Images.Num())) {
        return ERHISwapchainStatus::SurfaceLost;
    }
    VkSemaphore WaitSem = GetRenderFinishedSemaphore(ImageIndex);
    VkPresentInfoKHR PresentInfo{};
    PresentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    PresentInfo.waitSemaphoreCount = 1;
    PresentInfo.pWaitSemaphores = &WaitSem;
    PresentInfo.swapchainCount = 1;
    PresentInfo.pSwapchains = &Swapchain;
    PresentInfo.pImageIndices = &ImageIndex;

    const VkResult Res = Device.GetVk().QueuePresentKHR(Device.GetGraphicsQueue(), &PresentInfo);
    CurrentFrame = (CurrentFrame + 1) % MaxFramesInFlight;
    if (Res == VK_ERROR_DEVICE_LOST) {
        Device.MarkDeviceLost();
    }
    return MapResult(Res);
}

bool FVulkanSwapchain::Resize(uint32 Width, uint32 Height) {
    Desc.Width = Width;
    Desc.Height = Height;
    if (Surface == VK_NULL_HANDLE) {
        return false;
    }
    Device.WaitIdle();
    DestroySwapchainObjects();
    DestroySyncObjects();
    CurrentFrame = 0;
    return CreateSyncObjects() && CreateSwapchainObjects();
}

bool FVulkanSwapchain::RecoverSurface(void* NativeWindowHandle, uint32 Width, uint32 Height) {
    Desc.NativeWindowHandle = NativeWindowHandle;
    Desc.Width = Width;
    Desc.Height = Height;
    Device.WaitIdle();
    DestroySwapchainObjects();
    DestroySurface();
    DestroySyncObjects();
    CurrentFrame = 0;
    if (NativeWindowHandle == nullptr) {
        return true;
    }
    if (!CreateSurface()) {
        return false;
    }
    return CreateSyncObjects() && CreateSwapchainObjects();
}

IRHITexture* FVulkanSwapchain::GetImage(uint32 Index) const {
    if (Index >= static_cast<uint32>(Images.Num())) {
        return nullptr;
    }
    return Images[static_cast<int32>(Index)].get();
}
