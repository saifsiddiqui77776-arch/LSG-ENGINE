#include "RuntimeShader.h"

#include <algorithm>
#include <memory>
#include <utility>
#include <glslang/Include/glslang_c_interface.h>
#include <glslang/Public/resource_limits_c.h>
#include <spirv_cross_c.h>

namespace {
struct FProcess {
    bool bValid = glslang_initialize_process() != 0;
    ~FProcess() { if (bValid) glslang_finalize_process(); }
};
// glslang global initialization and compilation are serialized, including synchronous callers.
std::mutex CompilerMutex;

std::string TypeAbi(spvc_compiler Compiler, spvc_type_id Id, unsigned Depth = 0) {
    if (Depth > 16) return "too-deep";
    const auto Type = spvc_compiler_get_type_handle(Compiler, Id);
    std::string Abi = std::to_string(spvc_type_get_basetype(Type)) + ":" +
        std::to_string(spvc_type_get_bit_width(Type)) + ":" +
        std::to_string(spvc_type_get_vector_size(Type)) + ":" +
        std::to_string(spvc_type_get_columns(Type));
    for (unsigned I = 0; I < spvc_type_get_num_array_dimensions(Type); ++I)
        Abi += "[" + std::to_string(spvc_type_get_array_dimension(Type, I)) + "]";
    Abi += ":stride=" + std::to_string(spvc_compiler_get_decoration(Compiler, Id, SpvDecorationArrayStride));
    if (spvc_type_get_basetype(Type) == SPVC_BASETYPE_SAMPLED_IMAGE) {
        Abi += "image:" + std::to_string(spvc_type_get_image_dimension(Type)) + ":" +
            std::to_string(spvc_type_get_image_arrayed(Type)) + ":" +
            std::to_string(spvc_type_get_image_is_depth(Type)) + ":" +
            std::to_string(spvc_type_get_image_multisampled(Type));
    }
    const auto Base = spvc_type_get_base_type_id(Type);
    for (unsigned I = 0; I < spvc_type_get_num_member_types(Type); ++I) {
        Abi += "{" + TypeAbi(Compiler, spvc_type_get_member_type(Type, I), Depth + 1);
        for (auto Decoration : {SpvDecorationOffset, SpvDecorationArrayStride,
                                SpvDecorationMatrixStride, SpvDecorationRowMajor})
            Abi += ":" + std::to_string(spvc_compiler_get_member_decoration(Compiler, Base, I, Decoration));
        Abi += "}";
    }
    return Abi;
}

bool Reflect(FShaderStageReflection& Out, std::string& Error) {
    spvc_context Raw = nullptr;
    if (spvc_context_create(&Raw) != SPVC_SUCCESS) { Error = "Cannot create SPIRV-Cross context"; return false; }
    const std::unique_ptr<spvc_context_s, decltype(&spvc_context_destroy)> Context(Raw, spvc_context_destroy);
    auto Ok = [&](spvc_result Result) {
        if (Result == SPVC_SUCCESS) return true;
        Error = spvc_context_get_last_error_string(Raw);
        return false;
    };
    spvc_parsed_ir Ir = nullptr;
    spvc_compiler Compiler = nullptr;
    spvc_resources Resources = nullptr;
    if (!Ok(spvc_context_parse_spirv(Raw, Out.Spirv.data(), Out.Spirv.size(), &Ir)) ||
        !Ok(spvc_context_create_compiler(Raw, SPVC_BACKEND_GLSL, Ir, SPVC_CAPTURE_MODE_TAKE_OWNERSHIP, &Compiler)) ||
        !Ok(spvc_compiler_create_shader_resources(Compiler, &Resources))) return false;
    for (auto Kind : {SPVC_RESOURCE_TYPE_UNIFORM_BUFFER, SPVC_RESOURCE_TYPE_SAMPLED_IMAGE,
                      SPVC_RESOURCE_TYPE_STORAGE_BUFFER, SPVC_RESOURCE_TYPE_PUSH_CONSTANT,
                      SPVC_RESOURCE_TYPE_STORAGE_IMAGE, SPVC_RESOURCE_TYPE_SEPARATE_IMAGE,
                      SPVC_RESOURCE_TYPE_SEPARATE_SAMPLERS, SPVC_RESOURCE_TYPE_SUBPASS_INPUT,
                      SPVC_RESOURCE_TYPE_ATOMIC_COUNTER}) {
        const spvc_reflected_resource* List = nullptr;
        size_t Count = 0;
        if (!Ok(spvc_resources_get_resource_list_for_type(Resources, Kind, &List, &Count))) return false;
        for (size_t I = 0; I < Count; ++I) {
            const auto& R = List[I];
            const auto Type = spvc_compiler_get_type_handle(Compiler, R.type_id);
            if (spvc_type_get_num_array_dimensions(Type)) { Error = "Descriptor arrays are unsupported"; return false; }
            if (Kind == SPVC_RESOURCE_TYPE_PUSH_CONSTANT) {
                size_t Size = 0;
                if (!Ok(spvc_compiler_get_declared_struct_size(Compiler,
                        spvc_compiler_get_type_handle(Compiler, R.base_type_id), &Size))) return false;
                if (Count != 1 || Size > 128 || Size == 0) { Error = "Unsupported push-constant range"; return false; }
                Out.PushSize = static_cast<uint32_t>(Size);
                Out.PushBlock = spvc_compiler_get_name(Compiler, R.base_type_id);
                Out.PushAbi = TypeAbi(Compiler, R.base_type_id);
                continue;
            }
            if (Kind != SPVC_RESOURCE_TYPE_UNIFORM_BUFFER && Kind != SPVC_RESOURCE_TYPE_SAMPLED_IMAGE &&
                Kind != SPVC_RESOURCE_TYPE_STORAGE_BUFFER) { Error = "Unsupported shader resource"; return false; }
            FShaderBindingReflection Binding;
            Binding.Name = R.name;
            Binding.Set = spvc_compiler_get_decoration(Compiler, R.id, SpvDecorationDescriptorSet);
            Binding.Binding = spvc_compiler_get_decoration(Compiler, R.id, SpvDecorationBinding);
            Binding.Kind = Kind == SPVC_RESOURCE_TYPE_UNIFORM_BUFFER ? 0 :
                           Kind == SPVC_RESOURCE_TYPE_SAMPLED_IMAGE ? 1 : 2;
            Binding.Abi = TypeAbi(Compiler, R.type_id);
            if (Binding.Set || Binding.Binding >= 8) { Error = "Only set zero and bindings 0..7 are supported"; return false; }
            Out.Bindings.push_back(std::move(Binding));
        }
    }
    spvc_compiler_options Options = nullptr;
    if (!Ok(spvc_compiler_create_compiler_options(Compiler, &Options)) ||
        !Ok(spvc_compiler_options_set_uint(Options, SPVC_COMPILER_OPTION_GLSL_VERSION, 320)) ||
        !Ok(spvc_compiler_options_set_bool(Options, SPVC_COMPILER_OPTION_GLSL_ES, SPVC_TRUE)) ||
        !Ok(spvc_compiler_options_set_bool(Options, SPVC_COMPILER_OPTION_GLSL_EMIT_PUSH_CONSTANT_AS_UNIFORM_BUFFER, SPVC_TRUE)) ||
        !Ok(spvc_compiler_options_set_bool(Options, SPVC_COMPILER_OPTION_FIXUP_DEPTH_CONVENTION, SPVC_TRUE)) ||
        !Ok(spvc_compiler_install_compiler_options(Compiler, Options))) return false;
    const char* Text = nullptr;
    if (!Ok(spvc_compiler_compile(Compiler, &Text))) return false;
    Out.Gles = Text;
    std::sort(Out.Bindings.begin(), Out.Bindings.end(), [](const auto& A, const auto& B) { return A.Binding < B.Binding; });
    return true;
}
}

