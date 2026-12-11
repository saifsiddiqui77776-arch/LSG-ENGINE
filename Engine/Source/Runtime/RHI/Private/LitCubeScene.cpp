#include "LitCubeScene.h"

#include <cstring>

#include "LitCubeShadersSpirv.h"
#include "LitCubeShadersGles.h"
#include "Logging.h"
#include "Math/MathUtils.h"
#include "Math/Quat.h"

namespace {

void StoreTransposedMatrix(const FMatrix& M, float Out[16]) {
    const FMatrix T = M.GetTransposed();
    std::memcpy(Out, T.M, sizeof(float) * 16);
}

void WriteAstcVoidExtentBlock(uint8* Dst, uint8 R, uint8 G, uint8 B, uint8 A) {
    // Khronos ASTC LDR void-extent block mode (0x1FC) + D=0 + reserved=11 + all-1s extent.
    Dst[0] = 0xFC;
    Dst[1] = 0xFD;
    for (int32 I = 2; I < 8; ++I) {
        Dst[I] = 0xFF;
    }
    const uint16 R16 = static_cast<uint16>(R) * 257u;
    const uint16 G16 = static_cast<uint16>(G) * 257u;
    const uint16 B16 = static_cast<uint16>(B) * 257u;
    const uint16 A16 = static_cast<uint16>(A) * 257u;
    Dst[8] = static_cast<uint8>(R16 & 0xFFu);
    Dst[9] = static_cast<uint8>(R16 >> 8);
    Dst[10] = static_cast<uint8>(G16 & 0xFFu);
    Dst[11] = static_cast<uint8>(G16 >> 8);
    Dst[12] = static_cast<uint8>(B16 & 0xFFu);
    Dst[13] = static_cast<uint8>(B16 >> 8);
    Dst[14] = static_cast<uint8>(A16 & 0xFFu);
    Dst[15] = static_cast<uint8>(A16 >> 8);
}

void GetCheckerColor(uint32 BlockX, uint32 BlockY, uint32 BlocksPerSide, uint8& OutR, uint8& OutG,
                     uint8& OutB, uint8& OutA) {
    const bool bBorder =
        BlockX == 0 || BlockY == 0 || BlockX + 1 == BlocksPerSide || BlockY + 1 == BlocksPerSide;
    const bool bEven = ((BlockX + BlockY) & 1u) == 0u;
    if (bBorder) {
        OutR = 232;
        OutG = 125;
        OutB = 13;
        OutA = 255;
    } else if (bEven) {
        OutR = 32;
        OutG = 130;
        OutB = 225;
        OutA = 255;
    } else {
        OutR = 230;
        OutG = 235;
        OutB = 242;
        OutA = 255;
    }
}

}  // namespace

FMatrix ComputePreRotationMatrix(ERHISurfaceTransform Transform) {
    FMatrix R;
    switch (Transform) {
        case ERHISurfaceTransform::Rotate90:
            // Logical (x, y) -> Swapchain (+y, -x) in Y-up NDC.
            R.M[0][0] = 0.0f;
            R.M[0][1] = 1.0f;
            R.M[1][0] = -1.0f;
            R.M[1][1] = 0.0f;
            break;
        case ERHISurfaceTransform::Rotate180:
            R.M[0][0] = -1.0f;
            R.M[1][1] = -1.0f;
            break;
        case ERHISurfaceTransform::Rotate270:
            // Logical (x, y) -> Swapchain (-y, +x) in Y-up NDC.
            R.M[0][0] = 0.0f;
            R.M[0][1] = -1.0f;
            R.M[1][0] = 1.0f;
            R.M[1][1] = 0.0f;
            break;
        case ERHISurfaceTransform::Identity:
        default:
            break;
    }
    return R;
}

void ComputeRotatedSwapchainExtent(uint32 LogicalWidth, uint32 LogicalHeight,
                                   ERHISurfaceTransform Transform, uint32& OutPixelWidth,
                                   uint32& OutPixelHeight) {
    if (Transform == ERHISurfaceTransform::Rotate90 ||
        Transform == ERHISurfaceTransform::Rotate270) {
        OutPixelWidth = LogicalHeight;
        OutPixelHeight = LogicalWidth;
    } else {
        OutPixelWidth = LogicalWidth;
        OutPixelHeight = LogicalHeight;
    }
}

