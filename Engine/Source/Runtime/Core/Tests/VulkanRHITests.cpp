#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <vector>

#include "Files/PlatformFile.h"
#include "LitCubeScene.h"
#include "Logging.h"
#include "RHICommandList.h"
#include "RHIDevice.h"
#include "RHIResources.h"
#include "RHITypes.h"
#include "RenderGraph.h"
#include "VulkanRHI.h"

namespace {

std::vector<std::string> PipelineCacheLogs;

void CapturePipelineCacheLog(const FLogCategory& Category, ELogVerbosity, const char* Message) {
    if (std::strcmp(Category.Name, "LogRHI") == 0 &&
        std::strncmp(Message, "Pipeline cache: ", 16) == 0) {
        PipelineCacheLogs.emplace_back(Message);
    }
}

struct FScopedPipelineCacheLogCapture {
    FLogSink Previous = SetLogSink(&CapturePipelineCacheLog);
    FScopedPipelineCacheLogCapture() { PipelineCacheLogs.clear(); }
    ~FScopedPipelineCacheLogCapture() { SetLogSink(Previous); }
};

FVulkanRHICreateInfo MakeTestCreateInfo(const LString& CachePath = LString()) {
    FVulkanRHICreateInfo Info;
    Info.AppName = "LSGVulkanTests";
    Info.bEnableValidation = true;
    Info.bRequireSurfaceSupport = false;
    Info.PipelineCachePath = CachePath;
    return Info;
}

}  // namespace

TEST(VulkanRHITests, DeviceCreationValidationAndCapabilities) {
    ASSERT_TRUE(IsVulkan11Available());

    TUniquePtr<IRHIDevice> Device = CreateVulkanRHIDevice(MakeTestCreateInfo());
    ASSERT_NE(Device, nullptr);
    EXPECT_EQ(Device->GetBackend(), ERHIBackend::Vulkan);
    const FRHIDeviceCapabilities& Caps = Device->GetCapabilities();
    EXPECT_FALSE(Caps.DeviceName.IsEmpty());
    EXPECT_GE(Caps.ApiVersion, (1u << 22) | (1u << 12));
    EXPECT_TRUE(Caps.bSupportsPreRotation);
    EXPECT_TRUE(Caps.bValidationEnabled);
    EXPECT_TRUE(IsDepthFormat(Caps.PreferredDepthFormat));
    EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
    EXPECT_FALSE(Device->IsDeviceLost());
}

TEST(VulkanRHITests, BufferTextureSamplerAndReadback) {
    ASSERT_TRUE(IsVulkan11Available());

    TUniquePtr<IRHIDevice> Device = CreateVulkanRHIDevice(MakeTestCreateInfo());
    ASSERT_NE(Device, nullptr);

    constexpr uint32 Size = 16;
    TArray<uint8> UploadPixels;
    GenerateCheckerRGBA8(Size, UploadPixels);
    const uint64 ByteSize = static_cast<uint64>(UploadPixels.Num());

    FBufferDesc StagingDesc{ByteSize, EBufferUsage::TransferSrc, true, "TexUploadStaging"};
    FBufferDesc ReadbackDesc{ByteSize, EBufferUsage::TransferDst, true, "TexReadback"};
    FTextureDesc TexDesc{Size, Size, 1, EPixelFormat::R8G8B8A8_UNORM,
                         ETextureUsage::Sampled | ETextureUsage::TransferDst |
                             ETextureUsage::TransferSrc,
                         "TestCheckerTex"};

    TUniquePtr<IRHIBuffer> Staging = Device->CreateBuffer(StagingDesc);
    TUniquePtr<IRHIBuffer> Readback = Device->CreateBuffer(ReadbackDesc);
    TUniquePtr<IRHITexture> Texture = Device->CreateTexture(TexDesc);
    TUniquePtr<IRHISampler> Sampler = Device->CreateSampler(FSamplerDesc{});
    ASSERT_NE(Staging, nullptr);
    ASSERT_NE(Readback, nullptr);
    ASSERT_NE(Texture, nullptr);
    ASSERT_NE(Sampler, nullptr);
    ASSERT_TRUE(Staging->Update(UploadPixels.GetData(), ByteSize));

    TUniquePtr<IRHICommandList> Cmd = Device->CreateCommandList(EQueueType::Graphics);
    TUniquePtr<IRHIFence> Fence = Device->CreateFence(false);
    ASSERT_TRUE(Cmd->Begin());
    Cmd->BeginDebugMarker("TextureUploadReadback");

    FRHIBarrier ToDst{Texture.get(), nullptr, EResourceState::Undefined, EResourceState::TransferDst};
    Cmd->ResourceBarrier(&ToDst, 1);
    Cmd->CopyBufferToTexture(Staging.get(), Texture.get(), 0);

    FRHIBarrier ToSrc{Texture.get(), nullptr, EResourceState::TransferDst,
                      EResourceState::TransferSrc};
    Cmd->ResourceBarrier(&ToSrc, 1);
    Cmd->CopyTextureToBuffer(Texture.get(), Readback.get(), 0);

    Cmd->EndDebugMarker();
    ASSERT_TRUE(Cmd->End());
    ASSERT_TRUE(Device->Submit(Cmd.get(), Fence.get()));
    ASSERT_TRUE(Fence->Wait());

    void* Mapped = Readback->Map();
    ASSERT_NE(Mapped, nullptr);
    EXPECT_EQ(std::memcmp(Mapped, UploadPixels.GetData(), static_cast<size_t>(ByteSize)), 0);
    Readback->Unmap();

    EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
}

