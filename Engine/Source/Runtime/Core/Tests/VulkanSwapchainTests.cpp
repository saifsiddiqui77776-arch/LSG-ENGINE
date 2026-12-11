#include <gtest/gtest.h>

#include <xcb/xcb.h>

#include "LitCubeScene.h"
#include "VulkanRHI.h"

namespace {

struct FXcbDisconnect {
    void operator()(xcb_connection_t* Connection) const { xcb_disconnect(Connection); }
};

struct FTestWindow {
    TUniquePtr<xcb_connection_t, FXcbDisconnect> Connection;
    FVulkanXcbWindow Native;
    ~FTestWindow() {
        if (Connection && Native.Window != 0) {
            xcb_destroy_window(Connection.get(), Native.Window);
            xcb_flush(Connection.get());
        }
    }
    bool Open(uint32 Width, uint32 Height) {
        Connection.reset(xcb_connect(nullptr, nullptr));
        if (!Connection || xcb_connection_has_error(Connection.get())) return false;
        const xcb_setup_t* Setup = xcb_get_setup(Connection.get());
        const auto* Screen = xcb_setup_roots_iterator(Setup).data;
        Native = {Connection.get(), xcb_generate_id(Connection.get())};
        xcb_create_window(Connection.get(), XCB_COPY_FROM_PARENT, Native.Window, Screen->root,
            0, 0, static_cast<uint16>(Width), static_cast<uint16>(Height), 0,
            XCB_WINDOW_CLASS_INPUT_OUTPUT, Screen->root_visual, 0, nullptr);
        xcb_map_window(Connection.get(), Native.Window);
        return xcb_flush(Connection.get()) > 0;
    }
};

}  // namespace

TEST(VulkanSwapchainTests, PresentsResizesAndRecoversAfterTwentySurfaceLossCycles) {
    FTestWindow Window;
    ASSERT_TRUE(Window.Open(160, 120));
    FVulkanRHICreateInfo Info;
    Info.bEnableValidation = true;
    Info.bRequireSurfaceSupport = true;
    auto Device = CreateVulkanRHIDevice(Info);
    ASSERT_NE(Device, nullptr);
    auto Swapchain = Device->CreateSwapchain({&Window.Native, 160, 120, true, 3});
    ASSERT_NE(Swapchain, nullptr);
    FLitCubeRenderer Renderer;
    ASSERT_TRUE(Renderer.Initialize(*Device, Swapchain->GetFormat()));
    TUniquePtr<IRHICommandList> Commands[2];
    Commands[0] = Device->CreateCommandList();
    Commands[1] = Device->CreateCommandList();
    ASSERT_NE(Commands[0], nullptr);
    ASSERT_NE(Commands[1], nullptr);
    for (uint32 Cycle = 0; Cycle < 20; ++Cycle) {
        for (uint32 Frame = 0; Frame < 4; ++Frame) {
            uint32 Image = 0;
            const auto Acquire = Swapchain->AcquireNextImage(Image);
            ASSERT_TRUE(Acquire == ERHISwapchainStatus::Ok || Acquire == ERHISwapchainStatus::Suboptimal);
            const uint32 Slot = Swapchain->GetCurrentFrameIndex();
            auto& Cmd = *Commands[Slot];
            ASSERT_TRUE(Cmd.Begin());
            ASSERT_TRUE(Renderer.RenderFrame(*Device, Cmd, Swapchain->GetImage(Image),
                EResourceState::Undefined, EResourceState::Present,
                Swapchain->GetWidth(), Swapchain->GetHeight(), Swapchain->GetPixelWidth(),
                Swapchain->GetPixelHeight(), Swapchain->GetPreTransform(),
                static_cast<float>(Cycle * 4 + Frame) * 0.02f, Slot));
            ASSERT_TRUE(Cmd.End());
            ASSERT_TRUE(Device->SubmitToSwapchain(&Cmd, Swapchain.get(), Image));
            const auto Present = Swapchain->Present(Image);
            EXPECT_TRUE(Present == ERHISwapchainStatus::Ok || Present == ERHISwapchainStatus::Suboptimal);
        }
        ASSERT_TRUE(Swapchain->RecoverSurface(nullptr, 0, 0));
        uint32 Image = 0;
        EXPECT_EQ(Swapchain->GetImageCount(), 0u);
        EXPECT_EQ(Swapchain->AcquireNextImage(Image), ERHISwapchainStatus::SurfaceLost);
        EXPECT_EQ(Swapchain->Present(0), ERHISwapchainStatus::SurfaceLost);
        ASSERT_TRUE(Swapchain->RecoverSurface(&Window.Native, 160, 120));
        ASSERT_TRUE(Swapchain->Resize(160, 120));
        EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
    }
    Device->WaitIdle();
    Renderer.Shutdown();
    Commands[0].reset();
    Commands[1].reset();
    Swapchain.reset();
    EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
}