void BuildLitCubeGeometry(TArray<FLitCubeVertex>& OutVertices, TArray<uint32>& OutIndices) {
    OutVertices.Empty();
    OutIndices.Empty();

    struct FFaceSpec {
        float Normal[3];
        float P[4][3];
    };
    constexpr float H = 0.65f;
    static const FFaceSpec Faces[6] = {
        // +X front
        {{1.0f, 0.0f, 0.0f}, {{H, -H, -H}, {H, H, -H}, {H, H, H}, {H, -H, H}}},
        // -X back
        {{-1.0f, 0.0f, 0.0f}, {{-H, H, -H}, {-H, -H, -H}, {-H, -H, H}, {-H, H, H}}},
        // +Y right
        {{0.0f, 1.0f, 0.0f}, {{H, H, -H}, {-H, H, -H}, {-H, H, H}, {H, H, H}}},
        // -Y left
        {{0.0f, -1.0f, 0.0f}, {{-H, -H, -H}, {H, -H, -H}, {H, -H, H}, {-H, -H, H}}},
        // +Z top
        {{0.0f, 0.0f, 1.0f}, {{-H, -H, H}, {H, -H, H}, {H, H, H}, {-H, H, H}}},
        // -Z bottom
        {{0.0f, 0.0f, -1.0f}, {{-H, H, -H}, {H, H, -H}, {H, -H, -H}, {-H, -H, -H}}},
    };
    static constexpr float UVs[4][2] = {{0.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 0.0f}, {0.0f, 0.0f}};

    for (uint32 Face = 0; Face < 6; ++Face) {
        const uint32 Base = static_cast<uint32>(OutVertices.Num());
        for (uint32 Corner = 0; Corner < 4; ++Corner) {
            FLitCubeVertex V{};
            V.Position[0] = Faces[Face].P[Corner][0];
            V.Position[1] = Faces[Face].P[Corner][1];
            V.Position[2] = Faces[Face].P[Corner][2];
            V.Normal[0] = Faces[Face].Normal[0];
            V.Normal[1] = Faces[Face].Normal[1];
            V.Normal[2] = Faces[Face].Normal[2];
            V.TexCoord[0] = UVs[Corner][0];
            V.TexCoord[1] = UVs[Corner][1];
            OutVertices.Add(V);
        }
        OutIndices.Add(Base + 0);
        OutIndices.Add(Base + 1);
        OutIndices.Add(Base + 2);
        OutIndices.Add(Base + 0);
        OutIndices.Add(Base + 2);
        OutIndices.Add(Base + 3);
    }
}

void GenerateCheckerRGBA8(uint32 Size, TArray<uint8>& OutPixels) {
    OutPixels.Empty();
    if (Size == 0) {
        return;
    }
    const uint32 CellSize = Size >= 8 ? Size / 8 : 1;
    const uint32 BlocksPerSide = (Size + CellSize - 1) / CellSize;
    OutPixels.SetNum(static_cast<int32>(Size * Size * 4));
    for (uint32 Y = 0; Y < Size; ++Y) {
        for (uint32 X = 0; X < Size; ++X) {
            uint8 R = 0, G = 0, B = 0, A = 255;
            GetCheckerColor(X / CellSize, Y / CellSize, BlocksPerSide, R, G, B, A);
            const int32 Offset = static_cast<int32>((Y * Size + X) * 4);
            OutPixels[Offset + 0] = R;
            OutPixels[Offset + 1] = G;
            OutPixels[Offset + 2] = B;
            OutPixels[Offset + 3] = A;
        }
    }
}

void GenerateCheckerASTC4x4(uint32 Size, TArray<uint8>& OutBlocks) {
    OutBlocks.Empty();
    if (Size == 0 || (Size % 4) != 0) {
        return;
    }
    const uint32 BlocksPerSide = Size / 4;
    const uint32 GroupDiv = BlocksPerSide >= 8 ? BlocksPerSide / 8 : 1;
    const uint32 CellsPerSide = (BlocksPerSide + GroupDiv - 1) / GroupDiv;
    OutBlocks.SetNum(static_cast<int32>(BlocksPerSide * BlocksPerSide * 16));
    for (uint32 BY = 0; BY < BlocksPerSide; ++BY) {
        for (uint32 BX = 0; BX < BlocksPerSide; ++BX) {
            uint8 R = 0, G = 0, B = 0, A = 255;
            GetCheckerColor(BX / GroupDiv, BY / GroupDiv, CellsPerSide, R, G, B, A);
            const int32 Offset = static_cast<int32>((BY * BlocksPerSide + BX) * 16);
            WriteAstcVoidExtentBlock(OutBlocks.GetData() + Offset, R, G, B, A);
        }
    }
}

