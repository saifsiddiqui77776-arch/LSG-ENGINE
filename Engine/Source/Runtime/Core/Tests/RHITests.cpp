#include <gtest/gtest.h>

#include "LitCubeScene.h"
#include "LitCubeShadersSpirv.h"
#include "RHICommandList.h"
#include "RHIDevice.h"
#include "RHIResources.h"
#include "RHITypes.h"
#include "RenderGraph.h"

namespace {

class FMockBuffer final : public IRHIBuffer {
public:
    explicit FMockBuffer(const FBufferDesc& InDesc) : Desc(InDesc) {}
    uint64 GetSize() const override { return Desc.Size; }
    EBufferUsage GetUsage() const override { return Desc.Usage; }
    bool IsHostVisible() const override { return Desc.bHostVisible; }
    void* Map() override { return nullptr; }
    void Unmap() override {}
    bool Update(const void*, uint64, uint64) override { return true; }

private:
    FBufferDesc Desc;
};

class FMockTexture final : public IRHITexture {
public:
    explicit FMockTexture(const FTextureDesc& InDesc) : Desc(InDesc) {}
    const FTextureDesc& GetDesc() const override { return Desc; }
    uint32 GetWidth() const override { return Desc.Width; }
    uint32 GetHeight() const override { return Desc.Height; }
    EPixelFormat GetFormat() const override { return Desc.Format; }

private:
    FTextureDesc Desc;
};

class FMockCommandList final : public IRHICommandList {
public:
    TArray<FRHIBarrier> RecordedBarriers;
    TArray<LString> Markers;

    bool Begin() override { return true; }
    bool End() override { return true; }
    void BeginRenderPass(const FRHIRenderPassDesc&) override {}
    void EndRenderPass() override {}
    void SetViewport(float, float, float, float, float, float) override {}
    void SetScissor(int32, int32, uint32, uint32) override {}
    void SetPipeline(IRHIPipeline*) override {}
    void BindDescriptorSet(IRHIPipelineLayout*, uint32, IRHIDescriptorSet*) override {}
    void SetPushConstants(IRHIPipelineLayout*, EShaderStageFlags, uint32, uint32,
                          const void*) override {}
    void BindVertexBuffer(uint32, IRHIBuffer*, uint64) override {}
    void BindIndexBuffer(IRHIBuffer*, EIndexType, uint64) override {}
    void Draw(uint32, uint32, uint32, uint32) override {}
    void DrawIndexed(uint32, uint32, uint32, int32, uint32) override {}
    void CopyBuffer(IRHIBuffer*, IRHIBuffer*, uint64, uint64, uint64) override {}
    void CopyBufferToTexture(IRHIBuffer*, IRHITexture*, uint32) override {}
    void CopyTextureToBuffer(IRHITexture*, IRHIBuffer*, uint32) override {}
    void ResourceBarrier(const FRHIBarrier* Barriers, uint32 Count) override {
        for (uint32 I = 0; I < Count; ++I) {
            RecordedBarriers.Add(Barriers[I]);
        }
    }
    void WriteTimestamp(uint32) override {}
    void BeginDebugMarker(const char* Name, const FLinearColor&) override {
        if (Name != nullptr) {
            Markers.Add(Name);
        }
    }
    void EndDebugMarker() override {}
    void InsertDebugMarker(const char*, const FLinearColor&) override {}
};

class FMockDevice final : public IRHIDevice {
public:
    uint32 CreatedTextureCount = 0;
    uint32 CreatedBufferCount = 0;

