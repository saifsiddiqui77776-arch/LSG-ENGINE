#pragma once

#include "Containers/Array.h"
#include "CoreTypes.h"
#include "Math/Matrix.h"
#include "Math/Vector4.h"
#include "RHICommandList.h"
#include "RHIDevice.h"
#include "RHIResources.h"
#include "RHITypes.h"
#include "RenderGraph.h"
#include "RuntimeShader.h"
#include "GlobalImagePass.h"
#include "Templates/SmartPointers.h"

/** Vertex layout for the Phase 6 lit, textured cube. */
struct FLitCubeVertex {
    float Position[3];
    float Normal[3];
    float TexCoord[2];
};

/** Uniform buffer matching Engine/Shaders/LitCube.vert and LitCube.frag (column-major matrices). */
struct FLitCubeUniforms {
    float Model[16];
    float ViewProj[16];
    float PreRotation[16];
    FVector4 LightDirection;
    FVector4 LightColor;
};

/** Push-constant payload matching Engine/Shaders/LitCube.vert. */
struct FLitCubePushConstants {
    FVector4 TintColor;
};

/** Computes the clip-space pre-rotation matrix matching a swapchain surface transform. */
FMatrix ComputePreRotationMatrix(ERHISurfaceTransform Transform);

/** Computes physical swapchain pixel dimensions from logical display dimensions. */
void ComputeRotatedSwapchainExtent(uint32 LogicalWidth, uint32 LogicalHeight,
                                   ERHISurfaceTransform Transform, uint32& OutPixelWidth,
                                   uint32& OutPixelHeight);

/** Builds the 24-vertex, 36-index unit cube centered at the origin. */
void BuildLitCubeGeometry(TArray<FLitCubeVertex>& OutVertices, TArray<uint32>& OutIndices);

/** Generates a procedural Size x Size RGBA8 sRGB checkerboard texture. */
void GenerateCheckerRGBA8(uint32 Size, TArray<uint8>& OutPixels);

/**
 * Generates a Khronos-compliant ASTC 4x4 void-extent block checkerboard texture.
 * Size must be a non-zero multiple of 4.
 */
void GenerateCheckerASTC4x4(uint32 Size, TArray<uint8>& OutBlocks);

/**
 * Self-contained Phase 6 demo renderer that draws a lit, textured spinning cube
 * through FRenderGraph with GPU timestamps, debug markers, ASTC/RGBA textures and pre-rotation.
 */
class FLitCubeRenderer {
public:
    static constexpr uint32 MaxFramesInFlight = 2;

    FLitCubeRenderer() = default;
    ~FLitCubeRenderer() = default;
    FLitCubeRenderer(const FLitCubeRenderer&) = delete;
    FLitCubeRenderer& operator=(const FLitCubeRenderer&) = delete;

    bool Initialize(IRHIDevice& Device, EPixelFormat ColorFormat,
                    EPixelFormat DepthFormat = EPixelFormat::D32_SFLOAT);
    void Shutdown();

    /** All calls on game thread. Candidate creation is transactional; failure preserves current shaders. */
    bool ReloadShaders(IRHIDevice& Device, const FShaderCompileResult& Compiled);

    bool IsInitialized() const { return bInitialized; }
    bool UsesASTCTexture() const { return bUsingASTC; }
    EPixelFormat GetColorFormat() const { return TargetColorFormat; }
    EPixelFormat GetDepthFormat() const { return TargetDepthFormat; }

    bool RenderFrame(IRHIDevice& Device, IRHICommandList& CommandList, IRHITexture* TargetColor,
                     EResourceState InitialColorState, EResourceState FinalColorState,
                     uint32 LogicalWidth, uint32 LogicalHeight, uint32 PixelWidth,
                     uint32 PixelHeight, ERHISurfaceTransform PreTransform, float TimeSeconds,
                     uint32 FrameSlot, bool bWriteTimestamps = true, bool bApplyPost = true);

    const FRGCompileStats& GetLastGraphStats() const { return LastGraphStats; }

private:
    bool EnsurePipeline(IRHIDevice& Device, EPixelFormat ColorFormat, EPixelFormat DepthFormat);
    TUniquePtr<IRHIPipeline> BuildPipeline(IRHIDevice& Device, IRHIShader* Vertex,
                                         IRHIShader* Fragment, EPixelFormat ColorFormat,
                                         EPixelFormat DepthFormat);

    bool bInitialized = false;
    bool bUsingASTC = false;
    EPixelFormat TargetColorFormat = EPixelFormat::Unknown;
    EPixelFormat TargetDepthFormat = EPixelFormat::D32_SFLOAT;
    uint32 IndexCount = 0;

    TUniquePtr<IRHIBuffer> VertexBuffer;
    TUniquePtr<IRHIBuffer> IndexBuffer;
    TUniquePtr<IRHITexture> AlbedoTexture;
    TUniquePtr<IRHISampler> AlbedoSampler;
    TUniquePtr<IRHIShader> VertexShader;
    TUniquePtr<IRHIShader> FragmentShader;
    TUniquePtr<IRHIDescriptorSetLayout> DescriptorSetLayout;
    TUniquePtr<IRHIPipelineLayout> PipelineLayout;
    TUniquePtr<IRHIPipeline> Pipeline;
    TUniquePtr<IRHIBuffer> UniformBuffers[MaxFramesInFlight];
    TUniquePtr<IRHIDescriptorSet> DescriptorSets[MaxFramesInFlight];
    TUniquePtr<IRHITexture> DepthTextures[MaxFramesInFlight];
    TUniquePtr<IRHITexture> SceneColors[MaxFramesInFlight];
    TUniquePtr<IRHITexture> PostColors[MaxFramesInFlight];
    TUniquePtr<FGlobalImagePass> PostPass;
    TUniquePtr<FGlobalImagePass> FullscreenPass;
    FRenderGraph RenderGraphs[MaxFramesInFlight];
    FRGCompileStats LastGraphStats;
};
