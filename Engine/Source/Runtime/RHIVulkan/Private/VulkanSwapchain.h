#pragma once

#include "Containers/Array.h"
#include "RHIResources.h"
#include "Templates/SmartPointers.h"
#include "VulkanLoader.h"

#if defined(__ANDROID__)
#include <android/native_window.h>
struct FNativeWindowRelease {
    void operator()(ANativeWindow* Window) const { ANativeWindow_release(Window); }
};
#endif

class FVulkanDevice;
class FVulkanTexture;

class FVulkanSwapchain final : public IRHISwapchain {
public:
    static constexpr uint32 MaxFramesInFlight = 2;

    FVulkanSwapchain(FVulkanDevice& InDevice, const FRHISwapchainDesc& InDesc);
    ~FVulkanSwapchain() override;

    bool Initialize();
    void Shutdown();

    ERHISwapchainStatus AcquireNextImage(uint32& OutImageIndex) override;
    ERHISwapchainStatus Present(uint32 ImageIndex) override;
    bool Resize(uint32 Width, uint32 Height) override;
    bool RecoverSurface(void* NativeWindowHandle, uint32 Width, uint32 Height) override;

    uint32 GetWidth() const override { return LogicalWidth; }
    uint32 GetHeight() const override { return LogicalHeight; }
    uint32 GetPixelWidth() const override { return PixelWidth; }
    uint32 GetPixelHeight() const override { return PixelHeight; }
    EPixelFormat GetFormat() const override { return ColorFormat; }
    ERHISurfaceTransform GetPreTransform() const override { return PreTransform; }
    uint32 GetImageCount() const override { return static_cast<uint32>(Images.Num()); }
    IRHITexture* GetImage(uint32 Index) const override;
    uint32 GetCurrentFrameIndex() const override { return CurrentFrame; }

    VkSemaphore GetCurrentImageAvailableSemaphore() const {
        return ImageAvailableSemaphores[CurrentFrame];
    }
    VkSemaphore GetRenderFinishedSemaphore(uint32 ImageIndex) const {
        return ImageIndex < static_cast<uint32>(RenderFinishedSemaphores.Num())
                   ? RenderFinishedSemaphores[static_cast<int32>(ImageIndex)]
                   : VK_NULL_HANDLE;
    }
    VkFence GetCurrentInFlightFence() const { return InFlightFences[CurrentFrame]; }
    VkSwapchainKHR GetHandle() const { return Swapchain; }

private:
    bool CreateSurface();
    void DestroySurface();
    bool CreateSwapchainObjects();
    void DestroySwapchainObjects();
    bool CreateSyncObjects();
    void DestroySyncObjects();

    FVulkanDevice& Device;
    FRHISwapchainDesc Desc;
    VkSurfaceKHR Surface = VK_NULL_HANDLE;
    VkSwapchainKHR Swapchain = VK_NULL_HANDLE;
#if defined(__ANDROID__)
    TUniquePtr<ANativeWindow, FNativeWindowRelease> RetainedWindow;
#endif

    uint32 LogicalWidth = 0;
    uint32 LogicalHeight = 0;
    uint32 PixelWidth = 0;
    uint32 PixelHeight = 0;
    EPixelFormat ColorFormat = EPixelFormat::R8G8B8A8_SRGB;
    VkFormat VkColorFormat = VK_FORMAT_R8G8B8A8_SRGB;
    ERHISurfaceTransform PreTransform = ERHISurfaceTransform::Identity;

    TArray<TUniquePtr<FVulkanTexture>> Images;
    TArray<VkSemaphore> RenderFinishedSemaphores;
    TArray<VkFence> ImagesInFlight;
    VkSemaphore ImageAvailableSemaphores[MaxFramesInFlight] = {};
    VkFence InFlightFences[MaxFramesInFlight] = {};
    uint32 CurrentFrame = 0;
};
