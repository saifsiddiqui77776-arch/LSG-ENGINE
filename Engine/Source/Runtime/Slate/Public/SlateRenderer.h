#pragma once

#include "SlateBatcher.h"
#include "RHIDevice.h"
#include "RuntimeShader.h"

namespace LSG::Slate {
/** One retired frame at a time: wait its submission fence before Prepare or destruction. */
class FSlateRenderer {
public:
    /** Matches the shader array; 10 KiB chunks fit the GLES minimum uniform block. */
    static constexpr std::size_t InstancesPerChunk = 64;
    bool Initialize(IRHIDevice& Device, EPixelFormat Format);
    bool Prepare(IRHIDevice& Device, IRHICommandList& Commands, const FSlateBatchData& Data, const FSlateText& Text);
    void Draw(IRHICommandList& Commands, IRHITexture* Target, const FSlateBatchData& Data, bool bClear = true);
    static FShaderCompileResult CompileShaders();
private:
    TUniquePtr<IRHIShader> Vertex, Fragment;
    TUniquePtr<IRHIDescriptorSetLayout> SetLayout;
    TUniquePtr<IRHIPipelineLayout> Layout;
    TUniquePtr<IRHIPipeline> Pipeline;
    TUniquePtr<IRHIPipeline> StencilClear, StencilWrite, StencilTest;
    TUniquePtr<IRHITexture> Stencil;
    IRHIDevice* Owner = nullptr;
    TUniquePtr<IRHISampler> Sampler;
    TUniquePtr<IRHIBuffer> Instances;
    struct FPage {
        TUniquePtr<IRHITexture> Texture;
        TUniquePtr<IRHIBuffer> Upload;
        std::vector<TUniquePtr<IRHIDescriptorSet>> Sets;
        std::uint64_t Revision = 0;
    };
    std::vector<FPage> Pages;
    FPage Brush;
    bool bGles = false;
};
} // namespace LSG::Slate
