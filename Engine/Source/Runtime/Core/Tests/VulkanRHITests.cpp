#include <gtest/gtest.h>

#include <cstring>

#include "Files/PlatformFile.h"
#include "LitCubeScene.h"
#include "RHICommandList.h"
#include "RHIDevice.h"
#include "RHIResources.h"
#include "RHITypes.h"
#include "RenderGraph.h"
#include "VulkanRHI.h"

namespace {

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
    if (!IsVulkan11Available()) {
        GTEST_SKIP() << "Vulkan 1.1 ICD not present on this host";
    }

    TUniquePtr<IRHIDevice> Device = CreateVulkanRHIDevice(MakeTestCreateInfo());
    ASSERT_NE(Device, nullptr);
    EXPECT_EQ(Device->GetBackend(), ERHIBackend::Vulkan);
    const FRHIDeviceCapabilities& Caps = Device->GetCapabilities();
    EXPECT_FALSE(Caps.DeviceName.IsEmpty());
    EXPECT_GE(Caps.ApiVersion, (1u << 22) | (1u << 12));
    EXPECT_TRUE(Caps.bSupportsPreRotation);
    EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
    EXPECT_FALSE(Device->IsDeviceLost());
}

TEST(VulkanRHITests, BufferTextureSamplerAndReadback) {
    if (!IsVulkan11Available()) {
        GTEST_SKIP() << "Vulkan 1.1 ICD not present on this host";
    }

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
    if (!IsVulkan11Available()) {
        GTEST_SKIP() << "Vulkan 1.1 ICD not present on this host";
    }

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
    if (!IsVulkan11Available()) {
        GTEST_SKIP() << "Vulkan 1.1 ICD not present on this host";
    }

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
        EXPECT_EQ(Reloaded->GetValidationErrorCount(), 0u);
    }

    FPlatformFile::RemoveFile(CachePath);
}

TEST(VulkanRHITests, RenderGraphLitTexturedCubeWithTimestampsAndPreRotation) {
    if (!IsVulkan11Available()) {
        GTEST_SKIP() << "Vulkan 1.1 ICD not present on this host";
    }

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
        EXPECT_EQ(Stats.ExecutedPasses, 1u);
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
            ASSERT_TRUE(Device->ResolveTimestamps(0, 2, Ticks));
            ASSERT_EQ(Ticks.Num(), 2);
            EXPECT_GE(Ticks[1], Ticks[0]);
        }
    }

    Renderer.Shutdown();
    EXPECT_EQ(Device->GetValidationErrorCount(), 0u);
}