bool FLitCubeRenderer::Initialize(IRHIDevice& Device, EPixelFormat ColorFormat,
                                  EPixelFormat DepthFormat) {
    Shutdown();

    TArray<FLitCubeVertex> Vertices;
    TArray<uint32> Indices;
    BuildLitCubeGeometry(Vertices, Indices);
    IndexCount = static_cast<uint32>(Indices.Num());

    const uint64 VertexBytes = static_cast<uint64>(Vertices.Num()) * sizeof(FLitCubeVertex);
    const uint64 IndexBytes = static_cast<uint64>(Indices.Num()) * sizeof(uint32);

    constexpr uint32 TextureSize = 64;
    bUsingASTC = Device.GetCapabilities().bSupportsASTC_LDR;
    const EPixelFormat TextureFormat =
        bUsingASTC ? EPixelFormat::ASTC_4x4_SRGB : EPixelFormat::R8G8B8A8_SRGB;
    TArray<uint8> TextureData;
    if (bUsingASTC) {
        GenerateCheckerASTC4x4(TextureSize, TextureData);
    } else {
        GenerateCheckerRGBA8(TextureSize, TextureData);
    }

    FBufferDesc VertexStagingDesc;
    VertexStagingDesc.Size = VertexBytes;
    VertexStagingDesc.Usage = EBufferUsage::TransferSrc;
    VertexStagingDesc.bHostVisible = true;
    VertexStagingDesc.DebugName = "LitCubeVertexStaging";
    TUniquePtr<IRHIBuffer> VertexStaging = Device.CreateBuffer(VertexStagingDesc);

    FBufferDesc IndexStagingDesc;
    IndexStagingDesc.Size = IndexBytes;
    IndexStagingDesc.Usage = EBufferUsage::TransferSrc;
    IndexStagingDesc.bHostVisible = true;
    IndexStagingDesc.DebugName = "LitCubeIndexStaging";
    TUniquePtr<IRHIBuffer> IndexStaging = Device.CreateBuffer(IndexStagingDesc);

    FBufferDesc TextureStagingDesc;
    TextureStagingDesc.Size = static_cast<uint64>(TextureData.Num());
    TextureStagingDesc.Usage = EBufferUsage::TransferSrc;
    TextureStagingDesc.bHostVisible = true;
    TextureStagingDesc.DebugName = "LitCubeTextureStaging";
    TUniquePtr<IRHIBuffer> TextureStaging = Device.CreateBuffer(TextureStagingDesc);

    FBufferDesc VertexDesc;
    VertexDesc.Size = VertexBytes;
    VertexDesc.Usage = EBufferUsage::Vertex | EBufferUsage::TransferDst;
    VertexDesc.bHostVisible = false;
    VertexDesc.DebugName = "LitCubeVertices";
    VertexBuffer = Device.CreateBuffer(VertexDesc);

    FBufferDesc IndexDesc;
    IndexDesc.Size = IndexBytes;
    IndexDesc.Usage = EBufferUsage::Index | EBufferUsage::TransferDst;
    IndexDesc.bHostVisible = false;
    IndexDesc.DebugName = "LitCubeIndices";
    IndexBuffer = Device.CreateBuffer(IndexDesc);

    FTextureDesc TextureDesc;
    TextureDesc.Width = TextureSize;
    TextureDesc.Height = TextureSize;
    TextureDesc.MipLevels = 1;
    TextureDesc.Format = TextureFormat;
    TextureDesc.Usage = ETextureUsage::Sampled | ETextureUsage::TransferDst;
    TextureDesc.DebugName = "LitCubeAlbedo";
    AlbedoTexture = Device.CreateTexture(TextureDesc);

    if (!VertexStaging || !IndexStaging || !TextureStaging || !VertexBuffer || !IndexBuffer ||
        !AlbedoTexture) {
        LOG(LogRHI, Error, "FLitCubeRenderer failed to allocate geometry/texture buffers");
        Shutdown();
        return false;
    }

    if (!VertexStaging->Update(Vertices.GetData(), VertexBytes) ||
        !IndexStaging->Update(Indices.GetData(), IndexBytes) ||
        !TextureStaging->Update(TextureData.GetData(), static_cast<uint64>(TextureData.Num()))) {
        Shutdown();
        return false;
    }

    TUniquePtr<IRHICommandList> UploadCmd = Device.CreateCommandList(EQueueType::Graphics);
    TUniquePtr<IRHIFence> UploadFence = Device.CreateFence(false);
    if (!UploadCmd || !UploadFence || !UploadCmd->Begin()) {
        Shutdown();
        return false;
    }

    UploadCmd->BeginDebugMarker("LitCubeUpload", FLinearColor(0.2f, 0.8f, 0.4f, 1.0f));
    UploadCmd->CopyBuffer(VertexStaging.get(), VertexBuffer.get(), VertexBytes);
    UploadCmd->CopyBuffer(IndexStaging.get(), IndexBuffer.get(), IndexBytes);

    FRHIBarrier TexToDst;
    TexToDst.Texture = AlbedoTexture.get();
    TexToDst.Before = EResourceState::Undefined;
    TexToDst.After = EResourceState::TransferDst;
    UploadCmd->ResourceBarrier(&TexToDst, 1);

    UploadCmd->CopyBufferToTexture(TextureStaging.get(), AlbedoTexture.get(), 0);

    FRHIBarrier PostBarriers[3];
    PostBarriers[0].Buffer = VertexBuffer.get();
    PostBarriers[0].Before = EResourceState::TransferDst;
    PostBarriers[0].After = EResourceState::VertexBuffer;
    PostBarriers[1].Buffer = IndexBuffer.get();
    PostBarriers[1].Before = EResourceState::TransferDst;
    PostBarriers[1].After = EResourceState::IndexBuffer;
    PostBarriers[2].Texture = AlbedoTexture.get();
    PostBarriers[2].Before = EResourceState::TransferDst;
    PostBarriers[2].After = EResourceState::ShaderRead;
    UploadCmd->ResourceBarrier(PostBarriers, 3);
    UploadCmd->EndDebugMarker();

    if (!UploadCmd->End() || !Device.Submit(UploadCmd.get(), UploadFence.get()) ||
        !UploadFence->Wait()) {
        LOG(LogRHI, Error, "FLitCubeRenderer upload submission failed");
        Shutdown();
        return false;
    }

    FSamplerDesc SamplerDesc;
    SamplerDesc.MinFilter = EFilterMode::Linear;
    SamplerDesc.MagFilter = EFilterMode::Linear;
    SamplerDesc.MipFilter = EFilterMode::Linear;
    SamplerDesc.AddressU = EAddressMode::Repeat;
    SamplerDesc.AddressV = EAddressMode::Repeat;
    SamplerDesc.DebugName = "LitCubeSampler";
    AlbedoSampler = Device.CreateSampler(SamplerDesc);

    FShaderDesc VertDesc;
    VertDesc.Stage = EShaderStage::Vertex;
    VertDesc.SpirvWords = kLitCubeVertSpirv;
    VertDesc.WordCount = static_cast<uint32>(sizeof(kLitCubeVertSpirv) / sizeof(uint32));
    VertDesc.DebugName = "LitCube.vert";
    VertDesc.GlesSource = kLitCubeVertGlesSource;
    VertDesc.ResourceBindings = kLitCubeVertGlesBindings;
    VertDesc.ResourceBindingCount = kLitCubeVertGlesBindingCount;
    VertDesc.GlesPushConstantBlock = kLitCubeVertGlesPushBlock;
    VertexShader = Device.CreateShader(VertDesc);

    FShaderDesc FragDesc;
    FragDesc.Stage = EShaderStage::Fragment;
    FragDesc.SpirvWords = kLitCubeFragSpirv;
    FragDesc.WordCount = static_cast<uint32>(sizeof(kLitCubeFragSpirv) / sizeof(uint32));
    FragDesc.DebugName = "LitCube.frag";
    FragDesc.GlesSource = kLitCubeFragGlesSource;
    FragDesc.ResourceBindings = kLitCubeFragGlesBindings;
    FragDesc.ResourceBindingCount = kLitCubeFragGlesBindingCount;
    FragDesc.GlesPushConstantBlock = kLitCubeFragGlesPushBlock;
    FragmentShader = Device.CreateShader(FragDesc);

    FRHIDescriptorSetLayoutDesc LayoutDesc;
    LayoutDesc.DebugName = "LitCubeSetLayout";
    LayoutDesc.Bindings.Add(FRHIDescriptorBinding{0, EDescriptorType::UniformBuffer,
                                                  EShaderStageFlags::AllGraphics, 1});
    LayoutDesc.Bindings.Add(FRHIDescriptorBinding{1, EDescriptorType::CombinedImageSampler,
                                                  EShaderStageFlags::Fragment, 1});
    DescriptorSetLayout = Device.CreateDescriptorSetLayout(LayoutDesc);

    if (!AlbedoSampler || !VertexShader || !FragmentShader || !DescriptorSetLayout) {
        Shutdown();
        return false;
    }

    FRHIPipelineLayoutDesc PipeLayoutDesc;
    PipeLayoutDesc.DebugName = "LitCubePipelineLayout";
    PipeLayoutDesc.SetLayouts.Add(DescriptorSetLayout.get());
    PipeLayoutDesc.PushConstants.Add(
        FRHIPushConstantRange{EShaderStageFlags::Vertex, 0, sizeof(FLitCubePushConstants)});
    PipelineLayout = Device.CreatePipelineLayout(PipeLayoutDesc);
    if (!PipelineLayout) {
        Shutdown();
        return false;
    }

    for (uint32 I = 0; I < MaxFramesInFlight; ++I) {
        FBufferDesc UboDesc;
        UboDesc.Size = sizeof(FLitCubeUniforms);
        UboDesc.Usage = EBufferUsage::Uniform;
        UboDesc.bHostVisible = true;
        UboDesc.DebugName = "LitCubeUBO";
        UniformBuffers[I] = Device.CreateBuffer(UboDesc);
        DescriptorSets[I] = Device.CreateDescriptorSet(DescriptorSetLayout.get());
        if (!UniformBuffers[I] || !DescriptorSets[I]) {
            Shutdown();
            return false;
        }
        FRHIDescriptorWrite Writes[2];
        Writes[0].Binding = 0;
        Writes[0].Type = EDescriptorType::UniformBuffer;
        Writes[0].Buffer = UniformBuffers[I].get();
        Writes[0].BufferOffset = 0;
        Writes[0].BufferRange = sizeof(FLitCubeUniforms);
        Writes[1].Binding = 1;
        Writes[1].Type = EDescriptorType::CombinedImageSampler;
        Writes[1].Texture = AlbedoTexture.get();
        Writes[1].Sampler = AlbedoSampler.get();
        Device.UpdateDescriptorSet(DescriptorSets[I].get(), Writes, 2);
    }

    if (!EnsurePipeline(Device, ColorFormat, DepthFormat)) {
        Shutdown();
        return false;
    }

    bInitialized = true;
    return true;
}

