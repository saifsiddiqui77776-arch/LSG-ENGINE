#pragma once

#include "RuntimeShader.h"
#include "RHIResources.h"

enum class EGlobalShader : uint8 { Fullscreen, UI, MeshBase, Post };

/** Owned compiler payload plus automatically merged descriptor/push layouts. */
struct FGlobalShaderProgram {
    FShaderCompileResult Compiled;
    FRHIDescriptorSetLayoutDesc DescriptorLayout;
    TArray<FRHIPushConstantRange> PushConstants;
};

bool BuildReflectedShaderLayout(const FShaderCompileResult& Compiled,
                                FRHIDescriptorSetLayoutDesc& Descriptors,
                                TArray<FRHIPushConstantRange>& PushConstants,
                                std::string& Error);
FGlobalShaderProgram CompileGlobalShader(EGlobalShader Shader);
