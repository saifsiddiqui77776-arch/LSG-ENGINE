#include <EGL/egl.h>
#include <GLES3/gl32.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <vector>

#include "GlesRHI.h"
#include "LitCubeScene.h"
#include "VulkanRHI.h"
#include "GlobalShaders.h"
#include "Files/PlatformFile.h"
#include "SlateRenderer.h"
#include "SlateStyle.h"
#include "Docking.h"
#include "EditorShell.h"
#include <fstream>

namespace {
struct FContext {
    EGLDisplay Display = EGL_NO_DISPLAY;
    EGLSurface Surface = EGL_NO_SURFACE;
    EGLContext Context = EGL_NO_CONTEXT;
    EGLConfig Config = nullptr;
    bool Initialize() {
        Display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (Display == EGL_NO_DISPLAY || !eglInitialize(Display, nullptr, nullptr) ||
            !eglBindAPI(EGL_OPENGL_ES_API))
            return false;
        const EGLint Attr[] = {EGL_RENDERABLE_TYPE,
                               EGL_OPENGL_ES3_BIT,
                               EGL_SURFACE_TYPE,
                               EGL_PBUFFER_BIT,
                               EGL_RED_SIZE,
                               8,
                               EGL_GREEN_SIZE,
                               8,
                               EGL_BLUE_SIZE,
                               8,
                               EGL_ALPHA_SIZE,
                               8,
                               EGL_NONE};
        EGLint Count = 0;
        if (!eglChooseConfig(Display, Attr, &Config, 1, &Count) || Count != 1) return false;
        const EGLint Size[] = {EGL_WIDTH, 96, EGL_HEIGHT, 64, EGL_NONE};
        Surface = eglCreatePbufferSurface(Display, Config, Size);
        const EGLint Version[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 2,
                                  EGL_NONE};
        Context = eglCreateContext(Display, Config, EGL_NO_CONTEXT, Version);
        return Surface != EGL_NO_SURFACE && Context != EGL_NO_CONTEXT &&
               eglMakeCurrent(Display, Surface, Surface, Context);
    }
    ~FContext() {
        if (Display == EGL_NO_DISPLAY) return;
        eglMakeCurrent(Display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (Context != EGL_NO_CONTEXT) eglDestroyContext(Display, Context);
        if (Surface != EGL_NO_SURFACE) eglDestroySurface(Display, Surface);
        eglTerminate(Display);
    }
};

bool RenderCube(IRHIDevice& Device, uint32 W, uint32 H, float Time, std::vector<uint8>& Out,
                 const FShaderCompileResult* Reload = nullptr, bool bApplyPost = true) {
    FLitCubeRenderer Cube;
    if (!Cube.Initialize(Device, EPixelFormat::R8G8B8A8_UNORM)) return false;
    if (Reload) {
        if (!Cube.ReloadShaders(Device, *Reload)) return false;
        FShaderCompileResult Invalid;
        if (Cube.ReloadShaders(Device, Invalid)) return false;
    }
    auto Target = Device.CreateTexture({W, H, 1, EPixelFormat::R8G8B8A8_UNORM,
                                        ETextureUsage::ColorAttachment | ETextureUsage::TransferSrc,
                                        "ParityColor"});
    auto Readback = Device.CreateBuffer(
        {static_cast<uint64>(W) * H * 4, EBufferUsage::TransferDst, true, "ParityReadback"});
    auto Commands = Device.CreateCommandList();
    auto Fence = Device.CreateFence();
    if (!Target || !Readback || !Commands || !Fence || !Commands->Begin() ||
        !Cube.RenderFrame(Device, *Commands, Target.get(), EResourceState::Undefined,
                          EResourceState::TransferSrc, W, H, W, H, ERHISurfaceTransform::Identity,
                           Time, 0, false, bApplyPost))
        return false;
    if (Cube.GetLastGraphStats().ExecutedPasses != (bApplyPost ? 3u : 1u)) return false;
    Commands->CopyTextureToBuffer(Target.get(), Readback.get());
    if (!Commands->End() || !Device.Submit(Commands.get(), Fence.get()) || !Fence->Wait())
        return false;
    const auto* Pixels = static_cast<const uint8*>(Readback->Map());
    if (!Pixels) return false;
    Out.resize(static_cast<size_t>(W) * H * 4);
    for (uint32 Y = 0; Y < H; ++Y) {
        // Vulkan readback starts at top-left; GL's native pack order starts at bottom-left.
        const uint32 Row = Device.GetBackend() == ERHIBackend::GLES ? H - 1 - Y : Y;
        std::memcpy(Out.data() + static_cast<size_t>(Y) * W * 4,
                    Pixels + static_cast<size_t>(Row) * W * 4, W * 4);
    }
    Readback->Unmap();
    Cube.Shutdown();
    return Device.GetValidationErrorCount() == 0;
}
}  // namespace

TEST(SlateGpu, VulkanAndGlesMatchMultilingualTextRoundedClipsAndPainterOrder) {
    using namespace LSG::Slate;
    FSlateText Text;
    for (const auto* Name : {"Inter", "NotoSansSC", "NotoSansArabic", "NotoSansDevanagari"})
        ASSERT_TRUE(Text.LoadFont(std::string(LSG_SLATE_CONTENT) + "/Fonts/" + Name + ".ttf"));
    FDrawList Draw;
    const FRect Clip{0, 0, 512, 256};
    FDrawElement Panel; Panel.Bounds = {8, 8, 496, 240}; Panel.Clip = Clip; Panel.Color = {.14f, .14f, .14f, 1}; Panel.Radius = 8; Draw.push_back(Panel);
    FDrawElement Rounded = Panel; Rounded.Bounds = {330, 20, 80, 60}; Rounded.Color = {1, 0, 0, 1}; Rounded.Radius = 16; Draw.push_back(Rounded);
    Rounded.Bounds = {370, 40, 90, 50}; Rounded.Color = {0, .5f, 1, .5f}; Rounded.Rotation = .3f; Draw.push_back(Rounded);
    FDrawElement Mask = Panel; Mask.Bounds = {340, 110, 100, 80}; Mask.Color = {0, 1, 0, 1}; Mask.RoundedClip = {360, 120, 60, 60}; Mask.ClipRadius = 20; Draw.push_back(Mask);
    for (unsigned I = 0; I < 4; ++I) {
        const char* Samples[] = {"English: AV office", "中文：场景编辑器", "العربية: مرحباً LSG 123", "हिन्दी: नमस्ते दुनिया"};
        FDrawElement E; E.Type = EDrawType::Text; E.Text = Samples[I]; E.Bounds = {20, 24.0f + I * 38, 300, 35}; E.Clip = Clip; E.FontSize = 20; E.Color = {.88f, .88f, .88f, 1}; Draw.push_back(E);
    }
    FDrawElement Nine; Nine.Type = EDrawType::NineSlice; Nine.Bounds = {20, 200, 48, 40}; Nine.Clip = Clip; Nine.Color = {1, 1, 1, 1}; Nine.Slice = FMargin(8); Nine.UV = {0, 0, 16.0f / 256, 16.0f / 256}; Draw.push_back(Nine);
    auto Icon = Nine; Icon.Type = EDrawType::Image; Icon.Resource = "Save"; Icon.Bounds = {80, 205, 20, 20}; Draw.push_back(Icon);
    FDrawElement Wire; Wire.Type = EDrawType::Spline; Wire.Bounds = {120, 225, 0, 0}; Wire.Clip = Clip; Wire.Control1 = {150, 190}; Wire.Control2 = {200, 250}; Wire.End = {250, 220}; Wire.Color = {0, 1, 0, 1}; Wire.BorderWidth = 2; Draw.push_back(Wire);
    FDrawElement Gradient; Gradient.Bounds = {280, 200, 80, 40}; Gradient.Clip = Clip; Gradient.Color = {1, 0, 0, 1}; Gradient.EndColor = {0, 0, 1, 1}; Draw.push_back(Gradient);
    FDrawElement Shadow; Shadow.Type = EDrawType::Shadow; Shadow.Bounds = {400, 205, 40, 20}; Shadow.Clip = Clip; Shadow.Color = {0, 0, 0, .6f}; Shadow.BorderWidth = 4; Draw.push_back(Shadow);
    // One masked batch crosses multiple 64-instance UBO boundaries. Distinct colors
    // catch wrong buffer offsets, local instance indices and stencil chunk replay.
    for (unsigned I = 0; I < 130; ++I) {
        FDrawElement Marker; Marker.Bounds = {470.0f + (I % 16) * 2, 200.0f + (I / 16) * 2, 2, 2}; Marker.Clip = Clip;
        Marker.RoundedClip = {468, 196, 40, 28}; Marker.ClipRadius = 2;
        Marker.Color = I < 64 ? LSG::Slate::FColor{1, 0, 0, 1} : I < 128 ? LSG::Slate::FColor{0, 1, 0, 1} : LSG::Slate::FColor{0, 0, 1, 1}; Draw.push_back(Marker);
    }
    FSlateBatcher Batcher; const auto Data = Batcher.Build(Draw, Text);
    ASSERT_GT(Data.Instances.size(), 3 * FSlateRenderer::InstancesPerChunk);
    auto Render = [&](IRHIDevice& Device, std::vector<uint8>& Pixels) {
        FSlateRenderer Renderer;
        if (!Renderer.Initialize(Device, EPixelFormat::R8G8B8A8_UNORM)) return false;
        auto Target = Device.CreateTexture({512, 256, 1, EPixelFormat::R8G8B8A8_UNORM, ETextureUsage::ColorAttachment | ETextureUsage::TransferSrc, "SlateGolden"});
        auto Readback = Device.CreateBuffer({512 * 256 * 4, EBufferUsage::TransferDst, true, "SlateGoldenReadback"});
        auto Commands = Device.CreateCommandList(); auto Fence = Device.CreateFence();
        if (!Target || !Readback || !Commands || !Fence) return false;
        // Exercise retired capacity reuse, growth and descriptor rebinding with
        // actual pixels; the last frame must still match the original image.
        FDrawElement Fill; Fill.Bounds = Fill.Clip = Clip; Fill.Color = {0, 1, 0, 1};
        const auto Small = Batcher.Build({Fill}, Text);
        FDrawList Expanded = Draw;
        Expanded.insert(Expanded.end(), Data.Instances.size(), Fill);
        const auto Large = Batcher.Build(Expanded, Text);
        unsigned Frame = 0;
        for (const auto* Batch : {&Data, &Small, &Large, &Data}) {
            if (!Commands->Begin() || !Renderer.Prepare(Device, *Commands, *Batch, Text)) return false;
            FRHIBarrier Barrier{Target.get(), nullptr, Frame == 0 ? EResourceState::Undefined : EResourceState::TransferSrc, EResourceState::ColorAttachment}; Commands->ResourceBarrier(&Barrier, 1);
            Renderer.Draw(*Commands, Target.get(), *Batch); Barrier.Before = EResourceState::ColorAttachment; Barrier.After = EResourceState::TransferSrc; Commands->ResourceBarrier(&Barrier, 1);
            Commands->CopyTextureToBuffer(Target.get(), Readback.get()); Fence->Reset();
            if (!Commands->End() || !Device.Submit(Commands.get(), Fence.get()) || !Fence->Wait()) return false;
            auto* Bytes = static_cast<const uint8*>(Readback->Map()); if (!Bytes) return false;
            Pixels.resize(512 * 256 * 4);
            for (unsigned Y = 0; Y < 256; ++Y) std::memcpy(Pixels.data() + Y * 512 * 4, Bytes + (Device.GetBackend() == ERHIBackend::GLES ? 255 - Y : Y) * 512 * 4, 512 * 4);
            Readback->Unmap();
            if (Frame == 1 || Frame == 2) {
                EXPECT_EQ(Pixels[(128 * 512 + 256) * 4], 0);
                EXPECT_EQ(Pixels[(128 * 512 + 256) * 4 + 1], 255);
            }
            ++Frame;
        }
        return Device.GetValidationErrorCount() == 0;
    };
    FVulkanRHICreateInfo Info; Info.bEnableValidation = true; Info.bRequireSurfaceSupport = false;
    auto Vulkan = CreateVulkanRHIDevice(Info); ASSERT_NE(Vulkan, nullptr);
    std::vector<uint8> Vk, Gl; ASSERT_TRUE(Render(*Vulkan, Vk)); Vulkan.reset();
    FContext Context; ASSERT_TRUE(Context.Initialize()); auto Gles = CreateGlesRHIDevice(); ASSERT_NE(Gles, nullptr); ASSERT_TRUE(Render(*Gles, Gl));
    unsigned Bad = 0; double Error = 0;
    for (std::size_t I = 0; I < Vk.size(); ++I) { const auto D = std::abs(static_cast<int>(Vk[I]) - Gl[I]); Error += D; Bad += D > 16; }
    std::cout << "Slate backend parity: mean=" << Error / Vk.size() << " bad=" << Bad << '\n';
    EXPECT_LT(Error / Vk.size(), 1.0); EXPECT_LT(Bad, Vk.size() / 100);
    auto Pixel = [&](unsigned X, unsigned Y, unsigned C) { return Vk[(Y * 512 + X) * 4 + C]; };
    EXPECT_GT(Pixel(350, 40, 0), 240); EXPECT_LT(Pixel(331, 21, 0), 80);
    EXPECT_GT(Pixel(390, 150, 1), 240); EXPECT_LT(Pixel(345, 115, 1), 80);
    EXPECT_GT(Pixel(300, 205, 0), Pixel(300, 205, 2)); EXPECT_GT(Pixel(300, 235, 2), Pixel(300, 235, 0));
    EXPECT_GT(Pixel(24, 204, 0), 50);
    unsigned IconPixels = 0, WirePixels = 0;
    for (unsigned Y = 200; Y < 240; ++Y) for (unsigned X = 80; X < 100; ++X) IconPixels += Pixel(X, Y, 0) > 150;
    for (unsigned Y = 195; Y < 245; ++Y) for (unsigned X = 120; X < 255; ++X) WirePixels += Pixel(X, Y, 1) > 150;
    EXPECT_GT(IconPixels, 10u); EXPECT_GT(WirePixels, 30u);
    EXPECT_GT(Pixel(471, 201, 0), 240); EXPECT_LT(Pixel(471, 201, 1), 10);
    EXPECT_GT(Pixel(471, 209, 1), 240); EXPECT_LT(Pixel(471, 209, 2), 10);
    EXPECT_GT(Pixel(471, 217, 2), 240); EXPECT_LT(Pixel(471, 217, 0), 10);
    for (unsigned Line = 0; Line < 4; ++Line) {
        unsigned Bright = 0;
        for (unsigned Y = 20 + Line * 38; Y < 58 + Line * 38; ++Y) for (unsigned X = 20; X < 300; ++X) Bright += Pixel(X, Y, 0) > 150;
        EXPECT_GT(Bright, 100u) << "language " << Line;
    }
    const std::pair<const char*, const std::vector<uint8>*> Images[] = {{"SlateVulkan.ppm", &Vk}, {"SlateGles.ppm", &Gl}};
    for (const auto& Pair : Images) {
        std::ofstream Image(Pair.first, std::ios::binary); Image << "P6\n512 256\n255\n";
        for (std::size_t I = 0; I < Pair.second->size(); I += 4) Image.write(reinterpret_cast<const char*>(Pair.second->data() + I), 3);
    }
}

TEST(SlateGpu, DockingWorkspaceRendersFloatingOcclusionAndRestoredGeometryOnBothBackends) {
    using namespace LSG::Slate;
    FSlateText Text; ASSERT_TRUE(Text.LoadFont(std::string(LSG_SLATE_CONTENT) + "/Fonts/Inter.ttf")); FSlateText::Set(&Text);
    FDockingDemo Demo; auto Manager = Demo.GetManager();
    ASSERT_TRUE(Manager->FloatTab("Details", {330, 28, 170, 190}));
    FDrawList Draw; Demo.Frame({512, 256}, 10, Draw);
    const auto Bounds = Demo.GetWorkspace()->GetContentBounds("Details");
    const auto Json = Manager->SaveJson(); FDockingDemo Restored; ASSERT_TRUE(Restored.GetManager()->RestoreJson(Json));
    FDrawList RestoredDraw; Restored.Frame({512, 256}, 10, RestoredDraw);
    EXPECT_EQ(Bounds, Restored.GetWorkspace()->GetContentBounds("Details"));
    FSlateBatcher Batcher; const auto Data = Batcher.Build(RestoredDraw, Text);
    FSlateText::Set(nullptr);
    const auto Render = [&](IRHIDevice& Device, std::vector<uint8>& Pixels) {
        FSlateRenderer Renderer; if (!Renderer.Initialize(Device, EPixelFormat::R8G8B8A8_UNORM)) return false;
        auto Target = Device.CreateTexture({512, 256, 1, EPixelFormat::R8G8B8A8_UNORM, ETextureUsage::ColorAttachment | ETextureUsage::TransferSrc, "DockingGolden"});
        auto Readback = Device.CreateBuffer({512 * 256 * 4, EBufferUsage::TransferDst, true, "DockingReadback"});
        auto Commands = Device.CreateCommandList(); auto Fence = Device.CreateFence();
        if (!Target || !Readback || !Commands || !Fence || !Commands->Begin() || !Renderer.Prepare(Device, *Commands, Data, Text)) return false;
        FRHIBarrier Barrier{Target.get(), nullptr, EResourceState::Undefined, EResourceState::ColorAttachment}; Commands->ResourceBarrier(&Barrier, 1);
        Renderer.Draw(*Commands, Target.get(), Data); Barrier.Before = EResourceState::ColorAttachment; Barrier.After = EResourceState::TransferSrc; Commands->ResourceBarrier(&Barrier, 1);
        Commands->CopyTextureToBuffer(Target.get(), Readback.get());
        if (!Commands->End() || !Device.Submit(Commands.get(), Fence.get()) || !Fence->Wait()) return false;
        const auto* Bytes = static_cast<const uint8*>(Readback->Map()); if (!Bytes) return false;
        Pixels.resize(512 * 256 * 4);
        for (unsigned Y = 0; Y < 256; ++Y) std::memcpy(Pixels.data() + Y * 512 * 4, Bytes + (Device.GetBackend() == ERHIBackend::GLES ? 255 - Y : Y) * 512 * 4, 512 * 4);
        Readback->Unmap(); return Device.GetValidationErrorCount() == 0;
    };
    FVulkanRHICreateInfo Info; Info.bEnableValidation = true; Info.bRequireSurfaceSupport = false;
    auto Vulkan = CreateVulkanRHIDevice(Info); ASSERT_TRUE(Vulkan); std::vector<uint8> Vk, Gl;
    ASSERT_TRUE(Render(*Vulkan, Vk)); Vulkan.reset();
    FContext Context; ASSERT_TRUE(Context.Initialize()); auto Gles = CreateGlesRHIDevice(); ASSERT_TRUE(Gles); ASSERT_TRUE(Render(*Gles, Gl));
    unsigned Bad = 0; double Error = 0;
    for (std::size_t I = 0; I < Vk.size(); ++I) { const int D = std::abs(static_cast<int>(Vk[I]) - Gl[I]); Error += D; Bad += D > 16; }
    EXPECT_LT(Error / Vk.size(), 1); EXPECT_LT(Bad, Vk.size() / 100);
    std::cout << "Docking backend parity: mean=" << Error / Vk.size() << " bad=" << Bad << '\n';
    // The underlying right-area divider is around y=119; floating body must cover it.
    const auto Pixel = [&](unsigned X, unsigned Y, unsigned C) { return Vk[(Y * 512 + X) * 4 + C]; };
    for (unsigned C = 0; C < 3; ++C) EXPECT_NEAR(Pixel(490, 119, C), 36, 1);
    unsigned Bright = 0;
    for (unsigned Y = 28; Y < 56; ++Y) for (unsigned X = 334; X < 450; ++X) Bright += Pixel(X, Y, 0) > 150;
    EXPECT_GT(Bright, 50u);
    const std::pair<const char*, const std::vector<uint8>*> Images[] = {{"SlateDockingVulkan.ppm", &Vk}, {"SlateDockingGles.ppm", &Gl}};
    for (const auto& Pair : Images) {
        std::ofstream Image(Pair.first, std::ios::binary); Image << "P6\n512 256\n255\n";
        for (std::size_t I = 0; I < Pair.second->size(); I += 4) Image.write(reinterpret_cast<const char*>(Pair.second->data() + I), 3);
    }
}

TEST(SlateGpu, EmptyEditorFrameMatchesOnVulkanAndGlesWithRealTextAndPropertyControls) {
    using namespace LSG::Slate;
    FSlateText Text; ASSERT_TRUE(Text.LoadFont(std::string(LSG_SLATE_CONTENT)+"/Fonts/Inter.ttf")); FSlateText::Set(&Text);
    LSG::Editor::FEditorShell Editor; FDrawList Draw;
    Editor.Frame({960,540},10,Draw); Editor.Frame({960,540},.016,Draw);
    ASSERT_GT(Editor.GetControlBounds("Increment").W,0);
    FSlateBatcher Batcher; const auto Data=Batcher.Build(Draw,Text); FSlateText::Set(nullptr);
    const auto Render=[&](IRHIDevice& Device,std::vector<uint8>& Pixels) {
        FSlateRenderer Renderer; if (!Renderer.Initialize(Device,EPixelFormat::R8G8B8A8_UNORM)) return false;
        auto Target=Device.CreateTexture({960,540,1,EPixelFormat::R8G8B8A8_UNORM,ETextureUsage::ColorAttachment|ETextureUsage::TransferSrc,"EditorGolden"});
        auto Readback=Device.CreateBuffer({960*540*4,EBufferUsage::TransferDst,true,"EditorReadback"});
        auto Commands=Device.CreateCommandList(); auto Fence=Device.CreateFence();
        if (!Target || !Readback || !Commands || !Fence || !Commands->Begin() || !Renderer.Prepare(Device,*Commands,Data,Text)) return false;
        FRHIBarrier Barrier{Target.get(),nullptr,EResourceState::Undefined,EResourceState::ColorAttachment}; Commands->ResourceBarrier(&Barrier,1);
        Renderer.Draw(*Commands,Target.get(),Data); Barrier.Before=EResourceState::ColorAttachment; Barrier.After=EResourceState::TransferSrc; Commands->ResourceBarrier(&Barrier,1);
        Commands->CopyTextureToBuffer(Target.get(),Readback.get());
        if (!Commands->End() || !Device.Submit(Commands.get(),Fence.get()) || !Fence->Wait()) return false;
        const auto* Bytes=static_cast<const uint8*>(Readback->Map()); if (!Bytes) return false;
        Pixels.resize(960*540*4);
        for (unsigned Y=0; Y<540; ++Y) std::memcpy(Pixels.data()+Y*960*4,Bytes+(Device.GetBackend()==ERHIBackend::GLES ? 539-Y : Y)*960*4,960*4);
        Readback->Unmap(); return Device.GetValidationErrorCount()==0;
    };
    FVulkanRHICreateInfo Info; Info.bEnableValidation=true; Info.bRequireSurfaceSupport=false;
    auto Vulkan=CreateVulkanRHIDevice(Info); ASSERT_TRUE(Vulkan); std::vector<uint8> Vk,Gl;
    ASSERT_TRUE(Render(*Vulkan,Vk)); Vulkan.reset();
    FContext Context; ASSERT_TRUE(Context.Initialize()); auto Gles=CreateGlesRHIDevice(); ASSERT_TRUE(Gles); ASSERT_TRUE(Render(*Gles,Gl));
    unsigned Bad=0,Bright=0; double Error=0;
    for (std::size_t I=0; I<Vk.size(); ++I) { const int D=std::abs(static_cast<int>(Vk[I])-Gl[I]); Error+=D; Bad+=D>16; }
    for (unsigned Y=0; Y<26; ++Y) for (unsigned X=0; X<960; ++X) Bright+=Vk[(Y*960+X)*4]>150;
    EXPECT_GT(Bright,200u); EXPECT_LT(Error/Vk.size(),1); EXPECT_LT(Bad,Vk.size()/100);
    std::cout<<"Editor backend parity: mean="<<Error/Vk.size()<<" bad="<<Bad<<'\n';
    const std::pair<const char*,const std::vector<uint8>*> Images[]={{"SlateEditorVulkan.ppm",&Vk},{"SlateEditorGles.ppm",&Gl}};
    for (const auto& Pair : Images) { std::ofstream Image(Pair.first,std::ios::binary); Image<<"P6\n960 540\n255\n"; for (std::size_t I=0; I<Pair.second->size(); I+=4) Image.write(reinterpret_cast<const char*>(Pair.second->data()+I),3); }
}

TEST(GlesRHITests, PushSnapshotsPreservePartialWritesAcrossDrawsAndCommandReuse) {
    FContext Context; ASSERT_TRUE(Context.Initialize());
    auto Device = CreateGlesRHIDevice(); ASSERT_NE(Device, nullptr);
    FShaderDesc VertexDesc; VertexDesc.Stage = EShaderStage::Vertex;
    VertexDesc.GlesSource = "#version 320 es\nvoid main(){vec2 p=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));gl_Position=vec4(p*2.0-1.0,0,1);}";
    FShaderDesc FragmentDesc; FragmentDesc.Stage = EShaderStage::Fragment;
    FragmentDesc.GlesSource = "#version 320 es\nprecision highp float;layout(std140) uniform PushData{vec4 color;};layout(location=0) out vec4 result;void main(){result=color;}";
    FragmentDesc.GlesPushConstantBlock = "PushData";
    auto Vertex = Device->CreateShader(VertexDesc), Fragment = Device->CreateShader(FragmentDesc);
    ASSERT_TRUE(Vertex); ASSERT_TRUE(Fragment);
    FRHIPipelineLayoutDesc LayoutDesc; LayoutDesc.PushConstants.Add({EShaderStageFlags::Fragment, 0, 16});
    auto Layout = Device->CreatePipelineLayout(LayoutDesc); ASSERT_TRUE(Layout);
    FPipelineDesc PipelineDesc; PipelineDesc.VertexShader = Vertex.get(); PipelineDesc.FragmentShader = Fragment.get(); PipelineDesc.Layout = Layout.get();
    PipelineDesc.ColorFormats.Add(EPixelFormat::R8G8B8A8_UNORM); PipelineDesc.CullMode = ECullMode::None; PipelineDesc.bDepthTest = PipelineDesc.bDepthWrite = false;
    auto Pipeline = Device->CreateGraphicsPipeline(PipelineDesc); ASSERT_TRUE(Pipeline);
    auto Target = Device->CreateTexture({64, 1, 1, EPixelFormat::R8G8B8A8_UNORM, ETextureUsage::ColorAttachment | ETextureUsage::TransferSrc, "PushSnapshots"});
    auto Readback = Device->CreateBuffer({64 * 4, EBufferUsage::TransferDst, true, "PushReadback"});
    auto Commands = Device->CreateCommandList(); auto Fence = Device->CreateFence();
    ASSERT_TRUE(Target); ASSERT_TRUE(Readback); ASSERT_TRUE(Commands); ASSERT_TRUE(Fence);
    for (unsigned Frame = 0; Frame < 2; ++Frame) {
        ASSERT_TRUE(Commands->Begin());
        FRHIBarrier Barrier{Target.get(), nullptr, Frame == 0 ? EResourceState::Undefined : EResourceState::TransferSrc, EResourceState::ColorAttachment}; Commands->ResourceBarrier(&Barrier, 1);
        FRHIRenderPassDesc Pass; Pass.Width = 64; Pass.Height = 1; FRHIColorAttachment Color; Color.Texture = Target.get(); Pass.ColorAttachments.Add(Color);
        Commands->BeginRenderPass(Pass); Commands->SetViewport(0, 0, 64, 1); Commands->SetPipeline(Pipeline.get());
        const float Initial[4] = {0, 0, 0, 1}; Commands->SetPushConstants(Layout.get(), EShaderStageFlags::Fragment, 0, sizeof(Initial), Initial);
        for (unsigned X = 0; X < 64; ++X) {
            const float Red = static_cast<float>(X + Frame) / 64;
            Commands->SetPushConstants(Layout.get(), EShaderStageFlags::Fragment, 0, sizeof(Red), &Red);
            Commands->SetScissor(X, 0, 1, 1); Commands->Draw(3);
        }
        Commands->EndRenderPass(); Barrier.Before = EResourceState::ColorAttachment; Barrier.After = EResourceState::TransferSrc; Commands->ResourceBarrier(&Barrier, 1);
        Commands->CopyTextureToBuffer(Target.get(), Readback.get()); ASSERT_TRUE(Commands->End()); Fence->Reset();
        ASSERT_TRUE(Device->Submit(Commands.get(), Fence.get())); ASSERT_TRUE(Fence->Wait());
        const auto* Pixels = static_cast<const uint8*>(Readback->Map()); ASSERT_NE(Pixels, nullptr);
        for (unsigned X = 0; X < 64; ++X) {
            EXPECT_NEAR(Pixels[X * 4], (X + Frame) * 255.0 / 64, 1);
            EXPECT_EQ(Pixels[X * 4 + 1], 0); EXPECT_EQ(Pixels[X * 4 + 3], 255);
        }
        Readback->Unmap();
    }
    EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
}

TEST(GlesRHITests, RuntimeReloadAndPersistentProgramBinaryPreservePixels) {
    FContext Context;
    ASSERT_TRUE(Context.Initialize());
    auto Device = CreateGlesRHIDevice();
    ASSERT_NE(Device, nullptr);
    const auto Path = FPlatformFile::CombinePaths(FPlatformFile::GetTempDirectory(), "LsgGlesProgramCacheTest.bin");
    FPlatformFile::RemoveFile(Path);
    EXPECT_FALSE(Device->LoadPipelineCache(Path));
    std::vector<uint8> Before, Reloaded, Cached;
    ASSERT_TRUE(RenderCube(*Device, 96, 64, 0.5f, Before));
    auto Program = CompileGlobalShader(EGlobalShader::MeshBase);
    ASSERT_TRUE(Program.Compiled.IsValid()) << Program.Compiled.Error;
    ASSERT_TRUE(RenderCube(*Device, 96, 64, 0.5f, Reloaded, &Program.Compiled));
    EXPECT_EQ(Before, Reloaded);
    ASSERT_GT(Device->GetPipelineCacheSize(), 0u);
    ASSERT_TRUE(Device->SavePipelineCache(Path));
    Device.reset();
    Device = CreateGlesRHIDevice();
    ASSERT_NE(Device, nullptr);
    ASSERT_TRUE(Device->LoadPipelineCache(Path));
    ASSERT_TRUE(RenderCube(*Device, 96, 64, 0.5f, Cached));
    EXPECT_EQ(Before, Cached);
    EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
    FPlatformFile::RemoveFile(Path);
}

TEST(GlesRHITests, RequiresCurrentContextAndReportsCapabilities) {
    EXPECT_EQ(CreateGlesRHIDevice(), nullptr);
    FContext Context;
    ASSERT_TRUE(Context.Initialize());
    auto Device = CreateGlesRHIDevice();
    ASSERT_NE(Device, nullptr);
    EXPECT_EQ(Device->GetBackend(), ERHIBackend::GLES);
    EXPECT_GE(Device->GetCapabilities().ApiVersion, 320u);
    EXPECT_FALSE(Device->GetCapabilities().bSupportsTimestamps);
    EXPECT_FALSE(Device->GetCapabilities().bSupportsComputeQueue);
    EXPECT_EQ(Device->GetQueue(EQueueType::Compute), nullptr);
    EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
}

TEST(GlesRHITests, CommandsAreDeferredBufferCopiesRespectOffsetsAndFencesReset) {
    FContext Context;
    ASSERT_TRUE(Context.Initialize());
    auto Device = CreateGlesRHIDevice();
    ASSERT_NE(Device, nullptr);
    auto Source = Device->CreateBuffer({32, EBufferUsage::TransferSrc, true, "Source"});
    auto Target = Device->CreateBuffer({32, EBufferUsage::TransferDst, true, "Target"});
    ASSERT_NE(Source, nullptr);
    ASSERT_NE(Target, nullptr);
    uint8 Bytes[32];
    std::memset(Bytes, 0x5a, sizeof(Bytes));
    ASSERT_TRUE(Source->Update(Bytes, sizeof(Bytes)));
    std::memset(Bytes, 0, sizeof(Bytes));
    ASSERT_TRUE(Target->Update(Bytes, sizeof(Bytes)));
    auto Commands = Device->CreateCommandList(EQueueType::Transfer);
    auto Fence = Device->CreateFence(true);
    ASSERT_NE(Commands, nullptr);
    ASSERT_NE(Fence, nullptr);
    EXPECT_TRUE(Fence->IsSignaled());
    Fence->Reset();
    EXPECT_FALSE(Fence->IsSignaled());
    ASSERT_TRUE(Commands->Begin());
    Commands->CopyBuffer(Source.get(), Target.get(), 8, 4, 12);
    ASSERT_TRUE(Commands->End());
    const void* Before = Target->Map();
    ASSERT_NE(Before, nullptr);
    EXPECT_EQ(std::memcmp(Before, Bytes, 32), 0);
    Target->Unmap();
    ASSERT_TRUE(Device->GetQueue(EQueueType::Transfer)->Submit(Commands.get(), Fence.get()));
    ASSERT_TRUE(Fence->Wait());
    EXPECT_TRUE(Fence->IsSignaled());
    const auto* After = static_cast<const uint8*>(Target->Map());
    ASSERT_NE(After, nullptr);
    for (uint32 I = 0; I < 32; ++I) EXPECT_EQ(After[I], I >= 12 && I < 20 ? 0x5a : 0);
    Target->Unmap();
    Fence->Reset();
    ASSERT_TRUE(Device->Submit(Commands.get(), Fence.get()));
    ASSERT_TRUE(Fence->Wait());
    EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
}

TEST(GlesRHITests, TextureUploadReadbackAndMipLevels) {
    FContext Context;
    ASSERT_TRUE(Context.Initialize());
    auto Device = CreateGlesRHIDevice();
    ASSERT_NE(Device, nullptr);
    TArray<uint8> Pixels;
    GenerateCheckerRGBA8(16, Pixels);
    auto Source = Device->CreateBuffer({1024, EBufferUsage::TransferSrc, true, "Upload"});
    auto Target = Device->CreateBuffer({1024, EBufferUsage::TransferDst, true, "Readback"});
    auto Texture = Device->CreateTexture(
        {32, 32, 2, EPixelFormat::R8G8B8A8_UNORM,
         ETextureUsage::Sampled | ETextureUsage::TransferSrc | ETextureUsage::TransferDst,
         "MipTexture"});
    ASSERT_NE(Source, nullptr);
    ASSERT_NE(Target, nullptr);
    ASSERT_NE(Texture, nullptr);
    ASSERT_TRUE(Source->Update(Pixels.GetData(), 1024));
    auto Commands = Device->CreateCommandList();
    auto Fence = Device->CreateFence();
    ASSERT_TRUE(Commands->Begin());
    Commands->CopyBufferToTexture(Source.get(), Texture.get(), 1);
    Commands->CopyTextureToBuffer(Texture.get(), Target.get(), 1);
    ASSERT_TRUE(Commands->End());
    ASSERT_TRUE(Device->Submit(Commands.get(), Fence.get()));
    ASSERT_TRUE(Fence->Wait());
    const void* Data = Target->Map();
    ASSERT_NE(Data, nullptr);
    EXPECT_EQ(std::memcmp(Data, Pixels.GetData(), 1024), 0);
    Target->Unmap();
    EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
}

TEST(GlesRHITests, SharedCubeMatchesVulkanAtFixedTimesAndAspectRatios) {
    FContext Context;
    ASSERT_TRUE(Context.Initialize());
    auto Gles = CreateGlesRHIDevice();
    ASSERT_NE(Gles, nullptr);
    FVulkanRHICreateInfo Info;
    Info.bEnableValidation = true;
    Info.bRequireSurfaceSupport = false;
    auto Vulkan = CreateVulkanRHIDevice(Info);
    ASSERT_NE(Vulkan, nullptr);
    for (const auto& Extent : {std::pair<uint32, uint32>{96, 64}, {64, 96}}) {
        for (float Time : {0.0f, 0.75f, 2.0f}) {
            SCOPED_TRACE(::testing::Message()
                         << Extent.first << "x" << Extent.second << " time=" << Time);
            std::vector<uint8> GlesImage, VulkanImage;
            ASSERT_TRUE(RenderCube(*Gles, Extent.first, Extent.second, Time, GlesImage));
            ASSERT_TRUE(RenderCube(*Vulkan, Extent.first, Extent.second, Time, VulkanImage));
            ASSERT_EQ(GlesImage.size(), VulkanImage.size());
            uint64 TotalError = 0;
            size_t Outliers = 0, ForegroundGles = 0, ForegroundVulkan = 0;
            for (size_t I = 0; I < GlesImage.size(); I += 4) {
                int MaxError = 0;
                for (size_t C = 0; C < 3; ++C) {
                    const int Error =
                        std::abs(static_cast<int>(GlesImage[I + C]) - VulkanImage[I + C]);
                    TotalError += Error;
                    MaxError = std::max(MaxError, Error);
                }
                Outliers += MaxError > 16;
                ForegroundGles += std::memcmp(GlesImage.data() + I, GlesImage.data(), 3) != 0;
                ForegroundVulkan += std::memcmp(VulkanImage.data() + I, VulkanImage.data(), 3) != 0;
                EXPECT_EQ(GlesImage[I + 3], 255);
                EXPECT_EQ(VulkanImage[I + 3], 255);
            }
            const double PixelCount = static_cast<double>(GlesImage.size() / 4);
            // Allow subpixel edge/driver precision differences, while detecting binding, UV, depth
            // and orientation errors.
            EXPECT_LE(static_cast<double>(TotalError) / (PixelCount * 3), 2.0);
            EXPECT_LE(static_cast<double>(Outliers) / PixelCount, 0.01);
            EXPECT_GT(ForegroundGles / PixelCount, 0.05);
            EXPECT_GT(ForegroundVulkan / PixelCount, 0.05);
        }
    }
    EXPECT_EQ(Gles->GetValidationErrorCount(), 0u);
    EXPECT_EQ(Vulkan->GetValidationErrorCount(), 0u);
}

TEST(GlesRHITests, GlobalFullscreenAndPostMatchVulkanAndCpuReference) {
    FContext Context;
    ASSERT_TRUE(Context.Initialize());
    auto Gles = CreateGlesRHIDevice();
    FVulkanRHICreateInfo Info;
    Info.bEnableValidation = true;
    Info.bRequireSurfaceSupport = false;
    auto Vulkan = CreateVulkanRHIDevice(Info);
    ASSERT_NE(Gles, nullptr);
    ASSERT_NE(Vulkan, nullptr);
    for (const auto& Extent : {std::pair<uint32, uint32>{96, 64}, {64, 96}}) {
        SCOPED_TRACE(::testing::Message() << Extent.first << "x" << Extent.second);
        std::vector<uint8> Processed[2];
        IRHIDevice* Devices[] = {Vulkan.get(), Gles.get()};
        for (uint32 Backend = 0; Backend < 2; ++Backend) {
            std::vector<uint8> Direct;
            ASSERT_TRUE(RenderCube(*Devices[Backend], Extent.first, Extent.second, 0.5f, Direct,
                                   nullptr, false));
            ASSERT_TRUE(RenderCube(*Devices[Backend], Extent.first, Extent.second, 0.5f,
                                   Processed[Backend]));
            ASSERT_EQ(Direct.size(), Processed[Backend].size());
            size_t Changed = 0;
            int MaximumCpuError = 0;
            for (size_t I = 0; I < Direct.size(); I += 4) {
                bool bChanged = false;
                for (size_t C = 0; C < 3; ++C) {
                    const int Expected = static_cast<int>(std::lround(
                        (1.0 - std::exp(-Direct[I + C] / 255.0)) * 255.0));
                    MaximumCpuError = std::max(MaximumCpuError,
                        std::abs(Expected - static_cast<int>(Processed[Backend][I + C])));
                    bChanged |= std::abs(static_cast<int>(Direct[I + C]) -
                                         Processed[Backend][I + C]) > 2;
                }
                Changed += bChanged;
                EXPECT_EQ(Processed[Backend][I + 3], 255);
            }
            EXPECT_LE(MaximumCpuError, 2) << "post formula or fullscreen copy/orientation failed";
            EXPECT_GT(Changed, Direct.size() / 4 * 0.05) << "post must change actual scene pixels";
            EXPECT_EQ(Devices[Backend]->GetValidationErrorCount(), 0u);
        }
        uint64 Error = 0;
        size_t Bad = 0;
        for (size_t I = 0; I < Processed[0].size(); I += 4) {
            int Maximum = 0;
            for (size_t C = 0; C < 3; ++C) {
                const int Delta = std::abs(static_cast<int>(Processed[0][I + C]) - Processed[1][I + C]);
                Error += Delta;
                Maximum = std::max(Maximum, Delta);
            }
            Bad += Maximum > 16;
        }
        const double Pixels = Extent.first * Extent.second;
        const double Mean = Error / (Pixels * 3);
        const double Fraction = Bad / Pixels;
        std::cout << "GlobalPostFullscreen " << Extent.first << "x" << Extent.second
                  << " meanRGB=" << Mean << "/255 badPixelFraction=" << Fraction << '\n';
        EXPECT_LE(Mean, 2.0);
        EXPECT_LE(Fraction, 0.01);
    }
}

TEST(GlesRHITests, SwapchainPresentsAndRecoversReplacementSurface) {
    FContext Context;
    ASSERT_TRUE(Context.Initialize());
    auto Device = CreateGlesRHIDevice();
    ASSERT_NE(Device, nullptr);
    auto Swapchain = Device->CreateSwapchain({nullptr, 96, 64, false, 2});
    ASSERT_NE(Swapchain, nullptr);
    FLitCubeRenderer Cube;
    ASSERT_TRUE(Cube.Initialize(*Device, Swapchain->GetFormat()));
    auto Commands = Device->CreateCommandList();
    for (int Cycle = 0; Cycle < 20; ++Cycle) {
        uint32 Index = 100;
        ASSERT_EQ(Swapchain->AcquireNextImage(Index), ERHISwapchainStatus::Ok);
        EXPECT_EQ(Index, 0u);
        ASSERT_TRUE(Commands->Begin());
        ASSERT_TRUE(Cube.RenderFrame(*Device, *Commands, Swapchain->GetImage(Index),
                                     EResourceState::Undefined, EResourceState::Present, 96, 64, 96,
                                     64, ERHISurfaceTransform::Identity, Cycle * 0.1f, 0, false));
        ASSERT_TRUE(Commands->End());
        ASSERT_TRUE(Device->SubmitToSwapchain(Commands.get(), Swapchain.get(), Index));
        ASSERT_EQ(Swapchain->Present(Index), ERHISwapchainStatus::Ok);
        Device->WaitIdle();
        const EGLint Size[] = {EGL_WIDTH, 96, EGL_HEIGHT, 64, EGL_NONE};
        const EGLSurface Replacement =
            eglCreatePbufferSurface(Context.Display, Context.Config, Size);
        ASSERT_NE(Replacement, EGL_NO_SURFACE);
        ASSERT_TRUE(eglMakeCurrent(Context.Display, Replacement, Replacement, Context.Context));
        ASSERT_TRUE(eglDestroySurface(Context.Display, Context.Surface));
        Context.Surface = Replacement;
        EXPECT_EQ(Swapchain->AcquireNextImage(Index), ERHISwapchainStatus::SurfaceLost);
        ASSERT_TRUE(Swapchain->RecoverSurface(nullptr, 96, 64));
    }
    Device->WaitIdle();
    Cube.Shutdown();
    EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
}

TEST(GlesRHITests, RejectsBadShadersLayoutsForeignResourcesAndUnbalancedCommands) {
    FContext Context;
    ASSERT_TRUE(Context.Initialize());
    auto Device = CreateGlesRHIDevice();
    auto Other = CreateGlesRHIDevice();
    ASSERT_NE(Device, nullptr);
    ASSERT_NE(Other, nullptr);
    FShaderDesc Bad;
    Bad.GlesSource = "#version 320 es\n#error invalid shader\n";
    EXPECT_EQ(Device->CreateShader(Bad), nullptr);
    EXPECT_GT(Device->GetValidationErrorCount(), 0u);
    FRHIDescriptorSetLayoutDesc Layout;
    Layout.Bindings.Add({0, EDescriptorType::UniformBuffer, EShaderStageFlags::Vertex, 1});
    Layout.Bindings.Add({0, EDescriptorType::UniformBuffer, EShaderStageFlags::Vertex, 1});
    EXPECT_EQ(Device->CreateDescriptorSetLayout(Layout), nullptr);
    auto Foreign = Other->CreateBuffer({16, EBufferUsage::TransferSrc, true, "Foreign"});
    auto Target = Device->CreateBuffer({16, EBufferUsage::TransferDst, true, "Target"});
    auto Commands = Device->CreateCommandList();
    ASSERT_TRUE(Commands->Begin());
    Commands->CopyBuffer(Foreign.get(), Target.get(), 16);
    ASSERT_TRUE(Commands->End());
    EXPECT_FALSE(Device->Submit(Commands.get()));
    ASSERT_TRUE(Commands->Begin());
    Commands->EndRenderPass();
    EXPECT_FALSE(Commands->End());
    EXPECT_EQ(Device->CreateTexture(
                  {0, 16, 1, EPixelFormat::R8G8B8A8_UNORM, ETextureUsage::Sampled, "Zero"}),
              nullptr);
    EXPECT_EQ(Device->CreateBuffer({0, EBufferUsage::Uniform, true, "Zero"}), nullptr);
}