TEST(VulkanRHITests, ASTCTextureUploadWhenSupported) {
    ASSERT_TRUE(IsVulkan11Available());

    TUniquePtr<IRHIDevice> Device = CreateVulkanRHIDevice(MakeTestCreateInfo());
    ASSERT_NE(Device, nullptr);
    if (!Device->GetCapabilities().bSupportsASTC_LDR) {
        GTEST_SKIP() << "ASTC LDR not supported on this Vulkan physical device";
    }

    constexpr uint32 Size = 32;
    TArray<uint8> Blocks;
    GenerateCheckerASTC4x4(Size, Blocks);
    const uint64 ByteSize = static_cast<uint64>(Blocks.Num());

    TUniquePtr<IRHIBuffer> Staging = Device->CreateBuffer(
        FBufferDesc{ByteSize, EBufferUsage::TransferSrc, true, "AstcStaging"});
    TUniquePtr<IRHITexture> AstcTex = Device->CreateTexture(FTextureDesc{
        Size, Size, 1, EPixelFormat::ASTC_4x4_SRGB,
        ETextureUsage::Sampled | ETextureUsage::TransferDst, "AstcChecker"});
    ASSERT_NE(Staging, nullptr);
    ASSERT_NE(AstcTex, nullptr);
    ASSERT_TRUE(Staging->Update(Blocks.GetData(), ByteSize));

    TUniquePtr<IRHICommandList> Cmd = Device->CreateCommandList(EQueueType::Graphics);
    TUniquePtr<IRHIFence> Fence = Device->CreateFence(false);
    ASSERT_TRUE(Cmd->Begin());
    FRHIBarrier B1{AstcTex.get(), nullptr, EResourceState::Undefined, EResourceState::TransferDst};
    Cmd->ResourceBarrier(&B1, 1);
    Cmd->CopyBufferToTexture(Staging.get(), AstcTex.get(), 0);
    FRHIBarrier B2{AstcTex.get(), nullptr, EResourceState::TransferDst, EResourceState::ShaderRead};
    Cmd->ResourceBarrier(&B2, 1);
    ASSERT_TRUE(Cmd->End());
    ASSERT_TRUE(Device->Submit(Cmd.get(), Fence.get()));
    ASSERT_TRUE(Fence->Wait());
    EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
}