bool CheckShaderBindings(const FShaderStageReflection& Vertex,
                         const FShaderStageReflection& Fragment, std::string& Error) {
    for (const auto* Stage : {&Vertex, &Fragment}) {
        for (size_t I = 0; I < Stage->Bindings.size(); ++I)
            for (size_t J = I + 1; J < Stage->Bindings.size(); ++J)
                if (Stage->Bindings[I].Set == Stage->Bindings[J].Set &&
                    Stage->Bindings[I].Binding == Stage->Bindings[J].Binding) {
                    Error = "Duplicate descriptor binding"; return false;
                }
    }
    for (const auto& A : Vertex.Bindings)
        for (const auto& B : Fragment.Bindings)
            if (A.Set == B.Set && A.Binding == B.Binding &&
                (A.Kind != B.Kind || A.Abi != B.Abi || A.Name != B.Name)) {
                Error = "Cross-stage descriptor ABI conflict at binding " + std::to_string(A.Binding);
                return false;
            }
    if (Vertex.PushSize && Fragment.PushSize &&
        (Vertex.PushSize != Fragment.PushSize || Vertex.PushAbi != Fragment.PushAbi)) {
        Error = "Cross-stage push-constant ABI conflict"; return false;
    }
    return true;
}

FShaderCompileResult CompileRuntimeShader(const std::string& Vertex, const std::string& Fragment) {
    FShaderCompileResult Out;
    if (Vertex.empty() || Fragment.empty() || Vertex.size() > 4 * 1024 * 1024 ||
        Fragment.size() > 4 * 1024 * 1024 || Vertex.find('\0') != std::string::npos || Fragment.find('\0') != std::string::npos) {
        Out.Error = "Shader source is empty, contains NUL or exceeds 4 MiB"; return Out;
    }
    const std::lock_guard Lock(CompilerMutex);
    static FProcess Process;
    if (!Process.bValid) { Out.Error = "glslang initialization failed"; return Out; }
    using FShaderPtr = std::unique_ptr<glslang_shader_t, decltype(&glslang_shader_delete)>;
    std::vector<FShaderPtr> Shaders;
    // glslang programs borrow their stage shaders; destroy the program first.
    const std::unique_ptr<glslang_program_t, decltype(&glslang_program_delete)> Program(glslang_program_create(), glslang_program_delete);
    if (!Program) { Out.Error = "Cannot allocate compiler program"; return Out; }
    constexpr int Messages = GLSLANG_MSG_SPV_RULES_BIT | GLSLANG_MSG_VULKAN_RULES_BIT;
    for (unsigned I = 0; I < 2; ++I) {
        glslang_input_t Input{};
        Input.language = GLSLANG_SOURCE_GLSL;
        Input.stage = I == 0 ? GLSLANG_STAGE_VERTEX : GLSLANG_STAGE_FRAGMENT;
        Input.client = GLSLANG_CLIENT_VULKAN;
        Input.client_version = GLSLANG_TARGET_VULKAN_1_1;
        Input.target_language = GLSLANG_TARGET_SPV;
        Input.target_language_version = GLSLANG_TARGET_SPV_1_3;
        Input.code = (I == 0 ? Vertex : Fragment).c_str();
        Input.default_version = 450;
        Input.default_profile = GLSLANG_CORE_PROFILE;
        Input.messages = static_cast<glslang_messages_t>(Messages);
        Input.resource = glslang_default_resource();
        FShaderPtr Shader(glslang_shader_create(&Input), glslang_shader_delete);
        if (!Shader) { Out.Error = "Cannot allocate compiler shader"; return Out; }
        if (!glslang_shader_preprocess(Shader.get(), &Input) || !glslang_shader_parse(Shader.get(), &Input)) {
            Out.Error = (I == 0 ? "Vertex: " : "Fragment: ") + std::string(glslang_shader_get_info_log(Shader.get())); return Out;
        }
        glslang_program_add_shader(Program.get(), Shader.get());
        Shaders.push_back(std::move(Shader));
    }
    if (!glslang_program_link(Program.get(), Messages)) {
        Out.Error = glslang_program_get_info_log(Program.get()); return Out;
    }
    for (unsigned I = 0; I < 2; ++I) {
        auto& Stage = I == 0 ? Out.Vertex : Out.Fragment;
        glslang_program_SPIRV_generate(Program.get(), I == 0 ? GLSLANG_STAGE_VERTEX : GLSLANG_STAGE_FRAGMENT);
        const auto Count = glslang_program_SPIRV_get_size(Program.get());
        if (!Count) { Out.Error = "SPIR-V generation failed"; return Out; }
        Stage.Spirv.resize(Count);
        glslang_program_SPIRV_get(Program.get(), Stage.Spirv.data());
        if (!Reflect(Stage, Out.Error)) return Out;
    }
    CheckShaderBindings(Out.Vertex, Out.Fragment, Out.Error);
    return Out;
}

