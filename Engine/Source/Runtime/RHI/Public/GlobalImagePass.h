#pragma once

#include "GlobalShaders.h"
#include "RHICommandList.h"
#include "RHIDevice.h"
#include "Templates/SmartPointers.h"

/** Fullscreen copy or exposure post pass. Caller owns barriers and waits before slot reuse. */
class FGlobalImagePass {
public:
    static constexpr uint32 MaxFramesInFlight = 2;

    bool Initialize(IRHIDevice& Device, EGlobalShader Kind, EPixelFormat Format);
    bool Prepare(IRHIDevice& Device, IRHITexture* Source, uint32 Slot, float Exposure = 1.0f);
    void Draw(IRHICommandList& Commands, IRHITexture* Target, uint32 Slot) const;

private:
    EGlobalShader ShaderKind = EGlobalShader::Fullscreen;
    TUniquePtr<IRHIShader> VertexShader;
    TUniquePtr<IRHIShader> FragmentShader;
    TUniquePtr<IRHIDescriptorSetLayout> DescriptorLayout;
    TUniquePtr<IRHIPipelineLayout> PipelineLayout;
    TUniquePtr<IRHISampler> Sampler;
    TUniquePtr<IRHIBuffer> Uniforms[MaxFramesInFlight];
    TUniquePtr<IRHIDescriptorSet> DescriptorSets[MaxFramesInFlight];
    TUniquePtr<IRHIPipeline> Pipeline;
};