TEST(VulkanRHITests, PipelineCachePersistenceRoundTrip) {
    ASSERT_TRUE(IsVulkan11Available());

    const LString CachePath =
        FPlatformFile::CombinePaths(FPlatformFile::GetTempDirectory(), "lsg_test_pipeline.cache");
    FPlatformFile::RemoveFile(CachePath);

    {
        TUniquePtr<IRHIDevice> Device = CreateVulkanRHIDevice(MakeTestCreateInfo());
        ASSERT_NE(Device, nullptr);

        FLitCubeRenderer Renderer;
        ASSERT_TRUE(Renderer.Initialize(*Device, EPixelFormat::R8G8B8A8_UNORM));
        EXPECT_GT(Device->GetPipelineCacheSize(), 0u);
        EXPECT_TRUE(Device->SavePipelineCache(CachePath));
        Renderer.Shutdown();
        EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
    }

    ASSERT_TRUE(FPlatformFile::FileExists(CachePath));

    {
        TUniquePtr<IRHIDevice> Reloaded = CreateVulkanRHIDevice(MakeTestCreateInfo(CachePath));
        ASSERT_NE(Reloaded, nullptr);
        EXPECT_GT(Reloaded->GetPipelineCacheSize(), 0u);
        EXPECT_TRUE(Reloaded->LoadPipelineCache(CachePath));

        TArray<uint8> Bytes;
        ASSERT_TRUE(FPlatformFile::ReadFile(CachePath, Bytes));
        ASSERT_GT(Bytes.Num(), 4);
        Bytes[0] ^= 0xFFu;
        ASSERT_TRUE(FPlatformFile::WriteFile(CachePath, Bytes));
        EXPECT_FALSE(Reloaded->LoadPipelineCache(CachePath));
        Bytes[0] ^= 0xFFu;
        Bytes.Last() ^= 0x01u;
        ASSERT_TRUE(FPlatformFile::WriteFile(CachePath, Bytes));
        EXPECT_FALSE(Reloaded->LoadPipelineCache(CachePath));
        Bytes.SetNum(8);
        ASSERT_TRUE(FPlatformFile::WriteFile(CachePath, Bytes));
        EXPECT_FALSE(Reloaded->LoadPipelineCache(CachePath));
        EXPECT_EQ(Reloaded->GetValidationErrorCount(), 0u);
    }

    FPlatformFile::RemoveFile(CachePath);
}

TEST(VulkanRHITests, PipelineCacheLogsNoneLoadedAndRejected) {
    const LString CachePath = FPlatformFile::CombinePaths(
        FPlatformFile::GetTempDirectory(), "lsg_test_pipeline_logs.cache");
    FPlatformFile::RemoveFile(CachePath);
    FScopedPipelineCacheLogCapture Capture;
    {
        auto Device = CreateVulkanRHIDevice(MakeTestCreateInfo(CachePath));
        ASSERT_NE(Device, nullptr);
        ASSERT_EQ(PipelineCacheLogs.size(), 1u);
        EXPECT_EQ(PipelineCacheLogs.back(), "Pipeline cache: none");
        ASSERT_TRUE(Device->SavePipelineCache(CachePath));
    }
    TArray<uint8> SavedBytes;
    ASSERT_TRUE(FPlatformFile::ReadFile(CachePath, SavedBytes));
    // Version 3 envelope: seven uint32 fields, a 16-byte UUID, then payload size.
    // A driver's live cache size query can differ from its persisted payload size.
    constexpr size_t PayloadSizeOffset = 7 * sizeof(uint32) + 16;
    ASSERT_GE(static_cast<size_t>(SavedBytes.Num()), PayloadSizeOffset + sizeof(uint32));
    uint32 SavedPayloadSize = 0;
    std::memcpy(&SavedPayloadSize, SavedBytes.GetData() + PayloadSizeOffset, sizeof(uint32));
    ASSERT_GT(SavedPayloadSize, 0u);
    {
        PipelineCacheLogs.clear();
        auto Device = CreateVulkanRHIDevice(MakeTestCreateInfo(CachePath));
        ASSERT_NE(Device, nullptr);
        ASSERT_EQ(PipelineCacheLogs.size(), 1u);
        EXPECT_EQ(PipelineCacheLogs.back(),
                  "Pipeline cache: loaded " + std::to_string(SavedPayloadSize) + " B");
        SavedBytes[0] ^= 0xFFu;
        ASSERT_TRUE(FPlatformFile::WriteFile(CachePath, SavedBytes));
        PipelineCacheLogs.clear();
        EXPECT_FALSE(Device->LoadPipelineCache(CachePath));
        ASSERT_EQ(PipelineCacheLogs.size(), 1u);
        EXPECT_EQ(PipelineCacheLogs.back().find("Pipeline cache: rejected (envelope mismatch"), 0u);
        SavedBytes.SetNum(8);
        ASSERT_TRUE(FPlatformFile::WriteFile(CachePath, SavedBytes));
        PipelineCacheLogs.clear();
        EXPECT_FALSE(Device->LoadPipelineCache(CachePath));
        ASSERT_EQ(PipelineCacheLogs.size(), 1u);
        EXPECT_EQ(PipelineCacheLogs.back(), "Pipeline cache: rejected (invalid file size)");
        EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
    }
    FPlatformFile::RemoveFile(CachePath);
}

