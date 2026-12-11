#include "VulkanCubeRenderer.h"

#include <algorithm>

#include "Files/PlatformFile.h"
#include "Logging.h"
#include "VulkanRHI.h"
#include "ShaderAcceptance.h"

bool FVulkanCubeApp::InitializeDeviceAndScene(ANativeWindow* Window,
                                              const LString& InternalDataPath,
                                              bool bEnableValidation) {
    Shutdown();
    if (Window == nullptr || !IsVulkan11Available()) {
        return false;
    }

    if (!InternalDataPath.IsEmpty()) {
        PipelineCachePath = FPlatformFile::CombinePaths(InternalDataPath, "lsg_vulkan_pipeline.cache");
    } else {
        PipelineCachePath.Reset();
    }

    FVulkanRHICreateInfo Info;
    Info.AppName = "LSG ENGINE";
    Info.bEnableValidation = bEnableValidation;
    Info.bRequireSurfaceSupport = true;
    Info.PipelineCachePath = PipelineCachePath;

    Device = CreateVulkanRHIDevice(Info);
    if (!Device) {
        return false;
    }

    const uint32 W = static_cast<uint32>(std::max(1, ANativeWindow_getWidth(Window)));
    const uint32 H = static_cast<uint32>(std::max(1, ANativeWindow_getHeight(Window)));
    FRHISwapchainDesc SwapDesc;
    SwapDesc.NativeWindowHandle = Window;
    SwapDesc.Width = W;
    SwapDesc.Height = H;
    SwapDesc.bVSync = true;
    SwapDesc.PreferredImageCount = 3;

    Swapchain = Device->CreateSwapchain(SwapDesc);
    if (!Swapchain) {
        Shutdown();
        return false;
    }

    for (uint32 I = 0; I < FLitCubeRenderer::MaxFramesInFlight; ++I) {
        CommandLists[I] = Device->CreateCommandList(EQueueType::Graphics);
        if (!CommandLists[I]) {
            Shutdown();
            return false;
        }
    }

    if (!CubeRenderer.Initialize(*Device, Swapchain->GetFormat(), Device->GetCapabilities().PreferredDepthFormat)) {
        Shutdown();
        return false;
    }

    if (!PipelineCachePath.IsEmpty()) {
        Device->SavePipelineCache(PipelineCachePath);
    }
#if !defined(NDEBUG)
    LiveShaders.Initialize(FPlatformFile::CombinePaths(InternalDataPath, "shaders"));
#endif

    bHasSurface = true;
    LOG(LogRHI, Display,
        "Vulkan cube renderer initialized (%ux%u, pixel=%ux%u, ASTC=%d, validation=%d)",
        Swapchain->GetWidth(), Swapchain->GetHeight(), Swapchain->GetPixelWidth(),
        Swapchain->GetPixelHeight(), CubeRenderer.UsesASTCTexture() ? 1 : 0,
        Device->GetCapabilities().bValidationEnabled ? 1 : 0);
    return true;
}

bool FVulkanCubeApp::OnWindowInitialized(ANativeWindow* Window, const LString& InternalDataPath,
                                         bool bEnableValidation, bool bFailInitialization) {
    if (Window == nullptr) {
        return false;
    }
    if (Device != nullptr && Swapchain != nullptr && !Device->IsDeviceLost()) {
        const uint32 W = static_cast<uint32>(std::max(1, ANativeWindow_getWidth(Window)));
        const uint32 H = static_cast<uint32>(std::max(1, ANativeWindow_getHeight(Window)));
        if (Swapchain->RecoverSurface(Window, W, H)) {
            bHasSurface = true;
            LOG(LogRHI, Display, "Vulkan surface recovered (%ux%u, preTransform=%d)",
                Swapchain->GetWidth(), Swapchain->GetHeight(),
                static_cast<int>(Swapchain->GetPreTransform()));
            return true;
        }
        LOG(LogRHI, Warning, "Vulkan surface recovery failed; recreating device");
    }
    const bool bReady = InitializeDeviceAndScene(Window, InternalDataPath, bEnableValidation);
#if !defined(NDEBUG)
    if (bReady && bFailInitialization) {
        LOG(LogRHI, Display, "Acceptance: injected Vulkan initialization failure after real scene creation");
        Shutdown();
        return false;
    }
#else
    (void)bFailInitialization;
#endif
    return bReady;
}

void FVulkanCubeApp::CaptureShaderAcceptance(const LString& Directory) {
    if (Device && CubeRenderer.IsInitialized()) {
        const LString Name = LString::Printf("Vulkan-%llu.rgba", static_cast<unsigned long long>(GetShaderRevision()));
        WriteShaderAcceptanceImage(*Device, CubeRenderer, FPlatformFile::CombinePaths(Directory, Name));
    }
}

void FVulkanCubeApp::OnWindowTerminated() {
    bHasSurface = false;
    if (Device != nullptr) {
        if (!PipelineCachePath.IsEmpty()) {
            Device->SavePipelineCache(PipelineCachePath);
        }
        if (Swapchain != nullptr) {
            Swapchain->RecoverSurface(nullptr, 0, 0);
        }
    }
}