bool FLitCubeRenderer::EnsurePipeline(IRHIDevice& Device, EPixelFormat ColorFormat,
                                      EPixelFormat DepthFormat) {
    if (Pipeline && TargetColorFormat == ColorFormat && TargetDepthFormat == DepthFormat) {
        return true;
    }
    auto Candidate = BuildPipeline(Device, VertexShader.get(), FragmentShader.get(), ColorFormat, DepthFormat);
    if (!Candidate) return false;
    auto CandidatePost = MakeUnique<FGlobalImagePass>();
    auto CandidateFullscreen = MakeUnique<FGlobalImagePass>();
    if (!CandidatePost->Initialize(Device, EGlobalShader::Post, ColorFormat) ||
        !CandidateFullscreen->Initialize(Device, EGlobalShader::Fullscreen, ColorFormat)) return false;
    if (Pipeline) Device.WaitIdle();
    Pipeline = std::move(Candidate);
    PostPass = std::move(CandidatePost);
    FullscreenPass = std::move(CandidateFullscreen);
    TargetColorFormat = ColorFormat;
    TargetDepthFormat = DepthFormat;
    return true;
}

TUniquePtr<IRHIPipeline> FLitCubeRenderer::BuildPipeline(IRHIDevice& Device, IRHIShader* Vertex,
                                                       IRHIShader* Fragment, EPixelFormat ColorFormat,
                                                       EPixelFormat DepthFormat) {

    FPipelineDesc PipeDesc;
    PipeDesc.VertexShader = Vertex;
    PipeDesc.FragmentShader = Fragment;
    PipeDesc.Layout = PipelineLayout.get();
    PipeDesc.VertexLayout.Stride = sizeof(FLitCubeVertex);
    PipeDesc.VertexLayout.Attributes.Add(FVertexAttribute{0, 0, 0, EVertexFormat::Float3});
    PipeDesc.VertexLayout.Attributes.Add(
        FVertexAttribute{1, 0, sizeof(float) * 3, EVertexFormat::Float3});
    PipeDesc.VertexLayout.Attributes.Add(
        FVertexAttribute{2, 0, sizeof(float) * 6, EVertexFormat::Float2});
    PipeDesc.ColorFormats.Add(ColorFormat);
    PipeDesc.DepthFormat = DepthFormat;
    PipeDesc.CullMode = ECullMode::Back;
    PipeDesc.FrontFace = EFrontFace::CounterClockwise;
    PipeDesc.bDepthTest = true;
    PipeDesc.bDepthWrite = true;
    PipeDesc.DepthCompare = ECompareOp::Less;
    PipeDesc.BlendMode = EBlendMode::Opaque;
    PipeDesc.DebugName = "LitCubePipeline";

    return Device.CreateGraphicsPipeline(PipeDesc);
}