TEST(VulkanRHITests, RenderGraphLitTexturedCubeWithTimestampsAndPreRotation) {
    ASSERT_TRUE(IsVulkan11Available());

    TUniquePtr<IRHIDevice> Device = CreateVulkanRHIDevice(MakeTestCreateInfo());
    ASSERT_NE(Device, nullptr);

    constexpr uint32 Width = 128;
    constexpr uint32 Height = 128;
    TUniquePtr<IRHITexture> ColorTarget = Device->CreateTexture(FTextureDesc{
        Width, Height, 1, EPixelFormat::R8G8B8A8_UNORM,
        ETextureUsage::ColorAttachment | ETextureUsage::TransferSrc, "OffscreenCubeColor"});
    TUniquePtr<IRHIBuffer> Readback = Device->CreateBuffer(
        FBufferDesc{Width * Height * 4u, EBufferUsage::TransferDst, true, "OffscreenCubeReadback"});
    ASSERT_NE(ColorTarget, nullptr);
    ASSERT_NE(Readback, nullptr);

    FLitCubeRenderer Renderer;
    ASSERT_TRUE(Renderer.Initialize(*Device, EPixelFormat::R8G8B8A8_UNORM));

    const ERHISurfaceTransform Transforms[2] = {ERHISurfaceTransform::Identity,
                                                ERHISurfaceTransform::Rotate90};
    for (int32 PassIdx = 0; PassIdx < 2; ++PassIdx) {
        TUniquePtr<IRHICommandList> Cmd = Device->CreateCommandList(EQueueType::Graphics);
        TUniquePtr<IRHIFence> Fence = Device->CreateFence(false);
        ASSERT_TRUE(Cmd->Begin());
        ASSERT_TRUE(Renderer.RenderFrame(*Device, *Cmd, ColorTarget.get(),
                                         EResourceState::Undefined, EResourceState::TransferSrc,
                                         Width, Height, Width, Height, Transforms[PassIdx], 0.6f,
                                         static_cast<uint32>(PassIdx), true));
        Cmd->CopyTextureToBuffer(ColorTarget.get(), Readback.get(), 0);
        ASSERT_TRUE(Cmd->End());
        ASSERT_TRUE(Device->Submit(Cmd.get(), Fence.get()));
        ASSERT_TRUE(Fence->Wait());

        const FRGCompileStats& Stats = Renderer.GetLastGraphStats();
        EXPECT_EQ(Stats.ExecutedPasses, 3u);
        EXPECT_GE(Stats.SynthesizedBarriers, 2u);

        const auto* Pixels = static_cast<const uint8*>(Readback->Map());
        ASSERT_NE(Pixels, nullptr);
        const uint8 ClearR = Pixels[0];
        const uint8 ClearG = Pixels[1];
        const uint8 ClearB = Pixels[2];

        uint32 ShadedCubePixels = 0;
        for (uint32 I = 0; I < Width * Height; ++I) {
            const uint8 R = Pixels[I * 4 + 0];
            const uint8 G = Pixels[I * 4 + 1];
            const uint8 B = Pixels[I * 4 + 2];
            if (R != ClearR || G != ClearG || B != ClearB) {
                ++ShadedCubePixels;
            }
        }
        Readback->Unmap();
        EXPECT_GT(ShadedCubePixels, 400u);

        if (Device->GetCapabilities().bSupportsTimestamps) {
            TArray<uint64> Ticks;
            ASSERT_TRUE(Device->ResolveTimestamps(static_cast<uint32>(PassIdx) * 2, 2, Ticks));
            ASSERT_EQ(Ticks.Num(), 2);
            EXPECT_GE(Ticks[1], Ticks[0]);
        }
    }

    Renderer.Shutdown();
    EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
}

