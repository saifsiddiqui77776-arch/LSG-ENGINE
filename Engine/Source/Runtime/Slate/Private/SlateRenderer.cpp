#include "SlateRenderer.h"
#include "SlateShaderData.h"
#include "SlateIcons.h"

namespace LSG::Slate {
namespace {
TUniquePtr<IRHIShader> Stage(IRHIDevice& D, const FShaderStageReflection& S, EShaderStage Kind) {
    std::vector<FRHIShaderResourceBinding> Bindings;
    for (const auto& B : S.Bindings) Bindings.push_back({B.Name.c_str(), B.Set, B.Binding, static_cast<EDescriptorType>(B.Kind)});
    FShaderDesc Desc; Desc.Stage = Kind; Desc.SpirvWords = S.Spirv.data(); Desc.WordCount = static_cast<uint32>(S.Spirv.size());
    Desc.GlesSource = S.Gles.c_str(); Desc.ResourceBindings = Bindings.data(); Desc.ResourceBindingCount = static_cast<uint32>(Bindings.size());
    Desc.GlesPushConstantBlock = S.PushBlock.c_str(); Desc.DebugName = "SlateShader"; return D.CreateShader(Desc);
}
}
FShaderCompileResult FSlateRenderer::CompileShaders() { return CompileRuntimeShader(kSlateVertex, kSlateFragment); }
bool FSlateRenderer::Initialize(IRHIDevice& D, EPixelFormat Format) {
    if (Pipeline) return false;
    auto Shader = CompileShaders();
    if (!Shader.IsValid()) { LOG(LogRHI, Error, "Slate shader: %s", Shader.Error.c_str()); return false; }
    bGles = D.GetBackend() == ERHIBackend::GLES; Owner = &D;
    Vertex = Stage(D, Shader.Vertex, EShaderStage::Vertex); Fragment = Stage(D, Shader.Fragment, EShaderStage::Fragment);
    FRHIDescriptorSetLayoutDesc Sets; Sets.Bindings.Add({0, EDescriptorType::UniformBuffer, EShaderStageFlags::Vertex, 1}); Sets.Bindings.Add({1, EDescriptorType::CombinedImageSampler, EShaderStageFlags::Fragment, 1});
    SetLayout = D.CreateDescriptorSetLayout(Sets);
    if (!Vertex || !Fragment || !SetLayout) return false;
    FRHIPipelineLayoutDesc L; L.SetLayouts.Add(SetLayout.get()); L.PushConstants.Add({EShaderStageFlags::Vertex, 0, 32}); Layout = D.CreatePipelineLayout(L);
    FSamplerDesc S; S.AddressU = S.AddressV = EAddressMode::ClampToEdge; Sampler = D.CreateSampler(S);
    if (!Layout || !Sampler) return false;
    FPipelineDesc P; P.VertexShader = Vertex.get(); P.FragmentShader = Fragment.get(); P.Layout = Layout.get(); P.ColorFormats.Add(Format);
    P.CullMode = ECullMode::None; P.bDepthTest = P.bDepthWrite = false; P.BlendMode = EBlendMode::AlphaBlend; P.DebugName = "SlateInstancedQuads"; P.DepthFormat = EPixelFormat::D24_UNORM_S8_UINT;
    Pipeline = D.CreateGraphicsPipeline(P);
    P.bStencilTest = true; P.bStencilReplace = true; P.bColorWrite = false; StencilClear = D.CreateGraphicsPipeline(P);
    P.StencilReference = 1; StencilWrite = D.CreateGraphicsPipeline(P);
    P.bStencilReplace = false; P.bColorWrite = true; P.StencilCompare = ECompareOp::Equal; StencilTest = D.CreateGraphicsPipeline(P);
    return Pipeline && StencilClear && StencilWrite && StencilTest;
}
bool FSlateRenderer::Prepare(IRHIDevice& D, IRHICommandList& Commands, const FSlateBatchData& Data, const FSlateText& Text) {
    if (!Pipeline || Owner != &D || Data.Instances.size() > FSlateBatcher::MaxInstances) return false;
    constexpr std::size_t ChunkBytes = InstancesPerChunk * sizeof(FSlateInstance);
    static_assert(sizeof(FSlateInstance) == 160 && ChunkBytes <= 16384 && ChunkBytes % 256 == 0);
    const auto Chunks = std::max<std::size_t>(1, (Data.Instances.size() + InstancesPerChunk - 1) / InstancesPerChunk);
    const bool bNewInstances = !Instances || Instances->GetSize() < Chunks * ChunkBytes;
    if (bNewInstances) Instances = D.CreateBuffer({Chunks * ChunkBytes, EBufferUsage::Uniform, true, "SlateInstances"});
    if (!Instances || (!Data.Instances.empty() && !Instances->Update(Data.Instances.data(), Data.Instances.size() * sizeof(FSlateInstance)))) return false;
    const auto Upload = [&](FPage& Page, const std::vector<std::uint8_t>& Pixels, unsigned Size, std::uint64_t Revision) {
        const bool bNew = !Page.Texture || Page.Texture->GetWidth() != Size;
        if (bNew) Page.Texture = D.CreateTexture({Size, Size, 1, EPixelFormat::R8G8B8A8_UNORM, ETextureUsage::Sampled | ETextureUsage::TransferDst, "SlateAtlas"});
        if (!Page.Texture) return false;
        if (bNew || Revision != Page.Revision) {
            Page.Upload = D.CreateBuffer({Pixels.size(), EBufferUsage::TransferSrc, true, "SlateAtlasUpload"});
            if (!Page.Upload || !Page.Upload->Update(Pixels.data(), Pixels.size())) return false;
            FRHIBarrier B{Page.Texture.get(), nullptr, bNew ? EResourceState::Undefined : EResourceState::ShaderRead, EResourceState::TransferDst}; Commands.ResourceBarrier(&B, 1);
            Commands.CopyBufferToTexture(Page.Upload.get(), Page.Texture.get()); B.Before = EResourceState::TransferDst; B.After = EResourceState::ShaderRead; Commands.ResourceBarrier(&B, 1); Page.Revision = Revision;
        }
        Page.Sets.resize(Chunks);
        for (std::size_t Chunk = 0; Chunk < Chunks; ++Chunk) {
            const bool bNewSet = !Page.Sets[Chunk];
            if (bNewSet) Page.Sets[Chunk] = D.CreateDescriptorSet(SetLayout.get());
            if (!Page.Sets[Chunk]) return false;
            if (!bNew && !bNewInstances && !bNewSet) continue;
            FRHIDescriptorWrite W[2]; W[0].Binding = 0; W[0].Type = EDescriptorType::UniformBuffer; W[0].Buffer = Instances.get(); W[0].BufferOffset = Chunk * ChunkBytes; W[0].BufferRange = ChunkBytes;
            W[1].Binding = 1; W[1].Type = EDescriptorType::CombinedImageSampler; W[1].Texture = Page.Texture.get(); W[1].Sampler = Sampler.get(); D.UpdateDescriptorSet(Page.Sets[Chunk].get(), W, 2);
        }
        return true;
    };
    static const auto BrushPixels = FSlateIcons::Rasterize();
    if (!Upload(Brush, BrushPixels, FSlateIcons::AtlasSize, 1)) return false;
    const auto& Atlas = Text.GetPages();
    if (Pages.size() != Atlas.size()) Pages.resize(Atlas.size());
    for (std::size_t I = 0; I < Atlas.size(); ++I) if (!Upload(Pages[I], Atlas[I].Pixels, Text.GetAtlasSize(), Atlas[I].Revision)) return false;
    return D.GetValidationErrorCount() == 0;
}
void FSlateRenderer::Draw(IRHICommandList& C, IRHITexture* Target, const FSlateBatchData& Data, bool bClear) {
    if (!Pipeline || !Target || !Instances) return;
    const bool bNewStencil = !Stencil || Stencil->GetWidth() != Target->GetWidth() || Stencil->GetHeight() != Target->GetHeight();
    if (bNewStencil) {
        Stencil = Owner->CreateTexture({Target->GetWidth(), Target->GetHeight(), 1, EPixelFormat::D24_UNORM_S8_UINT, ETextureUsage::DepthStencilAttachment, "SlateClipStencil"});
        if (!Stencil) return;
    }
    FRHIBarrier DepthBarrier{Stencil.get(), nullptr, bNewStencil ? EResourceState::Undefined : EResourceState::DepthStencilWrite, EResourceState::DepthStencilWrite}; C.ResourceBarrier(&DepthBarrier, 1);
    FRHIRenderPassDesc Pass; Pass.Width = Target->GetWidth(); Pass.Height = Target->GetHeight(); Pass.DebugName = "LSlate";
    Pass.DepthAttachment.Texture = Stencil.get(); Pass.DepthAttachment.LoadOp = ELoadOp::Clear;
    FRHIColorAttachment Color; Color.Texture = Target; Color.LoadOp = bClear ? ELoadOp::Clear : ELoadOp::Load; Color.ClearColor = FLinearColor(26.0f / 255, 26.0f / 255, 26.0f / 255, 1); Pass.ColorAttachments.Add(Color);
    C.BeginRenderPass(Pass); C.SetViewport(0, 0, static_cast<float>(Pass.Width), static_cast<float>(Pass.Height)); C.SetPipeline(Pipeline.get());
    struct FPush { float Viewport[4]; std::uint32_t Draw[4]; } Push{{static_cast<float>(Pass.Width), static_cast<float>(Pass.Height), bGles ? -1.0f : 1.0f, 0}, {0, 0, 0, 0}};
    for (const auto& Batch : Data.Batches) {
        if (Batch.Texture >= static_cast<int>(Pages.size())) continue;
        auto& Page = Batch.Texture < 0 ? Brush : Pages[static_cast<std::size_t>(Batch.Texture)];
        const int X = static_cast<int>(std::floor(std::clamp(Batch.Scissor.X, 0.0f, static_cast<float>(Pass.Width))));
        const int Y = static_cast<int>(std::floor(std::clamp(Batch.Scissor.Y, 0.0f, static_cast<float>(Pass.Height))));
        const int Right = static_cast<int>(std::ceil(std::clamp(Batch.Scissor.X + Batch.Scissor.W, 0.0f, static_cast<float>(Pass.Width))));
        const int Bottom = static_cast<int>(std::ceil(std::clamp(Batch.Scissor.Y + Batch.Scissor.H, 0.0f, static_cast<float>(Pass.Height))));
        if (Right <= X || Bottom <= Y) continue;
        C.SetScissor(X, Y, Right - X, Bottom - Y);
        for (std::size_t First = Batch.First, Remaining = Batch.Count; Remaining;) {
            const auto Chunk = First / InstancesPerChunk, Local = First % InstancesPerChunk;
            if (Chunk >= Page.Sets.size()) break;
            const auto Count = std::min(Remaining, InstancesPerChunk - Local);
            C.BindDescriptorSet(Layout.get(), 0, Page.Sets[Chunk].get());
            Push.Draw[0] = static_cast<std::uint32_t>(Local);
            if (Batch.MaskRadius > 0) {
                C.SetPipeline(StencilClear.get()); Push.Draw[1] = 1; C.SetPushConstants(Layout.get(), EShaderStageFlags::Vertex, 0, sizeof(Push), &Push); C.Draw(6);
                C.SetPipeline(StencilWrite.get()); Push.Draw[1] = 2; C.SetPushConstants(Layout.get(), EShaderStageFlags::Vertex, 0, sizeof(Push), &Push); C.Draw(6);
                C.SetPipeline(StencilTest.get());
            } else C.SetPipeline(Pipeline.get());
            Push.Draw[1] = 0; C.SetPushConstants(Layout.get(), EShaderStageFlags::Vertex, 0, sizeof(Push), &Push); C.Draw(6, static_cast<uint32>(Count));
            First += Count; Remaining -= Count;
        }
    }
    C.EndRenderPass();
}
} // namespace LSG::Slate