FAsyncShaderCompiler::FAsyncShaderCompiler() : Worker(&FAsyncShaderCompiler::Run, this) {}
FAsyncShaderCompiler::~FAsyncShaderCompiler() {
    { const std::lock_guard Lock(Mutex); bStop = true; }
    Wake.notify_one();
    Worker.join();
}
uint64_t FAsyncShaderCompiler::Request(std::string Vertex, std::string Fragment) {
    const std::lock_guard Lock(Mutex);
    VertexSource = std::move(Vertex); FragmentSource = std::move(Fragment);
    ++Generation; bPending = true; bReady = false;
    Wake.notify_one();
    return Generation;
}
bool FAsyncShaderCompiler::Poll(FShaderCompileResult& Out) {
    const std::lock_guard Lock(Mutex);
    if (!bReady) return false;
    Out = std::move(Result); bReady = false;
    return true;
}
void FAsyncShaderCompiler::Run() {
    for (;;) {
        std::unique_lock Lock(Mutex);
        Wake.wait(Lock, [&] { return bStop || bPending; });
        if (bStop) return;
        auto Vertex = std::move(VertexSource); auto Fragment = std::move(FragmentSource);
        const auto Current = Generation; bPending = false;
        Lock.unlock();
        auto Compiled = CompileRuntimeShader(Vertex, Fragment); Compiled.Generation = Current;
        Lock.lock();
        if (!bStop && Current == Generation) { Result = std::move(Compiled); bReady = true; }
    }
}