TEST(VulkanRHITests, TwoFrameSlotsReuseResourcesOnlyAfterTheirFences) {
    auto Device = CreateVulkanRHIDevice(MakeTestCreateInfo());
    ASSERT_NE(Device, nullptr);
    FLitCubeRenderer Renderer;
    ASSERT_TRUE(Renderer.Initialize(*Device, EPixelFormat::R8G8B8A8_UNORM));
    TUniquePtr<IRHITexture> Targets[2];
    TUniquePtr<IRHICommandList> Commands[2];
    TUniquePtr<IRHIFence> Fences[2];
    for (uint32 Slot = 0; Slot < 2; ++Slot) {
        Targets[Slot] = Device->CreateTexture({128, 96, 1, EPixelFormat::R8G8B8A8_UNORM,
                                              ETextureUsage::ColorAttachment, "FrameTarget"});
        Commands[Slot] = Device->CreateCommandList();
        Fences[Slot] = Device->CreateFence(true);
        ASSERT_NE(Targets[Slot], nullptr);
        ASSERT_NE(Commands[Slot], nullptr);
        ASSERT_NE(Fences[Slot], nullptr);
    }
    for (uint32 Frame = 0; Frame < 12; ++Frame) {
        const uint32 Slot = Frame % 2;
        ASSERT_TRUE(Fences[Slot]->Wait());
        if (Frame >= 2 && Device->GetCapabilities().bSupportsTimestamps) {
            TArray<uint64> Ticks;
            ASSERT_TRUE(Device->ResolveTimestamps(Slot * 2, 2, Ticks));
        }
        Fences[Slot]->Reset();
        ASSERT_TRUE(Commands[Slot]->Begin());
        ASSERT_TRUE(Renderer.RenderFrame(*Device, *Commands[Slot], Targets[Slot].get(),
            EResourceState::Undefined, EResourceState::ColorAttachment, 128, 96, 128, 96,
            ERHISurfaceTransform::Identity, static_cast<float>(Frame) * 0.04f, Slot));
        ASSERT_TRUE(Commands[Slot]->End());
        ASSERT_TRUE(Device->Submit(Commands[Slot].get(), Fences[Slot].get()));
    }
    Device->WaitIdle();
    Renderer.Shutdown();
    EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
}

TEST(VulkanRHITests, QueueSubmissionFenceReuseAndTransferReadback) {
    auto Device = CreateVulkanRHIDevice(MakeTestCreateInfo());
    ASSERT_NE(Device, nullptr);
    IRHIQueue* Queue = Device->GetQueue(EQueueType::Transfer);
    ASSERT_NE(Queue, nullptr);
    EXPECT_EQ(Queue->GetType(), EQueueType::Transfer);
    auto Source = Device->CreateBuffer({64, EBufferUsage::TransferSrc, true, "QueueSource"});
    auto Target = Device->CreateBuffer({64, EBufferUsage::TransferDst, true, "QueueTarget"});
    auto Cmd = Device->CreateCommandList(EQueueType::Transfer);
    auto Fence = Device->CreateFence(true);
    ASSERT_NE(Source, nullptr);
    ASSERT_NE(Target, nullptr);
    ASSERT_NE(Cmd, nullptr);
    ASSERT_NE(Fence, nullptr);
    EXPECT_TRUE(Fence->IsSignaled());
    for (uint32 Iteration = 0; Iteration < 3; ++Iteration) {
        const uint32 Value = 0xabcdef00u + Iteration;
        ASSERT_TRUE(Fence->Wait());
        Fence->Reset();
        EXPECT_FALSE(Fence->IsSignaled());
        EXPECT_FALSE(Fence->Wait(0));
        ASSERT_TRUE(Source->Update(&Value, sizeof(Value)));
        EXPECT_FALSE(Source->Update(&Value, 8, UINT64_MAX - 3));
        ASSERT_TRUE(Cmd->Begin());
        Cmd->CopyBuffer(Source.get(), Target.get(), sizeof(Value));
        ASSERT_TRUE(Cmd->End());
        EXPECT_FALSE(Device->GetQueue()->Submit(Cmd.get(), Fence.get()));
        ASSERT_TRUE(Queue->Submit(Cmd.get(), Fence.get()));
        ASSERT_TRUE(Fence->Wait());
        const void* Bytes = Target->Map();
        ASSERT_NE(Bytes, nullptr);
        uint32 Actual = 0;
        std::memcpy(&Actual, Bytes, sizeof(Actual));
        Target->Unmap();
        EXPECT_EQ(Actual, Value);
    }
    EXPECT_TRUE(Queue->WaitIdle());
    EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
}