    ERHIBackend GetBackend() const override { return ERHIBackend::Null; }
    const FRHIDeviceCapabilities& GetCapabilities() const override { return Caps; }
    TUniquePtr<IRHIBuffer> CreateBuffer(const FBufferDesc& Desc) override {
        ++CreatedBufferCount;
        return MakeUnique<FMockBuffer>(Desc);
    }
    TUniquePtr<IRHITexture> CreateTexture(const FTextureDesc& Desc) override {
        ++CreatedTextureCount;
        return MakeUnique<FMockTexture>(Desc);
    }
    TUniquePtr<IRHISampler> CreateSampler(const FSamplerDesc&) override { return nullptr; }
    TUniquePtr<IRHIShader> CreateShader(const FShaderDesc&) override { return nullptr; }
    TUniquePtr<IRHIDescriptorSetLayout> CreateDescriptorSetLayout(
        const FRHIDescriptorSetLayoutDesc&) override {
        return nullptr;
    }
    TUniquePtr<IRHIDescriptorSet> CreateDescriptorSet(IRHIDescriptorSetLayout*) override {
        return nullptr;
    }
    void UpdateDescriptorSet(IRHIDescriptorSet*, const FRHIDescriptorWrite*, uint32) override {}
    TUniquePtr<IRHIPipelineLayout> CreatePipelineLayout(const FRHIPipelineLayoutDesc&) override {
        return nullptr;
    }
    TUniquePtr<IRHIPipeline> CreateGraphicsPipeline(const FPipelineDesc&) override {
        return nullptr;
    }
    TUniquePtr<IRHIFence> CreateFence(bool) override { return nullptr; }
    TUniquePtr<IRHISwapchain> CreateSwapchain(const FRHISwapchainDesc&) override { return nullptr; }
    TUniquePtr<IRHICommandList> CreateCommandList(EQueueType) override {
        return MakeUnique<FMockCommandList>();
    }
    bool Submit(IRHICommandList*, IRHIFence*) override { return true; }
    bool SubmitToSwapchain(IRHICommandList*, IRHISwapchain*, uint32) override { return true; }
    void WaitIdle() override {}
    bool ResolveTimestamps(uint32, uint32, TArray<uint64>&) override { return false; }
    bool SavePipelineCache(const LString&) const override { return false; }
    bool LoadPipelineCache(const LString&) override { return false; }
    uint64 GetPipelineCacheSize() const override { return 0; }
    uint32 GetValidationErrorCount() const override { return 0; }
    bool IsDeviceLost() const override { return false; }

private:
    FRHIDeviceCapabilities Caps;
};

}  // namespace

TEST(RHITypesTests, PixelFormatsAndASTCBlockSizes) {
    EXPECT_TRUE(IsASTCFormat(EPixelFormat::ASTC_4x4_UNORM));
    EXPECT_TRUE(IsASTCFormat(EPixelFormat::ASTC_4x4_SRGB));
    EXPECT_TRUE(IsASTCFormat(EPixelFormat::ASTC_6x6_SRGB));
    EXPECT_TRUE(IsASTCFormat(EPixelFormat::ASTC_8x8_UNORM));
    EXPECT_FALSE(IsASTCFormat(EPixelFormat::R8G8B8A8_SRGB));

    EXPECT_TRUE(IsDepthFormat(EPixelFormat::D24_UNORM_S8_UINT));
    EXPECT_TRUE(IsDepthFormat(EPixelFormat::D32_SFLOAT));
    EXPECT_FALSE(IsDepthFormat(EPixelFormat::R8G8B8A8_UNORM));

    EXPECT_TRUE(IsSRGBFormat(EPixelFormat::ASTC_4x4_SRGB));
    EXPECT_FALSE(IsSRGBFormat(EPixelFormat::ASTC_4x4_UNORM));

    uint32 BW = 0, BH = 0;
    GetFormatBlockExtent(EPixelFormat::ASTC_6x6_SRGB, BW, BH);
    EXPECT_EQ(BW, 6u);
    EXPECT_EQ(BH, 6u);
    EXPECT_EQ(GetFormatBytesPerBlock(EPixelFormat::ASTC_6x6_SRGB), 16u);
    EXPECT_EQ(ComputeImageDataSize(EPixelFormat::ASTC_4x4_SRGB, 5, 5), 64u);
    EXPECT_EQ(ComputeImageDataSize(EPixelFormat::ASTC_4x4_SRGB, 64, 64), 4096u);
    EXPECT_EQ(ComputeImageDataSize(EPixelFormat::R8G8B8A8_UNORM, 64, 64), 16384u);
}

TEST(RHITypesTests, ProceduralASTC4x4VoidExtentBlockHeader) {
    TArray<uint8> Blocks;
    GenerateCheckerASTC4x4(64, Blocks);
    ASSERT_EQ(Blocks.Num(), 4096);
    EXPECT_EQ(Blocks[0], 0xFC);
    EXPECT_EQ(Blocks[1], 0xFD);
    for (int32 I = 2; I < 8; ++I) {
        EXPECT_EQ(Blocks[I], 0xFF);
    }
}

