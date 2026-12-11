#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

/** Owned compiler results, independent of graphics contexts and compiler lifetimes. */
struct FShaderBindingReflection {
    std::string Name;
    uint32_t Set = 0;
    uint32_t Binding = 0;
    uint32_t Kind = 0; // 0 UBO, 1 combined sampler, 2 SSBO (RHI descriptor order).
    std::string Abi;
    bool operator==(const FShaderBindingReflection&) const = default;
};
struct FShaderStageReflection {
    std::vector<uint32_t> Spirv;
    std::string Gles;
    std::vector<FShaderBindingReflection> Bindings;
    std::string PushBlock;
    std::string PushAbi;
    uint32_t PushSize = 0;
};
struct FShaderCompileResult {
    uint64_t Generation = 0;
    FShaderStageReflection Vertex;
    FShaderStageReflection Fragment;
    std::string Error;
    bool IsValid() const { return Error.empty() && !Vertex.Spirv.empty() && !Fragment.Spirv.empty(); }
};

/** Input is bounded, expanded GLSL 450; includes must be resolved by the source provider. */
FShaderCompileResult CompileRuntimeShader(const std::string& Vertex, const std::string& Fragment);
bool CheckShaderBindings(const FShaderStageReflection& Vertex,
                         const FShaderStageReflection& Fragment, std::string& Error);

/** One worker, one pending snapshot, one result. All methods except destruction are game-thread APIs. */
class FAsyncShaderCompiler {
public:
    FAsyncShaderCompiler();
    ~FAsyncShaderCompiler();
    FAsyncShaderCompiler(const FAsyncShaderCompiler&) = delete;
    FAsyncShaderCompiler& operator=(const FAsyncShaderCompiler&) = delete;
    uint64_t Request(std::string Vertex, std::string Fragment);
    bool Poll(FShaderCompileResult& Out);
private:
    void Run();
    std::mutex Mutex;
    std::condition_variable Wake;
    bool bStop = false;
    bool bPending = false;
    bool bReady = false;
    uint64_t Generation = 0;
    std::string VertexSource;
    std::string FragmentSource;
    FShaderCompileResult Result;
    std::thread Worker;
};
