#include "GlobalImagePass.h"

#include <cmath>
#include "Logging.h"

namespace {
TUniquePtr<IRHIShader> CreateStage(IRHIDevice& Device, const FShaderStageReflection& Stage,
                                  EShaderStage Kind) {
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
    Desc.DebugName = "GlobalImageShader";
    return Device.CreateShader(Desc);
}
}  // namespace

bool FGlobalImagePass::Initialize(IRHIDevice& Device, EGlobalShader Kind, EPixelFormat Format) {
    if (Pipeline || (Kind != EGlobalShader::Fullscreen && Kind != EGlobalShader::Post)) return false;
    auto Program = CompileGlobalShader(Kind);
    if (!Program.Compiled.IsValid()) {
        LOG(LogRHI, Error, "Global image shader compilation failed: %s", Program.Compiled.Error.c_str());
        return false;
    }
    ShaderKind = Kind;
    VertexShader = CreateStage(Device, Program.Compiled.Vertex, EShaderStage::Vertex);
    FragmentShader = CreateStage(Device, Program.Compiled.Fragment, EShaderStage::Fragment);
    DescriptorLayout = Device.CreateDescriptorSetLayout(Program.DescriptorLayout);
    if (!VertexShader || !FragmentShader || !DescriptorLayout) return false;
    FRHIPipelineLayoutDesc Layout;
    Layout.SetLayouts.Add(DescriptorLayout.get());
    Layout.PushConstants = Program.PushConstants;
    PipelineLayout = Device.CreatePipelineLayout(Layout);
    FSamplerDesc Sampling;
    Sampling.AddressU = Sampling.AddressV = EAddressMode::ClampToEdge;
    Sampler = Device.CreateSampler(Sampling);
    if (!PipelineLayout || !Sampler) return false;
    for (uint32 Slot = 0; Slot < MaxFramesInFlight; ++Slot) {
        DescriptorSets[Slot] = Device.CreateDescriptorSet(DescriptorLayout.get());
        if (!DescriptorSets[Slot]) return false;
        if (Kind == EGlobalShader::Post) {
            Uniforms[Slot] = Device.CreateBuffer({16, EBufferUsage::Uniform, true, "PostExposure"});
            if (!Uniforms[Slot]) return false;
        }
    }
    FPipelineDesc Desc;
    Desc.VertexShader = VertexShader.get();
    Desc.FragmentShader = FragmentShader.get();
    Desc.Layout = PipelineLayout.get();
    Desc.ColorFormats.Add(Format);
    Desc.CullMode = ECullMode::None;
    Desc.bDepthTest = Desc.bDepthWrite = false;
    Desc.DebugName = Kind == EGlobalShader::Post ? "GlobalPostPipeline" : "GlobalFullscreenPipeline";
    Pipeline = Device.CreateGraphicsPipeline(Desc);
    return Pipeline != nullptr;
}

bool FGlobalImagePass::Prepare(IRHIDevice& Device, IRHITexture* Source, uint32 Slot, float Exposure) {
    if (!Pipeline || !Source || Slot >= MaxFramesInFlight || !std::isfinite(Exposure) || Exposure < 0)
        return false;
    FRHIDescriptorWrite Writes[2];
    Writes[0].Binding = 0;
    Writes[0].Type = EDescriptorType::CombinedImageSampler;
    Writes[0].Texture = Source;
    Writes[0].Sampler = Sampler.get();
    uint32 Count = 1;
    if (ShaderKind == EGlobalShader::Post) {
        const float Values[4] = {Exposure, 0, 0, 0};
        if (!Uniforms[Slot]->Update(Values, sizeof(Values))) return false;
        Writes[1].Binding = 1;
        Writes[1].Type = EDescriptorType::UniformBuffer;
        Writes[1].Buffer = Uniforms[Slot].get();
        Writes[1].BufferRange = sizeof(Values);
        Count = 2;
    }
    Device.UpdateDescriptorSet(DescriptorSets[Slot].get(), Writes, Count);
    return true;
}

void FGlobalImagePass::Draw(IRHICommandList& Commands, IRHITexture* Target, uint32 Slot) const {
    FRHIRenderPassDesc Pass;
    Pass.Width = Target->GetWidth();
    Pass.Height = Target->GetHeight();
    Pass.DebugName = ShaderKind == EGlobalShader::Post ? "GlobalPostPass" : "GlobalFullscreenPass";
    FRHIColorAttachment Color;
    Color.Texture = Target;
    Color.LoadOp = ELoadOp::DontCare;
    Color.StoreOp = EStoreOp::Store;
    Pass.ColorAttachments.Add(Color);
    Commands.BeginRenderPass(Pass);
    // Texture UVs follow each backend's native image origin. A positive Vulkan viewport
    // copies row zero to row zero; GLES copies bottom row to bottom row.
    Commands.SetViewport(0, 0, static_cast<float>(Pass.Width), static_cast<float>(Pass.Height), 0, 1);
    Commands.SetScissor(0, 0, Pass.Width, Pass.Height);
    Commands.SetPipeline(Pipeline.get());
    Commands.BindDescriptorSet(PipelineLayout.get(), 0, DescriptorSets[Slot].get());
    Commands.Draw(3, 1, 0, 0);
    Commands.EndRenderPass();
}
