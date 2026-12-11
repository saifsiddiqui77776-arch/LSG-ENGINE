#pragma once

#include "Containers/LString.h"
#include "RuntimeShader.h"

class IRHIDevice;
class FLitCubeRenderer;

/** Diagnostic live reload for expanded shader files; all public methods run on the game thread. */
class FLiveShaderReload {
public:
    void Initialize(const LString& Directory);
    void Tick(IRHIDevice& Device, FLitCubeRenderer& Renderer, double Seconds);
    const std::string& GetError() const { return Error; }
    uint64_t GetRevision() const { return Revision; }
private:
    FAsyncShaderCompiler Compiler;
    LString SourceDirectory;
    std::string LastVertex;
    std::string LastFragment;
    FShaderCompileResult Baseline;
    bool bBaselineReady = false;
    bool bInitialized = false;
    double NextScan = 0;
    uint64_t Revision = 0;
    std::string Error;
};