bool FLitCubeRenderer::ReloadShaders(IRHIDevice& Device, const FShaderCompileResult& Compiled) {
    if (!bInitialized || !Compiled.IsValid()) return false;
    auto MakeShader = [&](const FShaderStageReflection& Stage, EShaderStage Kind) {
        std::vector<FRHIShaderResourceBinding> Bindings;
        for (const auto& Binding : Stage.Bindings)
            Bindings.push_back({Binding.Name.c_str(), Binding.Set, Binding.Binding,
                               static_cast<EDescriptorType>(Binding.Kind)});
        FShaderDesc Desc;
        Desc.Stage = Kind;
        Desc.SpirvWords = Stage.Spirv.data();
        Desc.WordCount = static_cast<uint32>(Stage.Spirv.size());
        Desc.GlesSource = Stage.Gles.c_str();
        Desc.ResourceBindings = Bindings.data();
        Desc.ResourceBindingCount = static_cast<uint32>(Bindings.size());
        Desc.GlesPushConstantBlock = Stage.PushBlock.c_str();
        Desc.DebugName = "LiveCubeShader";
        return Device.CreateShader(Desc);
    };
    auto Vertex = MakeShader(Compiled.Vertex, EShaderStage::Vertex);
    auto Fragment = MakeShader(Compiled.Fragment, EShaderStage::Fragment);
    if (!Vertex || !Fragment) return false;
    auto Candidate = BuildPipeline(Device, Vertex.get(), Fragment.get(), TargetColorFormat, TargetDepthFormat);
    if (!Candidate) return false;
    Device.WaitIdle();
    Pipeline = std::move(Candidate);
    VertexShader = std::move(Vertex);
    FragmentShader = std::move(Fragment);
    return true;
}

