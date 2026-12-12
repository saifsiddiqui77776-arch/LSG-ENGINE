#pragma once

#include "Gallery.h"
#include "AndroidInput.h"
#include "SlateRenderer.h"
#include "UIDesigner.h"

#include <chrono>
#include <array>

/** Phone adapter for Phase 8's platform-independent retained UI. */
class FSlateGalleryRenderer {
public:
    explicit FSlateGalleryRenderer(bool bDesigner = false, const std::string& StoragePath = {}, bool bAcceptance = false);
    void Draw(const FPlatformWindow& Window, int Fps, FInputDebugOverlay& Overlay, android_app* App);
    void Motion(const GameActivityMotionEvent& Event, const FPlatformWindow& Window);
    void OnDevice(const FDeviceEvent& Event);
    void Cancel() {
        GetApplication().CancelInput();
        if (Designer) Designer->GetPreview().GetApplication().CancelInput();
    }
    void Release();
private:
    LSG::Slate::FSlateText Text;
    LSG::Slate::FWidgetGallery Gallery;
    std::unique_ptr<LSG::UIDesigner::FUIDesigner> Designer;
    LSG::Slate::FSlateApplication& GetApplication() { return Designer ? Designer->GetApplication() : Gallery.GetApplication(); }
    LSG::Slate::FDrawList DrawList;
    TUniquePtr<IRHIDevice> Device;
    TUniquePtr<IRHITexture> Target;
    TUniquePtr<IRHISwapchain> Swapchain;
    struct FFrame {
        TUniquePtr<IRHICommandList> Commands;
        TUniquePtr<IRHIFence> Fence;
        std::unique_ptr<LSG::Slate::FSlateRenderer> Renderer;
    };
    std::array<FFrame, 2> Frames;
    std::size_t NextFrame = 0;
    bool bFontsLoaded = false;
    std::chrono::steady_clock::time_point LastFrame = std::chrono::steady_clock::now();
    float Scale = 1, Left = 0, Top = 0;
    int ActivePointer = -1;
    bool bRequestText = false;
    std::weak_ptr<LSG::Slate::SWidget> EditingWidget;
    std::uint64_t FrameNumber = 0;
};
