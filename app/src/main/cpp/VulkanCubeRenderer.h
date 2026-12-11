#pragma once

#include <android/native_window.h>

#include "Containers/LString.h"
#include "CoreTypes.h"
#include "LitCubeScene.h"
#include "LiveShaderReload.h"
#include "RHICommandList.h"
#include "RHIDevice.h"
#include "RHIResources.h"
#include "Templates/SmartPointers.h"

/** Manages the Android Vulkan 1.1 device, swapchain, surface-loss recovery and cube scene. */
class FVulkanCubeApp {
public:
    FVulkanCubeApp() = default;
    ~FVulkanCubeApp() { Shutdown(); }

    FVulkanCubeApp(const FVulkanCubeApp&) = delete;
    FVulkanCubeApp& operator=(const FVulkanCubeApp&) = delete;

    bool OnWindowInitialized(ANativeWindow* Window, const LString& InternalDataPath,
                             bool bEnableValidation, bool bFailInitialization = false);
    void OnWindowTerminated();
    void Shutdown();

    bool CanRender() const { return Device != nullptr && Swapchain != nullptr && bHasSurface; }
    bool RenderFrame(ANativeWindow* Window, float TimeSeconds, int FpsForLog, bool bLogStats);
    const std::string& GetShaderError() const { return LiveShaders.GetError(); }
    uint64 GetShaderRevision() const { return LiveShaders.GetRevision(); }
    void CaptureShaderAcceptance(const LString& Directory);

    uint32 GetLogicalWidth() const { return Swapchain ? Swapchain->GetWidth() : 0; }
    uint32 GetLogicalHeight() const { return Swapchain ? Swapchain->GetHeight() : 0; }
    uint32 GetValidationErrorCount() const {
        return Device ? Device->GetValidationErrorCount() : 0;
    }

private:
    bool InitializeDeviceAndScene(ANativeWindow* Window, const LString& InternalDataPath,
                                  bool bEnableValidation);

    TUniquePtr<IRHIDevice> Device;
    TUniquePtr<IRHISwapchain> Swapchain;
    TUniquePtr<IRHICommandList> CommandLists[FLitCubeRenderer::MaxFramesInFlight];
    FLitCubeRenderer CubeRenderer;
    FLiveShaderReload LiveShaders;
    LString PipelineCachePath;
    bool bHasSurface = false;
    bool bSlotSubmitted[FLitCubeRenderer::MaxFramesInFlight] = {};
    double LastGpuTimeMs = 0.0;
};