void FVulkanCubeApp::Shutdown() {
    bHasSurface = false;
    if (Device != nullptr) {
        Device->WaitIdle();
        if (!PipelineCachePath.IsEmpty()) {
            Device->SavePipelineCache(PipelineCachePath);
        }
    }
    CubeRenderer.Shutdown();
    for (uint32 I = 0; I < FLitCubeRenderer::MaxFramesInFlight; ++I) {
        CommandLists[I].reset();
        bSlotSubmitted[I] = false;
    }
    Swapchain.reset();
    Device.reset();
}

bool FVulkanCubeApp::RenderFrame(ANativeWindow* Window, float TimeSeconds, int FpsForLog,
                                 bool bLogStats) {
    if (!CanRender() || Window == nullptr || Device->IsDeviceLost()) {
        return false;
    }
    LiveShaders.Tick(*Device, CubeRenderer, TimeSeconds);

    uint32 ImageIndex = 0;
    ERHISwapchainStatus AcquireStatus = Swapchain->AcquireNextImage(ImageIndex);
    if (AcquireStatus == ERHISwapchainStatus::OutOfDate) {
        const uint32 W = static_cast<uint32>(std::max(1, ANativeWindow_getWidth(Window)));
        const uint32 H = static_cast<uint32>(std::max(1, ANativeWindow_getHeight(Window)));
        if (!Swapchain->Resize(W, H)) {
            return false;
        }
        AcquireStatus = Swapchain->AcquireNextImage(ImageIndex);
    } else if (AcquireStatus == ERHISwapchainStatus::SurfaceLost) {
        const uint32 W = static_cast<uint32>(std::max(1, ANativeWindow_getWidth(Window)));
        const uint32 H = static_cast<uint32>(std::max(1, ANativeWindow_getHeight(Window)));
        if (!Swapchain->RecoverSurface(Window, W, H)) {
            return false;
        }
        AcquireStatus = Swapchain->AcquireNextImage(ImageIndex);
    }

    if (AcquireStatus != ERHISwapchainStatus::Ok &&
        AcquireStatus != ERHISwapchainStatus::Suboptimal) {
        return false;
    }

    const uint32 FrameSlot = Swapchain->GetCurrentFrameIndex() % FLitCubeRenderer::MaxFramesInFlight;
    // Acquire waited for this slot. Resolve its previous queries before recording a reset.
    if (bLogStats && bSlotSubmitted[FrameSlot] && Device->GetCapabilities().bSupportsTimestamps) {
        TArray<uint64> Ticks;
        if (Device->ResolveTimestamps(FrameSlot * 2, 2, Ticks)) {
            const uint32 Bits = Device->GetCapabilities().TimestampValidBits;
            const uint64 Mask = Bits >= 64 ? UINT64_MAX : ((uint64{1} << Bits) - 1);
            LastGpuTimeMs = static_cast<double>((Ticks[1] - Ticks[0]) & Mask) *
                            Device->GetCapabilities().TimestampPeriodNs * 1e-6;
        }
    }
    IRHICommandList* Cmd = CommandLists[FrameSlot].get();
    if (Cmd == nullptr || !Cmd->Begin()) {
        return false;
    }

    const bool bRendered = CubeRenderer.RenderFrame(
        *Device, *Cmd, Swapchain->GetImage(ImageIndex), EResourceState::Undefined,
        EResourceState::Present, Swapchain->GetWidth(), Swapchain->GetHeight(),
        Swapchain->GetPixelWidth(), Swapchain->GetPixelHeight(), Swapchain->GetPreTransform(),
        TimeSeconds, FrameSlot, true);
    if (!bRendered || !Cmd->End()) {
        return false;
    }

    if (!Device->SubmitToSwapchain(Cmd, Swapchain.get(), ImageIndex)) {
        return false;
    }
    bSlotSubmitted[FrameSlot] = true;

    const ERHISwapchainStatus PresentStatus = Swapchain->Present(ImageIndex);
    if (PresentStatus == ERHISwapchainStatus::OutOfDate ||
        PresentStatus == ERHISwapchainStatus::Suboptimal ||
        (PresentStatus == ERHISwapchainStatus::Ok && AcquireStatus == ERHISwapchainStatus::Suboptimal)) {
        const uint32 W = static_cast<uint32>(std::max(1, ANativeWindow_getWidth(Window)));
        const uint32 H = static_cast<uint32>(std::max(1, ANativeWindow_getHeight(Window)));
        if (!Swapchain->Resize(W, H)) return false;
    } else if (PresentStatus == ERHISwapchainStatus::SurfaceLost) {
        const uint32 W = static_cast<uint32>(std::max(1, ANativeWindow_getWidth(Window)));
        const uint32 H = static_cast<uint32>(std::max(1, ANativeWindow_getHeight(Window)));
        if (!Swapchain->RecoverSurface(Window, W, H)) return false;
    } else if (PresentStatus == ERHISwapchainStatus::Error) {
        return false;
    }

    if (bLogStats) {
        LOG(LogRHI, Display,
            "Vulkan FPS: %d (%ux%u, preRot=%d, gpu=%.3f ms, validationErrors=%u, cache=%llu B)",
            FpsForLog, Swapchain->GetWidth(), Swapchain->GetHeight(),
            static_cast<int>(Swapchain->GetPreTransform()), LastGpuTimeMs,
            Device->GetValidationErrorCount(),
            static_cast<unsigned long long>(Device->GetPipelineCacheSize()));
    }

    return true;
}
