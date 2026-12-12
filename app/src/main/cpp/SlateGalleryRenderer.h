#pragma once

#include "Gallery.h"
#include "Docking.h"
#include "EditorShell.h"
#include "AndroidInput.h"
#include "SlateRenderer.h"

#include <chrono>
#include <array>

/** Phone adapter for Phase 8's platform-independent retained UI. */
class FSlateGalleryRenderer {
public:
    FSlateGalleryRenderer();
    void Draw(const FPlatformWindow& Window, int Fps, FInputDebugOverlay& Overlay, android_app* App);
    void Motion(const GameActivityMotionEvent& Event, const FPlatformWindow& Window);
    void OnDevice(const FDeviceEvent& Event);
    void Cancel() { Application().CancelInput(); }
    void EnableDocking(const std::string& Directory);
    void EnableEditor(const std::string& Directory);
    void Release();
private:
    LSG::Slate::FSlateText Text;
    LSG::Slate::FWidgetGallery Gallery;
    std::unique_ptr<LSG::Slate::FDockingDemo> Docking;
    std::unique_ptr<LSG::Editor::FEditorShell> Editor;
    LSG::Slate::FSlateApplication& Application() { return Editor ? Editor->GetApplication() : Docking ? Docking->GetApplication() : Gallery.GetApplication(); }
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
    unsigned WorkspaceGeneration = 0;
};