TEST(RHITypesTests, PreRotationMatrixAndRotatedExtents) {
    uint32 PW = 0, PH = 0;
    ComputeRotatedSwapchainExtent(2400, 1080, ERHISurfaceTransform::Identity, PW, PH);
    EXPECT_EQ(PW, 2400u);
    EXPECT_EQ(PH, 1080u);

    ComputeRotatedSwapchainExtent(2400, 1080, ERHISurfaceTransform::Rotate90, PW, PH);
    EXPECT_EQ(PW, 1080u);
    EXPECT_EQ(PH, 2400u);

    ComputeRotatedSwapchainExtent(2400, 1080, ERHISurfaceTransform::Rotate180, PW, PH);
    EXPECT_EQ(PW, 2400u);
    EXPECT_EQ(PH, 1080u);

    ComputeRotatedSwapchainExtent(2400, 1080, ERHISurfaceTransform::Rotate270, PW, PH);
    EXPECT_EQ(PW, 1080u);
    EXPECT_EQ(PH, 2400u);

    const FMatrix R90 = ComputePreRotationMatrix(ERHISurfaceTransform::Rotate90);
    EXPECT_FLOAT_EQ(R90.Determinant3x3(), 1.0f);
    const FVector TopLeftRotated90 = R90.TransformPosition(FVector(-1.0f, 1.0f, 0.0f));
    EXPECT_NEAR(TopLeftRotated90.X, 1.0f, 1e-5f);
    EXPECT_NEAR(TopLeftRotated90.Y, 1.0f, 1e-5f);

    const FMatrix R270 = ComputePreRotationMatrix(ERHISurfaceTransform::Rotate270);
    EXPECT_FLOAT_EQ(R270.Determinant3x3(), 1.0f);
    const FVector TopRightRotated270 = R270.TransformPosition(FVector(1.0f, 1.0f, 0.0f));
    EXPECT_NEAR(TopRightRotated270.X, -1.0f, 1e-5f);
    EXPECT_NEAR(TopRightRotated270.Y, 1.0f, 1e-5f);
}

TEST(RHITypesTests, BuildTimeSpirvShadersValid) {
    constexpr uint32 SpirvMagic = 0x07230203u;
    const size_t VertWords = sizeof(kLitCubeVertSpirv) / sizeof(uint32);
    const size_t FragWords = sizeof(kLitCubeFragSpirv) / sizeof(uint32);
    ASSERT_GT(VertWords, 20u);
    ASSERT_GT(FragWords, 20u);
    EXPECT_EQ(kLitCubeVertSpirv[0], SpirvMagic);
    EXPECT_EQ(kLitCubeFragSpirv[0], SpirvMagic);
}

TEST(RenderGraphTests, TopologicalOrderDeadPassCullingAndBarriers) {
    FMockDevice Device;
    FMockCommandList Cmd;

    FTextureDesc BackDesc;
    BackDesc.Width = 128;
    BackDesc.Height = 128;
    BackDesc.Format = EPixelFormat::R8G8B8A8_UNORM;
    FMockTexture Backbuffer(BackDesc);

    FRenderGraph Graph;
    const FRGTextureHandle BackHandle = Graph.ImportTexture(
        "Backbuffer", &Backbuffer, EResourceState::Undefined, EResourceState::Present);

    FTextureDesc ShadowDesc;
    ShadowDesc.Width = 256;
    ShadowDesc.Height = 256;
    ShadowDesc.Format = EPixelFormat::D32_SFLOAT;
    ShadowDesc.Usage = ETextureUsage::DepthStencilAttachment | ETextureUsage::Sampled;
    const FRGTextureHandle ShadowMap = Graph.CreateTexture("ShadowMap", ShadowDesc);
    const FRGTextureHandle DeadTex = Graph.CreateTexture("DeadTex", ShadowDesc);

    TArray<LString> ExecutionOrder;

    // Declared before producer, must be reordered after ShadowPass.
    Graph.AddPass(
        "MainPass",
        [&](FRGPassBuilder& B) {
            B.ReadTexture(ShadowMap, EResourceState::DepthStencilRead);
            B.WriteTexture(BackHandle, EResourceState::ColorAttachment);
        },
        [&](FRGPassContext&, IRHICommandList&) { ExecutionOrder.Add("MainPass"); });

    Graph.AddPass(
        "UnusedPass",
        [&](FRGPassBuilder& B) { B.WriteTexture(DeadTex, EResourceState::DepthStencilWrite); },
        [&](FRGPassContext&, IRHICommandList&) { ExecutionOrder.Add("UnusedPass"); });

    Graph.AddPass(
        "ShadowPass",
        [&](FRGPassBuilder& B) { B.WriteTexture(ShadowMap, EResourceState::DepthStencilWrite); },
        [&](FRGPassContext&, IRHICommandList&) { ExecutionOrder.Add("ShadowPass"); });

    ASSERT_TRUE(Graph.Compile());
    const FRGCompileStats& Stats = Graph.GetStats();
    EXPECT_EQ(Stats.TotalPasses, 3u);
    EXPECT_EQ(Stats.ExecutedPasses, 2u);
    EXPECT_EQ(Stats.CulledPasses, 1u);

    ASSERT_TRUE(Graph.Execute(Device, Cmd));
    ASSERT_EQ(ExecutionOrder.Num(), 2);
    EXPECT_EQ(ExecutionOrder[0], LString("ShadowPass"));
    EXPECT_EQ(ExecutionOrder[1], LString("MainPass"));

    // Expected barriers:
    // ShadowMap: Undefined -> DepthStencilWrite -> DepthStencilRead
    // Backbuffer: Undefined -> ColorAttachment -> Present
    ASSERT_EQ(Cmd.RecordedBarriers.Num(), 4);
    EXPECT_EQ(Cmd.RecordedBarriers[0].After, EResourceState::DepthStencilWrite);
    EXPECT_EQ(Cmd.RecordedBarriers[1].After, EResourceState::DepthStencilRead);
    EXPECT_EQ(Cmd.RecordedBarriers[2].After, EResourceState::ColorAttachment);
    EXPECT_EQ(Cmd.RecordedBarriers[3].Texture, &Backbuffer);
    EXPECT_EQ(Cmd.RecordedBarriers[3].Before, EResourceState::ColorAttachment);
    EXPECT_EQ(Cmd.RecordedBarriers[3].After, EResourceState::Present);
}

