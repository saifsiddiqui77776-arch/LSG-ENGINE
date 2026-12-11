#include <gtest/gtest.h>

#include <chrono>
#include <thread>
#include "Files/PlatformFile.h"
#include "GlobalShaders.h"
#include "RuntimeShader.h"
#include "ShaderProgramCache.h"

namespace {
constexpr const char* Vertex = R"(#version 450
layout(location=0) out vec2 UV;
void main() { UV=vec2(0.5); gl_Position=vec4(0.0,0.0,0.0,1.0); }
)";
constexpr const char* Fragment = R"(#version 450
layout(location=0) in vec2 UV;
layout(location=0) out vec4 Color;
void main() { Color=vec4(UV,0.0,1.0); }
)";
}

TEST(RuntimeShaderTests, CompilesLinksReflectsBothBackendsAndReportsRealErrors) {
    auto Good = CompileRuntimeShader(Vertex, Fragment);
    ASSERT_TRUE(Good.IsValid()) << Good.Error;
    EXPECT_EQ(Good.Vertex.Spirv[0], 0x07230203u);
    EXPECT_NE(Good.Fragment.Gles.find("#version 320 es"), std::string::npos);
    const auto Bad = CompileRuntimeShader(Vertex, "#version 450\nvoid main() { broken syntax; }");
    EXPECT_FALSE(Bad.IsValid());
    EXPECT_NE(Bad.Error.find("Fragment"), std::string::npos);
    EXPECT_FALSE(CompileRuntimeShader("", Fragment).IsValid());
    EXPECT_FALSE(CompileRuntimeShader(Vertex, std::string("a\0b", 3)).IsValid());
}

TEST(RuntimeShaderTests, CrossStageVaryingAndDescriptorAbiConflictsFail) {
    EXPECT_FALSE(CompileRuntimeShader(Vertex, R"(#version 450
layout(location=0) in vec3 UV;
layout(location=0) out vec4 Color;
void main() { Color=vec4(UV,1.0); }
)").IsValid());
    FShaderStageReflection V, F;
    V.Bindings.push_back({"Scene", 0, 0, 0, "mat4"});
    F.Bindings.push_back({"Scene", 0, 0, 0, "vec4"});
    std::string Error;
    EXPECT_FALSE(CheckShaderBindings(V, F, Error));
    F.Bindings[0].Abi = "mat4";
    EXPECT_TRUE(CheckShaderBindings(V, F, Error));
    V.Bindings.push_back(V.Bindings[0]);
    EXPECT_FALSE(CheckShaderBindings(V, F, Error));
}

TEST(RuntimeShaderTests, AsyncOnlyPublishesLatestGenerationAndSurvivesFailure) {
    FAsyncShaderCompiler Compiler;
    Compiler.Request(Vertex, "#version 450\ninvalid");
    const auto Latest = Compiler.Request(Vertex, Fragment);
    FShaderCompileResult Result;
    const auto Deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    bool bReceived = false;
    while (std::chrono::steady_clock::now() < Deadline) {
        if (Compiler.Poll(Result)) { bReceived = true; break; }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    ASSERT_TRUE(bReceived);
    EXPECT_EQ(Result.Generation, Latest);
    EXPECT_TRUE(Result.IsValid()) << Result.Error;
    EXPECT_FALSE(Compiler.Poll(Result));
}

TEST(RuntimeShaderTests, EveryGlobalProgramBuildsReflectedLayouts) {
    for (auto Kind : {EGlobalShader::Fullscreen, EGlobalShader::UI, EGlobalShader::MeshBase, EGlobalShader::Post}) {
        auto Program = CompileGlobalShader(Kind);
        ASSERT_TRUE(Program.Compiled.IsValid()) << Program.Compiled.Error;
        EXPECT_GT(Program.DescriptorLayout.Bindings.Num(), 0);
        if (Kind == EGlobalShader::MeshBase) {
            ASSERT_EQ(Program.DescriptorLayout.Bindings.Num(), 2);
            EXPECT_EQ(Program.DescriptorLayout.Bindings[0].Stages, EShaderStageFlags::AllGraphics);
            ASSERT_EQ(Program.PushConstants.Num(), 1);
            EXPECT_EQ(Program.PushConstants[0].Size, 16u);
            EXPECT_EQ(Program.Compiled.Vertex.PushBlock, "FDrawPushConstants");
        }
    }
}

TEST(RuntimeShaderTests, ProgramCacheRoundTripIdentityCorruptionAndTruncation) {
    const auto Path = FPlatformFile::CombinePaths(FPlatformFile::GetTempDirectory(), "LsgShaderCacheTest.bin");
    FShaderProgramCache Cache;
    Cache.Put("vendor/driver/source/layout", {7, {1, 2, 3, 4}});
    ASSERT_TRUE(Cache.Save(Path));
    FShaderProgramCache Reloaded;
    ASSERT_TRUE(Reloaded.Load(Path));
    ASSERT_NE(Reloaded.Find("vendor/driver/source/layout"), nullptr);
    EXPECT_EQ(Reloaded.Find("vendor/driver/source/layout")->Format, 7u);
    EXPECT_EQ(Reloaded.Find("vendor/other-driver/source/layout"), nullptr);
    EXPECT_EQ(Reloaded.Find("vendor/driver/new-source/layout"), nullptr);
    TArray<uint8> Bytes;
    ASSERT_TRUE(FPlatformFile::ReadFile(Path, Bytes));
    Bytes[Bytes.Num() - 5] ^= 1;
    ASSERT_TRUE(FPlatformFile::WriteFile(Path, Bytes));
    EXPECT_FALSE(Reloaded.Load(Path));
    EXPECT_EQ(Reloaded.Size(), 0u);
    ASSERT_TRUE(FPlatformFile::WriteFile(Path, Bytes.GetData(), 10));
    EXPECT_FALSE(Reloaded.Load(Path));
    FPlatformFile::RemoveFile(Path);
}
