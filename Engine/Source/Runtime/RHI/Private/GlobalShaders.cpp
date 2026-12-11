#include "GlobalShaders.h"

#include "GlobalShaderSources.h"
#include "LitCubeShaderSources.h"

bool BuildReflectedShaderLayout(const FShaderCompileResult& Compiled,
                                FRHIDescriptorSetLayoutDesc& Descriptors,
                                TArray<FRHIPushConstantRange>& PushConstants,
                                std::string& Error) {
    Descriptors.Bindings.Empty(); PushConstants.Empty();
    if (!Compiled.IsValid()) { Error = Compiled.Error; return false; }
    if (!CheckShaderBindings(Compiled.Vertex, Compiled.Fragment, Error)) return false;
    FRHIDescriptorSetLayoutDesc Candidate;
    TArray<FRHIPushConstantRange> Push;
    for (unsigned I = 0; I < 2; ++I) {
        const auto& Stage = I == 0 ? Compiled.Vertex : Compiled.Fragment;
        const auto Visibility = I == 0 ? EShaderStageFlags::Vertex : EShaderStageFlags::Fragment;
        for (const auto& Binding : Stage.Bindings) {
            if (Binding.Set || Binding.Binding >= 8 || Binding.Kind > 2) {
                Error = "Unsupported reflected descriptor slot/type"; return false;
            }
            bool bFound = false;
            for (auto& Existing : Candidate.Bindings)
                if (Existing.Binding == Binding.Binding) {
                    Existing.Stages = Existing.Stages | Visibility; bFound = true;
                }
            if (!bFound) Candidate.Bindings.Add({Binding.Binding, static_cast<EDescriptorType>(Binding.Kind), Visibility, 1});
        }
        if (Stage.PushSize) {
            if (Stage.PushSize > 128 || Stage.PushSize % 4) { Error = "Unsupported reflected push range"; return false; }
            if (Push.Num()) Push[0].Stages = Push[0].Stages | Visibility;
            else Push.Add({Visibility, 0, Stage.PushSize});
        }
    }
    Descriptors = std::move(Candidate); PushConstants = std::move(Push);
    Error.clear();
    return true;
}

FGlobalShaderProgram CompileGlobalShader(EGlobalShader Shader) {
    const char* Vertex = kFullscreenVertexSource;
    const char* Fragment = kFullscreenFragmentSource;
    switch (Shader) {
        case EGlobalShader::Fullscreen: break;
        case EGlobalShader::UI: Vertex = kUIVertexSource; Fragment = kUIFragmentSource; break;
        case EGlobalShader::MeshBase: Vertex = kLitCubeVertexSource; Fragment = kLitCubeFragmentSource; break;
        case EGlobalShader::Post: Fragment = kPostFragmentSource; break;
    }
    FGlobalShaderProgram Program;
    Program.Compiled = CompileRuntimeShader(Vertex, Fragment);
    std::string Error;
    if (!BuildReflectedShaderLayout(Program.Compiled, Program.DescriptorLayout, Program.PushConstants, Error))
        Program.Compiled.Error = Error.empty() ? "Cannot construct reflected layout" : Error;
    return Program;
}
