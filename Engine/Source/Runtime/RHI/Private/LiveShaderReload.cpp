#include "LiveShaderReload.h"

#include "Files/PlatformFile.h"
#include "LitCubeScene.h"
#include "LitCubeShaderSources.h"
#include "Logging.h"

void FLiveShaderReload::Initialize(const LString& Directory) {
    SourceDirectory = Directory;
    bBaselineReady = false;
    bInitialized = true;
    Error.clear();
    LastVertex.clear(); LastFragment.clear();
    NextScan = 0;
    Revision = 0;
    if (!Directory.IsEmpty()) {
        const auto Vertex = FPlatformFile::CombinePaths(Directory, "LitCube.vert");
        const auto Fragment = FPlatformFile::CombinePaths(Directory, "LitCube.frag");
        if (!FPlatformFile::FileExists(Vertex)) FPlatformFile::WriteStringToFile(Vertex, kLitCubeVertexSource);
        if (!FPlatformFile::FileExists(Fragment)) FPlatformFile::WriteStringToFile(Fragment, kLitCubeFragmentSource);
    }
    Compiler.Request(kLitCubeVertexSource, kLitCubeFragmentSource);
}

void FLiveShaderReload::Tick(IRHIDevice& Device, FLitCubeRenderer& Renderer, double Seconds) {
    if (!bInitialized) return;
    FShaderCompileResult Result;
    if (Compiler.Poll(Result)) {
        if (!Result.IsValid()) Error = Result.Error;
        else if (!bBaselineReady) { Baseline = std::move(Result); bBaselineReady = true; }
        else {
            auto SameAbi = [](const auto& A, const auto& B) {
                return A.Bindings == B.Bindings && A.PushSize == B.PushSize && A.PushAbi == B.PushAbi;
            };
            if (!SameAbi(Result.Vertex, Baseline.Vertex) || !SameAbi(Result.Fragment, Baseline.Fragment))
                Error = "Live edit changes descriptor or push-constant ABI; previous pipeline retained";
            else if (!Renderer.ReloadShaders(Device, Result))
                Error = "GPU shader/pipeline creation failed; previous pipeline retained (see native log)";
            else { Error.clear(); ++Revision; LOG(LogRHI, Display, "Shader reload applied revision=%llu", static_cast<unsigned long long>(Revision)); }
        }
        if (!Error.empty()) LOG(LogRHI, Error, "Shader reload: %s", Error.c_str());
    }
    if (!bBaselineReady || SourceDirectory.IsEmpty() || Seconds < NextScan) return;
    NextScan = Seconds + 0.25;
    LString Vertex, Fragment;
    const auto VertexPath = FPlatformFile::CombinePaths(SourceDirectory, "LitCube.vert");
    const auto FragmentPath = FPlatformFile::CombinePaths(SourceDirectory, "LitCube.frag");
    if (FPlatformFile::FileSize(VertexPath) > 4 * 1024 * 1024 ||
        FPlatformFile::FileSize(FragmentPath) > 4 * 1024 * 1024 ||
        !FPlatformFile::ReadFileToString(VertexPath, Vertex) || !FPlatformFile::ReadFileToString(FragmentPath, Fragment)) {
        Error = "Cannot read shader files (limit 4 MiB each); previous pipeline retained";
        return;
    }
    if (LastVertex == *Vertex && LastFragment == *Fragment) return;
    LastVertex = *Vertex; LastFragment = *Fragment;
    Compiler.Request(LastVertex, LastFragment);
}