TEST(VulkanRHITests, TransientAliasesRenderAndReadBackDistinctContents) {
    auto Device = CreateVulkanRHIDevice(MakeTestCreateInfo());
    ASSERT_NE(Device, nullptr);
    TUniquePtr<IRHIBuffer> Readbacks[3];
    FRenderGraph Graph;
    IRHITexture* Physical[3] = {};
    for (uint32 I = 0; I < 3; ++I) {
        Readbacks[I] = Device->CreateBuffer({16 * 16 * 4, EBufferUsage::TransferDst, true, "AliasReadback"});
        ASSERT_NE(Readbacks[I], nullptr);
        const auto Output = Graph.ImportBuffer("Output", Readbacks[I].get(), EResourceState::Undefined);
        const auto Texture = Graph.CreateTexture("Alias", {16, 16, 1, EPixelFormat::R8G8B8A8_UNORM,
            ETextureUsage::ColorAttachment | ETextureUsage::TransferSrc, "AliasColor"});
        Graph.AddPass("Clear", [=](FRGPassBuilder& B) {
            B.WriteTexture(Texture, EResourceState::ColorAttachment);
        }, [&, I, Texture](FRGPassContext& Context, IRHICommandList& Cmd) {
            Physical[I] = Context.GetTexture(Texture);
            FRHIRenderPassDesc Pass;
            Pass.Width = Pass.Height = 16;
            FRHIColorAttachment Color;
            Color.Texture = Physical[I];
            Color.ClearColor = FLinearColor(I == 0 ? 1.0f : 0.0f,
                                            I == 1 ? 1.0f : 0.0f,
                                            I == 2 ? 1.0f : 0.0f, 1.0f);
            Pass.ColorAttachments.Add(Color);
            Cmd.BeginRenderPass(Pass);
            Cmd.EndRenderPass();
        });
        Graph.AddPass("Readback", [=](FRGPassBuilder& B) {
            B.ReadTexture(Texture, EResourceState::TransferSrc);
            B.WriteBuffer(Output, EResourceState::TransferDst);
        }, [=](FRGPassContext& Context, IRHICommandList& Cmd) {
            Cmd.CopyTextureToBuffer(Context.GetTexture(Texture), Context.GetBuffer(Output));
        });
    }
    ASSERT_TRUE(Graph.Compile());
    EXPECT_EQ(Graph.GetStats().AliasedTransientBytes, 16u * 16u * 4u);
    auto Cmd = Device->CreateCommandList();
    auto Fence = Device->CreateFence();
    ASSERT_TRUE(Cmd->Begin());
    ASSERT_TRUE(Graph.Execute(*Device, *Cmd));
    ASSERT_TRUE(Cmd->End());
    ASSERT_TRUE(Device->Submit(Cmd.get(), Fence.get()));
    ASSERT_TRUE(Fence->Wait());
    EXPECT_EQ(Physical[0], Physical[1]);
    EXPECT_EQ(Physical[0], Physical[2]);
    for (uint32 I = 0; I < 3; ++I) {
        const auto* Bytes = static_cast<const uint8*>(Readbacks[I]->Map());
        ASSERT_NE(Bytes, nullptr);
        for (uint32 C = 0; C < 3; ++C) EXPECT_EQ(Bytes[C], I == C ? 255u : 0u);
        EXPECT_EQ(Bytes[3], 255u);
        Readbacks[I]->Unmap();
    }
    EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
}