void FLitCubeRenderer::Shutdown() {
    bInitialized = false;
    for (uint32 I = 0; I < MaxFramesInFlight; ++I) {
        RenderGraphs[I].Reset();
        SceneColors[I].reset();
        PostColors[I].reset();
        DepthTextures[I].reset();
    }
    FullscreenPass.reset();
    PostPass.reset();
    LastGraphStats = {};
    Pipeline.reset();
    PipelineLayout.reset();
    for (uint32 I = 0; I < MaxFramesInFlight; ++I) {
        DescriptorSets[I].reset();
        UniformBuffers[I].reset();
    }
    DescriptorSetLayout.reset();
    FragmentShader.reset();
    VertexShader.reset();
    AlbedoSampler.reset();
    AlbedoTexture.reset();
    IndexBuffer.reset();
    VertexBuffer.reset();
}

bool FLitCubeRenderer::RenderFrame(IRHIDevice& Device, IRHICommandList& CommandList,
                                   IRHITexture* TargetColor, EResourceState InitialColorState,
                                   EResourceState FinalColorState, uint32 LogicalWidth,
                                   uint32 LogicalHeight, uint32 PixelWidth, uint32 PixelHeight,
                                   ERHISurfaceTransform PreTransform, float TimeSeconds,
                                   uint32 FrameSlot, bool bWriteTimestamps, bool bApplyPost) {
    if (!bInitialized || TargetColor == nullptr || LogicalWidth == 0 || LogicalHeight == 0 ||
        PixelWidth == 0 || PixelHeight == 0) {
        return false;
    }
    if (!EnsurePipeline(Device, TargetColor->GetFormat(), TargetDepthFormat)) {
        return false;
    }

    const uint32 Slot = FrameSlot % MaxFramesInFlight;

    // Spin the cube smoothly around Z and tilt around X/Y; camera sits at origin looking along +X.
    const FQuat RotZ = FQuat::FromAxisAngle(FVector(0.0f, 0.0f, 1.0f), TimeSeconds * 1.05f);
    const FQuat RotX = FQuat::FromAxisAngle(FVector(1.0f, 0.0f, 0.0f), TimeSeconds * 0.55f + 0.45f);
    const FQuat RotY = FQuat::FromAxisAngle(FVector(0.0f, 1.0f, 0.0f), 0.35f);
    const FMatrix Model =
        FMatrix::MakeTranslation(FVector(3.1f, 0.0f, 0.0f)) * FMatrix::MakeRotation(RotZ * RotX * RotY);
    const float Aspect = static_cast<float>(LogicalWidth) / static_cast<float>(LogicalHeight);
    const FMatrix ViewProj =
        FMatrix::MakePerspective(FMath::DegreesToRadians(52.0f), Aspect, 0.1f, 32.0f);
    const FMatrix PreRot = ComputePreRotationMatrix(PreTransform);

    FLitCubeUniforms Uniforms{};
    StoreTransposedMatrix(Model, Uniforms.Model);
    StoreTransposedMatrix(ViewProj, Uniforms.ViewProj);
    StoreTransposedMatrix(PreRot, Uniforms.PreRotation);
    const FVector LightDir = FVector(-0.55f, -0.45f, 0.75f).GetSafeNormal();
    Uniforms.LightDirection = FVector4(LightDir.X, LightDir.Y, LightDir.Z, 0.24f);
    Uniforms.LightColor = FVector4(1.0f, 0.96f, 0.90f, 0.38f);

    if (!UniformBuffers[Slot]->Update(&Uniforms, sizeof(Uniforms))) {
        return false;
    }

    // The caller waits for this slot's fence before reusing its UBO, graph or depth target.
    FRenderGraph& RenderGraph = RenderGraphs[Slot];
    RenderGraph.Reset();
    const FRGTextureHandle ColorHandle =
        RenderGraph.ImportTexture("FrameColor", TargetColor, InitialColorState, FinalColorState);
    FRGTextureHandle SceneHandle = ColorHandle;
    FRGTextureHandle PostHandle;
    if (bApplyPost) {
        const bool bNewColor = !SceneColors[Slot] || !PostColors[Slot] || SceneColors[Slot]->GetWidth() != PixelWidth ||
            SceneColors[Slot]->GetHeight() != PixelHeight ||
            SceneColors[Slot]->GetFormat() != TargetColor->GetFormat();
        if (bNewColor) {
            FTextureDesc Desc{PixelWidth, PixelHeight, 1, TargetColor->GetFormat(),
                ETextureUsage::ColorAttachment | ETextureUsage::Sampled, "SceneColor"};
            SceneColors[Slot] = Device.CreateTexture(Desc);
            Desc.DebugName = "PostColor";
            PostColors[Slot] = Device.CreateTexture(Desc);
        }
        if (!SceneColors[Slot] || !PostColors[Slot] ||
            !PostPass->Prepare(Device, SceneColors[Slot].get(), Slot) ||
            !FullscreenPass->Prepare(Device, PostColors[Slot].get(), Slot)) return false;
        const auto State = bNewColor ? EResourceState::Undefined : EResourceState::ShaderRead;
        SceneHandle = RenderGraph.ImportTexture("SceneColor", SceneColors[Slot].get(), State);
        PostHandle = RenderGraph.ImportTexture("PostColor", PostColors[Slot].get(), State);
    }

    FTextureDesc DepthDesc;
    DepthDesc.Width = PixelWidth;
    DepthDesc.Height = PixelHeight;
    DepthDesc.MipLevels = 1;
    DepthDesc.Format = TargetDepthFormat;
    DepthDesc.Usage = ETextureUsage::DepthStencilAttachment;
    DepthDesc.DebugName = "FrameDepth";
    bool bNewDepth = !DepthTextures[Slot] || DepthTextures[Slot]->GetWidth() != PixelWidth ||
                     DepthTextures[Slot]->GetHeight() != PixelHeight ||
                     DepthTextures[Slot]->GetFormat() != TargetDepthFormat;
    if (bNewDepth) DepthTextures[Slot] = Device.CreateTexture(DepthDesc);
    if (!DepthTextures[Slot]) return false;
    const FRGTextureHandle DepthHandle = RenderGraph.ImportTexture(
        "FrameDepth", DepthTextures[Slot].get(),
        bNewDepth ? EResourceState::Undefined : EResourceState::DepthStencilWrite);

    const bool bTimestamps = bWriteTimestamps && Device.GetCapabilities().bSupportsTimestamps;
    IRHIBuffer* VB = VertexBuffer.get();
    IRHIBuffer* IB = IndexBuffer.get();
    IRHIPipeline* Pipe = Pipeline.get();
    IRHIPipelineLayout* PipeLayout = PipelineLayout.get();
    IRHIDescriptorSet* DescSet = DescriptorSets[Slot].get();
    const uint32 NumIndices = IndexCount;

    RenderGraph.AddPass(
        "LitCubeMainPass",
        [&](FRGPassBuilder& Builder) {
            Builder.WriteTexture(SceneHandle, EResourceState::ColorAttachment);
            Builder.WriteTexture(DepthHandle, EResourceState::DepthStencilWrite);
            Builder.SetSideEffect(true);
        },
        [=](FRGPassContext& Ctx, IRHICommandList& Cmd) {
            if (bTimestamps) {
                Cmd.WriteTimestamp(Slot * 2);
            }
            FRHIRenderPassDesc RPDesc;
            RPDesc.Width = PixelWidth;
            RPDesc.Height = PixelHeight;
            RPDesc.DebugName = "LitCubeRenderPass";

            FRHIColorAttachment ColorAtt;
            ColorAtt.Texture = Ctx.GetTexture(SceneHandle);
            ColorAtt.LoadOp = ELoadOp::Clear;
            ColorAtt.StoreOp = EStoreOp::Store;
            ColorAtt.ClearColor = FLinearColor(0.06f, 0.09f, 0.15f, 1.0f);
            RPDesc.ColorAttachments.Add(ColorAtt);

            RPDesc.DepthAttachment.Texture = Ctx.GetTexture(DepthHandle);
            RPDesc.DepthAttachment.LoadOp = ELoadOp::Clear;
            RPDesc.DepthAttachment.StoreOp = EStoreOp::DontCare;
            RPDesc.DepthAttachment.ClearDepth = 1.0f;

            Cmd.BeginRenderPass(RPDesc);
            // Negative viewport height uses Vulkan 1.1 maintenance1 to keep +Y up in clip space.
            Cmd.SetViewport(0.0f, static_cast<float>(PixelHeight), static_cast<float>(PixelWidth),
                            -static_cast<float>(PixelHeight), 0.0f, 1.0f);
            Cmd.SetScissor(0, 0, PixelWidth, PixelHeight);
            Cmd.SetPipeline(Pipe);
            Cmd.BindDescriptorSet(PipeLayout, 0, DescSet);

            const FLitCubePushConstants Push{FVector4(1.0f, 1.0f, 1.0f, 1.0f)};
            Cmd.SetPushConstants(PipeLayout, EShaderStageFlags::Vertex, 0, sizeof(Push), &Push);
            Cmd.BindVertexBuffer(0, VB, 0);
            Cmd.BindIndexBuffer(IB, EIndexType::UInt32, 0);
            Cmd.DrawIndexed(NumIndices, 1, 0, 0, 0);
            Cmd.EndRenderPass();
            if (bTimestamps) {
                Cmd.WriteTimestamp(Slot * 2 + 1);
            }
        });

    if (bApplyPost) {
        auto* Post = PostPass.get();
        auto* Fullscreen = FullscreenPass.get();
        RenderGraph.AddPass("GlobalPostPass", [&](FRGPassBuilder& Builder) {
            Builder.ReadTexture(SceneHandle, EResourceState::ShaderRead);
            Builder.WriteTexture(PostHandle, EResourceState::ColorAttachment);
        }, [=](FRGPassContext& Context, IRHICommandList& Cmd) {
            Post->Draw(Cmd, Context.GetTexture(PostHandle), Slot);
        });
        RenderGraph.AddPass("GlobalFullscreenPass", [&](FRGPassBuilder& Builder) {
            Builder.ReadTexture(PostHandle, EResourceState::ShaderRead);
            Builder.WriteTexture(ColorHandle, EResourceState::ColorAttachment);
            Builder.SetSideEffect(true);
        }, [=](FRGPassContext& Context, IRHICommandList& Cmd) {
            Fullscreen->Draw(Cmd, Context.GetTexture(ColorHandle), Slot);
        });
    }

    if (!RenderGraph.Compile()) {
        return false;
    }
    LastGraphStats = RenderGraph.GetStats();
    return RenderGraph.Execute(Device, CommandList);
}