TEST(RenderGraphTests, TransientResourceAliasingReusesDisjointMemory) {
    FMockDevice Device;
    FMockCommandList Cmd;

    FTextureDesc OutDesc;
    OutDesc.Width = 128;
    OutDesc.Height = 128;
    OutDesc.Format = EPixelFormat::R8G8B8A8_UNORM;
    FMockTexture Output(OutDesc);

    FTextureDesc TransDesc = OutDesc;
    TransDesc.Usage = ETextureUsage::ColorAttachment | ETextureUsage::Sampled;

    FRenderGraph Graph;
    const FRGTextureHandle OutHandle = Graph.ImportTexture(
        "Output", &Output, EResourceState::Undefined, EResourceState::Present);
    const FRGTextureHandle TexA = Graph.CreateTexture("TexA", TransDesc);
    const FRGTextureHandle TexB = Graph.CreateTexture("TexB", TransDesc);
    const FRGTextureHandle TexC = Graph.CreateTexture("TexC", TransDesc);

    IRHITexture* PtrA = nullptr;
    IRHITexture* PtrB = nullptr;
    IRHITexture* PtrC = nullptr;

    Graph.AddPass(
        "Pass0", [&](FRGPassBuilder& B) { B.WriteTexture(TexA, EResourceState::ColorAttachment); },
        [&](FRGPassContext& Ctx, IRHICommandList&) { PtrA = Ctx.GetTexture(TexA); });

    Graph.AddPass(
        "Pass1",
        [&](FRGPassBuilder& B) {
            B.ReadTexture(TexA, EResourceState::ShaderRead);
            B.WriteTexture(TexB, EResourceState::ColorAttachment);
        },
        [&](FRGPassContext& Ctx, IRHICommandList&) { PtrB = Ctx.GetTexture(TexB); });

    Graph.AddPass(
        "Pass2",
        [&](FRGPassBuilder& B) {
            B.ReadTexture(TexB, EResourceState::ShaderRead);
            B.WriteTexture(TexC, EResourceState::ColorAttachment);
        },
        [&](FRGPassContext& Ctx, IRHICommandList&) { PtrC = Ctx.GetTexture(TexC); });

    Graph.AddPass(
        "Pass3",
        [&](FRGPassBuilder& B) {
            B.ReadTexture(TexC, EResourceState::ShaderRead);
            B.WriteTexture(OutHandle, EResourceState::ColorAttachment);
        },
        [&](FRGPassContext&, IRHICommandList&) {});

    ASSERT_TRUE(Graph.Compile());
    const FRGCompileStats& Stats = Graph.GetStats();
    constexpr uint64 TexSize = 128u * 128u * 4u;
    EXPECT_EQ(Stats.TransientResourceCount, 3u);
    EXPECT_EQ(Stats.UnaliasedTransientBytes, 3u * TexSize);
    EXPECT_EQ(Stats.AliasedTransientBytes, 2u * TexSize);

    const auto* AllocA = Graph.FindTransientAllocation(TexA);
    const auto* AllocB = Graph.FindTransientAllocation(TexB);
    const auto* AllocC = Graph.FindTransientAllocation(TexC);
    ASSERT_NE(AllocA, nullptr);
    ASSERT_NE(AllocB, nullptr);
    ASSERT_NE(AllocC, nullptr);
    EXPECT_EQ(AllocA->OffsetBytes, 0u);
    EXPECT_EQ(AllocB->OffsetBytes, TexSize);
    EXPECT_EQ(AllocC->OffsetBytes, 0u);

    ASSERT_TRUE(Graph.Execute(Device, Cmd));
    EXPECT_EQ(Device.CreatedTextureCount, 2u);
    EXPECT_NE(PtrA, nullptr);
    EXPECT_NE(PtrB, nullptr);
    EXPECT_EQ(PtrA, PtrC);
    EXPECT_NE(PtrA, PtrB);
}
