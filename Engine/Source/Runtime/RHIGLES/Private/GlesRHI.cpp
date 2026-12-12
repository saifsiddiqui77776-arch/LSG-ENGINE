#include "GlesRHI.h"
#include "ShaderProgramCache.h"

#include <EGL/egl.h>
#include <GLES3/gl32.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <limits>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

enum class EKind {
    Buffer,
    Texture,
    Sampler,
    Shader,
    SetLayout,
    Set,
    Layout,
    Pipeline,
    Fence,
    Commands,
    Swapchain
};

struct FState {
    EGLContext Context = eglGetCurrentContext();
    std::thread::id Thread = std::this_thread::get_id();
    std::unordered_map<const void*, EKind> Objects;
    FRHIDeviceCapabilities Caps;
    uint32 Errors = 0;
    uint32 PushBinding = 0;
    uint32 UniformAlignment = 1;
    uint32 StorageAlignment = 1;
    bool bLost = false;
    FShaderProgramCache ProgramCache;
    LString CachePath;

    bool Fail(const char* Message) {
        ++Errors;
        LOG(LogRHI, Error, "GLES RHI: %s", Message);
        return false;
    }
    bool Current() {
        return (Thread == std::this_thread::get_id() && Context == eglGetCurrentContext()) ||
               Fail("operation requires the owning thread and current EGL context");
    }
    bool Check() {
        bool bOk = true;
        for (GLenum Error = glGetError(); Error != GL_NO_ERROR; Error = glGetError()) {
            ++Errors;
            bOk = false;
            bLost |= Error == GL_CONTEXT_LOST;
            LOG(LogRHI, Error, "GLES RHI: GL error 0x%x", Error);
        }
        return bOk;
    }
};

template <typename Base, EKind KindValue>
struct TOwned : Base {
    static constexpr EKind Kind = KindValue;
    TSharedPtr<FState> State;
    explicit TOwned(TSharedPtr<FState> InState) : State(std::move(InState)) {
        State->Objects[this] = Kind;
    }
    ~TOwned() override { State->Objects.erase(this); }
};

template <typename T, typename Base>
T* As(Base* Pointer, const TSharedPtr<FState>& State) {
    const auto It = State->Objects.find(Pointer);
    if (It == State->Objects.end() || It->second != T::Kind) {
        State->Fail("foreign, expired or wrong-kind resource");
        return nullptr;
    }
    return static_cast<T*>(Pointer);
}

bool Range(uint64 Offset, uint64 Size, uint64 Total) {
    return Offset <= Total && Size <= Total - Offset;
}

struct FFormat {
    GLenum Internal = 0;
    GLenum External = 0;
    GLenum Type = 0;
};
FFormat Format(EPixelFormat Pixel) {
    switch (Pixel) {
        case EPixelFormat::R8G8B8A8_UNORM:
            return {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE};
        case EPixelFormat::R8G8B8A8_SRGB:
            return {GL_SRGB8_ALPHA8, GL_RGBA, GL_UNSIGNED_BYTE};
        case EPixelFormat::R16G16B16A16_SFLOAT:
            return {GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT};
        case EPixelFormat::R32_SFLOAT:
            return {GL_R32F, GL_RED, GL_FLOAT};
        case EPixelFormat::D16_UNORM:
            return {GL_DEPTH_COMPONENT16, GL_DEPTH_COMPONENT, GL_UNSIGNED_SHORT};
        case EPixelFormat::D24_UNORM_S8_UINT:
            return {GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8};
        case EPixelFormat::D32_SFLOAT:
            return {GL_DEPTH_COMPONENT32F, GL_DEPTH_COMPONENT, GL_FLOAT};
        case EPixelFormat::ASTC_4x4_UNORM:
            return {GL_COMPRESSED_RGBA_ASTC_4x4, 0, 0};
        case EPixelFormat::ASTC_4x4_SRGB:
            return {GL_COMPRESSED_SRGB8_ALPHA8_ASTC_4x4, 0, 0};
        case EPixelFormat::ASTC_6x6_UNORM:
            return {GL_COMPRESSED_RGBA_ASTC_6x6, 0, 0};
        case EPixelFormat::ASTC_6x6_SRGB:
            return {GL_COMPRESSED_SRGB8_ALPHA8_ASTC_6x6, 0, 0};
        case EPixelFormat::ASTC_8x8_UNORM:
            return {GL_COMPRESSED_RGBA_ASTC_8x8, 0, 0};
        case EPixelFormat::ASTC_8x8_SRGB:
            return {GL_COMPRESSED_SRGB8_ALPHA8_ASTC_8x8, 0, 0};
        default:
            return {};
    }
}

struct FBuffer final : TOwned<IRHIBuffer, EKind::Buffer> {
    FBufferDesc Desc;
    GLuint Handle = 0;
    bool bMapped = false;
    FBuffer(TSharedPtr<FState> InState, const FBufferDesc& InDesc)
        : TOwned(std::move(InState)), Desc(InDesc) {
        glGenBuffers(1, &Handle);
        glBindBuffer(GL_COPY_WRITE_BUFFER, Handle);
        glBufferData(GL_COPY_WRITE_BUFFER, static_cast<GLsizeiptr>(Desc.Size), nullptr,
                     GL_DYNAMIC_DRAW);
    }
    ~FBuffer() override {
        if (State->Current()) glDeleteBuffers(1, &Handle);
    }
    uint64 GetSize() const override { return Desc.Size; }
    EBufferUsage GetUsage() const override { return Desc.Usage; }
    bool IsHostVisible() const override { return Desc.bHostVisible; }
    void* Map() override {
        if (!State->Current() || !Desc.bHostVisible || bMapped) return nullptr;
        glBindBuffer(GL_COPY_WRITE_BUFFER, Handle);
        void* Data = glMapBufferRange(GL_COPY_WRITE_BUFFER, 0, static_cast<GLsizeiptr>(Desc.Size),
                                      GL_MAP_READ_BIT | GL_MAP_WRITE_BIT);
        bMapped = Data != nullptr;
        State->Check();
        return Data;
    }
    void Unmap() override {
        if (!State->Current() || !bMapped) return;
        glBindBuffer(GL_COPY_WRITE_BUFFER, Handle);
        if (glUnmapBuffer(GL_COPY_WRITE_BUFFER) != GL_TRUE)
            State->Fail("mapped buffer data invalidated");
        bMapped = false;
        State->Check();
    }
    bool Update(const void* Data, uint64 Size, uint64 Offset) override {
        if (!State->Current()) return false;
        if (!Data || !Desc.bHostVisible || bMapped || !Range(Offset, Size, Desc.Size))
            return State->Fail("invalid buffer update");
        glBindBuffer(GL_COPY_WRITE_BUFFER, Handle);
        glBufferSubData(GL_COPY_WRITE_BUFFER, static_cast<GLintptr>(Offset),
                        static_cast<GLsizeiptr>(Size), Data);
        return State->Check();
    }
};

struct FTexture final : TOwned<IRHITexture, EKind::Texture> {
    FTextureDesc Desc;
    GLuint Handle = 0;
    FTexture(TSharedPtr<FState> InState, const FTextureDesc& InDesc)
        : TOwned(std::move(InState)), Desc(InDesc) {
        glGenTextures(1, &Handle);
        glBindTexture(GL_TEXTURE_2D, Handle);
        glTexStorage2D(GL_TEXTURE_2D, Desc.MipLevels, Format(Desc.Format).Internal, Desc.Width,
                       Desc.Height);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, Desc.MipLevels - 1);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }
    ~FTexture() override {
        if (State->Current()) glDeleteTextures(1, &Handle);
    }
    const FTextureDesc& GetDesc() const override { return Desc; }
    uint32 GetWidth() const override { return Desc.Width; }
    uint32 GetHeight() const override { return Desc.Height; }
    EPixelFormat GetFormat() const override { return Desc.Format; }
};

GLint Address(EAddressMode Mode) {
    switch (Mode) {
        case EAddressMode::ClampToEdge:
            return GL_CLAMP_TO_EDGE;
        case EAddressMode::MirroredRepeat:
            return GL_MIRRORED_REPEAT;
        default:
            return GL_REPEAT;
    }
}

struct FSampler final : TOwned<IRHISampler, EKind::Sampler> {
    GLuint Handle = 0;
    FSampler(TSharedPtr<FState> InState, const FSamplerDesc& Desc) : TOwned(std::move(InState)) {
        glGenSamplers(1, &Handle);
        glSamplerParameteri(
            Handle, GL_TEXTURE_MIN_FILTER,
            Desc.MipFilter == EFilterMode::Linear
                ? (Desc.MinFilter == EFilterMode::Linear ? GL_LINEAR_MIPMAP_LINEAR
                                                         : GL_NEAREST_MIPMAP_LINEAR)
                : (Desc.MinFilter == EFilterMode::Linear ? GL_LINEAR_MIPMAP_NEAREST
                                                         : GL_NEAREST_MIPMAP_NEAREST));
        glSamplerParameteri(Handle, GL_TEXTURE_MAG_FILTER,
                            Desc.MagFilter == EFilterMode::Linear ? GL_LINEAR : GL_NEAREST);
        glSamplerParameteri(Handle, GL_TEXTURE_WRAP_S, Address(Desc.AddressU));
        glSamplerParameteri(Handle, GL_TEXTURE_WRAP_T, Address(Desc.AddressV));
        glSamplerParameteri(Handle, GL_TEXTURE_WRAP_R, Address(Desc.AddressW));
    }
    ~FSampler() override {
        if (State->Current()) glDeleteSamplers(1, &Handle);
    }
};

struct FBinding {
    std::string Name;
    uint32 Binding;
    EDescriptorType Type;
};
struct FShader final : TOwned<IRHIShader, EKind::Shader> {
    GLuint Handle = 0;
    EShaderStage Stage;
    std::vector<FBinding> Bindings;
    std::string PushBlock;
    std::string Source;
    FShader(TSharedPtr<FState> InState, const FShaderDesc& Desc)
        : TOwned(std::move(InState)), Stage(Desc.Stage), Source(Desc.GlesSource) {
        for (uint32 I = 0; I < Desc.ResourceBindingCount; ++I) {
            const auto& B = Desc.ResourceBindings[I];
            Bindings.push_back({B.Name, B.Binding, B.Type});
        }
        if (Desc.GlesPushConstantBlock) PushBlock = Desc.GlesPushConstantBlock;
        Handle =
            glCreateShader(Stage == EShaderStage::Vertex ? GL_VERTEX_SHADER : GL_FRAGMENT_SHADER);
        glShaderSource(Handle, 1, &Desc.GlesSource, nullptr);
        glCompileShader(Handle);
    }
    ~FShader() override {
        if (State->Current()) glDeleteShader(Handle);
    }
    EShaderStage GetStage() const override { return Stage; }
};

struct FSetLayout final : TOwned<IRHIDescriptorSetLayout, EKind::SetLayout> {
    FRHIDescriptorSetLayoutDesc Desc;
    FSetLayout(TSharedPtr<FState> InState, const FRHIDescriptorSetLayoutDesc& InDesc)
        : TOwned(std::move(InState)), Desc(InDesc) {}
};
struct FSet final : TOwned<IRHIDescriptorSet, EKind::Set> {
    FRHIDescriptorSetLayoutDesc Desc;
    std::unordered_map<uint32, FRHIDescriptorWrite> Writes;
    FSet(TSharedPtr<FState> InState, const FSetLayout& Layout)
        : TOwned(std::move(InState)), Desc(Layout.Desc) {}
};
struct FLayout final : TOwned<IRHIPipelineLayout, EKind::Layout> {
    FRHIPipelineLayoutDesc Desc;
    FLayout(TSharedPtr<FState> InState, const FRHIPipelineLayoutDesc& InDesc)
        : TOwned(std::move(InState)), Desc(InDesc) {}
};
struct FPipeline final : TOwned<IRHIPipeline, EKind::Pipeline> {
    GLuint Handle = 0;
    FPipelineDesc Desc;
    std::string CacheKey;
    FPipeline(TSharedPtr<FState> InState, const FPipelineDesc& InDesc)
        : TOwned(std::move(InState)), Desc(InDesc) {
        Handle = glCreateProgram();
        // Exact strings are stored in the envelope: hash collisions cannot reuse another program.
        auto Add = [&](const std::string& Value) {
            CacheKey += std::to_string(Value.size()) + ":" + Value;
        };
        for (auto Name : {GL_VENDOR, GL_RENDERER, GL_VERSION, GL_SHADING_LANGUAGE_VERSION})
            Add(reinterpret_cast<const char*>(glGetString(Name)));
        for (auto* Shader : {static_cast<FShader*>(Desc.VertexShader), static_cast<FShader*>(Desc.FragmentShader)}) {
            Add(Shader->Source); Add(Shader->PushBlock);
            for (const auto& B : Shader->Bindings) {
                Add(B.Name); Add(std::to_string(B.Binding)); Add(std::to_string(static_cast<uint32>(B.Type)));
            }
        }
        const auto& Layout = static_cast<FLayout*>(Desc.Layout)->Desc;
        for (auto* Set : Layout.SetLayouts)
            for (const auto& B : static_cast<FSetLayout*>(Set)->Desc.Bindings) {
                Add(std::to_string(B.Binding)); Add(std::to_string(static_cast<uint32>(B.Type)));
                Add(std::to_string(B.Count)); Add(std::to_string(static_cast<uint32>(B.Stages)));
            }
        for (const auto& P : Layout.PushConstants) {
            Add(std::to_string(P.Offset)); Add(std::to_string(P.Size)); Add(std::to_string(static_cast<uint32>(P.Stages)));
        }
        if (const auto* Binary = State->ProgramCache.Find(CacheKey)) {
            GLint Count = 0;
            glGetIntegerv(GL_NUM_PROGRAM_BINARY_FORMATS, &Count);
            std::vector<GLint> Formats(static_cast<size_t>(std::max(0, Count)));
            if (Count) glGetIntegerv(GL_PROGRAM_BINARY_FORMATS, Formats.data());
            if (std::find(Formats.begin(), Formats.end(), static_cast<GLint>(Binary->Format)) != Formats.end()) {
                glProgramBinary(Handle, Binary->Format, Binary->Data.data(), static_cast<GLsizei>(Binary->Data.size()));
                GLint Linked = GL_FALSE;
                glGetProgramiv(Handle, GL_LINK_STATUS, &Linked);
                // Binary rejection is an expected cache miss, never an RHI/device failure.
                while (glGetError() != GL_NO_ERROR) {}
                if (Linked) { LOG(LogRHI, Display, "GLES program cache hit"); return; }
                glDeleteProgram(Handle); Handle = glCreateProgram();
                LOG(LogRHI, Display, "GLES program cache rejected; linking source");
            }
        }
        glProgramParameteri(Handle, GL_PROGRAM_BINARY_RETRIEVABLE_HINT, GL_TRUE);
        glAttachShader(Handle, static_cast<FShader*>(Desc.VertexShader)->Handle);
        glAttachShader(Handle, static_cast<FShader*>(Desc.FragmentShader)->Handle);
        glLinkProgram(Handle);
    }
    void StoreBinary() {
        GLint Size = 0;
        glGetProgramiv(Handle, GL_PROGRAM_BINARY_LENGTH, &Size);
        if (Size <= 0 || Size > 4 * 1024 * 1024) return;
        FShaderProgramBinary Binary;
        Binary.Data.resize(static_cast<size_t>(Size));
        GLsizei Written = 0;
        glGetProgramBinary(Handle, Size, &Written, &Binary.Format, Binary.Data.data());
        if (Written <= 0) return;
        Binary.Data.resize(static_cast<size_t>(Written));
        State->ProgramCache.Put(CacheKey, std::move(Binary));
        if (!State->CachePath.IsEmpty()) State->ProgramCache.Save(State->CachePath);
    }
    ~FPipeline() override {
        if (!State->Current()) return;
        GLint Current = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &Current);
        if (static_cast<GLuint>(Current) == Handle) glUseProgram(0);
        glDeleteProgram(Handle);
    }
};

struct FFence final : TOwned<IRHIFence, EKind::Fence> {
    GLsync Sync = nullptr;
    bool bInitialSignaled;
    FFence(TSharedPtr<FState> InState, bool bSignaled)
        : TOwned(std::move(InState)), bInitialSignaled(bSignaled) {}
    ~FFence() override {
        if (Sync && State->Current()) glDeleteSync(Sync);
    }
    bool Wait(uint64 Timeout) override {
        if (!State->Current()) return false;
        if (!Sync) return bInitialSignaled;
        // ES limits each client wait; preserve the RHI's infinite timeout contract.
        GLint64 MaxWait = 0;
        glGetInteger64v(GL_MAX_SERVER_WAIT_TIMEOUT, &MaxWait);
        const GLuint64 Slice = static_cast<GLuint64>(std::max<GLint64>(1, MaxWait));
        uint64 Remaining = Timeout;
        for (;;) {
            const uint64 Part = std::min<uint64>(Remaining, Slice);
            const GLenum Result = glClientWaitSync(Sync, GL_SYNC_FLUSH_COMMANDS_BIT, Part);
            if (Result == GL_ALREADY_SIGNALED || Result == GL_CONDITION_SATISFIED)
                return State->Check();
            if (Result == GL_WAIT_FAILED) {
                State->Check();
                return false;
            }
            if (Timeout != UINT64_MAX) {
                if (Remaining <= Part) return false;
                Remaining -= Part;
            }
        }
    }
    void Reset() override {
        if (!State->Current()) return;
        if (Sync) glDeleteSync(Sync);
        Sync = nullptr;
        bInitialSignaled = false;
    }
    bool IsSignaled() const override {
        if (!State->Current()) return false;
        if (!Sync) return bInitialSignaled;
        GLint Status = GL_UNSIGNALED;
        glGetSynciv(Sync, GL_SYNC_STATUS, 1, nullptr, &Status);
        return Status == GL_SIGNALED;
    }
};

struct FExecution {
    TSharedPtr<FState> State;
    GLuint Framebuffer = 0;
    GLuint VertexArray = 0;
    GLuint PushBuffer = 0;
    uint32 TargetHeight = 0;
    FPipeline* Pipeline = nullptr;
    std::array<FBuffer*, 8> Vertices{};
    std::array<uint64, 8> VertexOffsets{};
    FBuffer* Indices = nullptr;
    uint64 IndexOffset = 0;
    EIndexType IndexType = EIndexType::UInt32;
    FExecution(TSharedPtr<FState> InState, const std::vector<uint8>& PushData) : State(std::move(InState)) {
        glGenFramebuffers(1, &Framebuffer);
        glGenVertexArrays(1, &VertexArray);
        glGenBuffers(1, &PushBuffer);
        glBindBuffer(GL_UNIFORM_BUFFER, PushBuffer);
        // Every draw gets an immutable aligned snapshot. Updating the same UBO
        // between draws forces mobile drivers to stall or rename it repeatedly.
        glBufferData(GL_UNIFORM_BUFFER, static_cast<GLsizeiptr>(std::max<std::size_t>(128, PushData.size())),
                     PushData.empty() ? nullptr : PushData.data(), GL_STREAM_DRAW);
    }
    ~FExecution() {
        if (!State->Current()) return;
        glDeleteFramebuffers(1, &Framebuffer);
        glDeleteVertexArrays(1, &VertexArray);
        glDeleteBuffers(1, &PushBuffer);
    }
    bool VertexInput(int32 BaseVertex = 0) {
        if (!Pipeline) return State->Fail("draw requires a pipeline");
        glBindVertexArray(VertexArray);
        for (GLuint Location = 0; Location < 16; ++Location) glDisableVertexAttribArray(Location);
        for (const auto& Attribute : Pipeline->Desc.VertexLayout.Attributes) {
            auto* Buffer = As<FBuffer>(Vertices[Attribute.Binding], State);
            if (!Buffer) return false;
            const int64 ByteOffset =
                static_cast<int64>(VertexOffsets[Attribute.Binding]) + Attribute.Offset +
                static_cast<int64>(BaseVertex) * Pipeline->Desc.VertexLayout.Stride;
            if (ByteOffset < 0 || static_cast<uint64>(ByteOffset) >= Buffer->Desc.Size)
                return State->Fail("vertex offset outside buffer");
            glBindBuffer(GL_ARRAY_BUFFER, Buffer->Handle);
            const bool bBytes = Attribute.Format == EVertexFormat::UByte4Norm;
            const GLint Components = Attribute.Format == EVertexFormat::Float2   ? 2
                                     : Attribute.Format == EVertexFormat::Float3 ? 3
                                                                                 : 4;
            glEnableVertexAttribArray(Attribute.Location);
            glVertexAttribPointer(
                Attribute.Location, Components, bBytes ? GL_UNSIGNED_BYTE : GL_FLOAT,
                bBytes ? GL_TRUE : GL_FALSE, Pipeline->Desc.VertexLayout.Stride,
                reinterpret_cast<const void*>(static_cast<uintptr_t>(ByteOffset)));
        }
        return true;
    }
};

struct FCommands final : TOwned<IRHICommandList, EKind::Commands> {
    using FOperation = std::function<bool(FExecution&)>;
    std::vector<FOperation> Operations;
    std::array<uint8, 128> PushValues{};
    std::vector<uint8> PushData;
    bool bRecording = false;
    bool bReady = false;
    bool bValid = true;
    bool bInPass = false;
    uint32 MarkerDepth = 0;
    EQueueType Queue;
    FCommands(TSharedPtr<FState> InState, EQueueType InQueue)
        : TOwned(std::move(InState)), Queue(InQueue) {}
    EQueueType GetQueueType() const override { return Queue; }
    void Invalid(const char* Message) {
        bValid = false;
        State->Fail(Message);
    }
    void Add(FOperation Operation) {
        if (!bRecording) {
            Invalid("command outside Begin/End");
            return;
        }
        Operations.push_back(std::move(Operation));
    }
    bool Begin() override {
        if (!State->Current() || bRecording) return false;
        Operations.clear();
        PushValues.fill(0); PushData.clear();
        bRecording = true;
        bReady = false;
        bValid = true;
        bInPass = false;
        MarkerDepth = 0;
        return true;
    }
    bool End() override {
        if (!bRecording || bInPass || MarkerDepth) {
            Invalid("unbalanced command list");
            return false;
        }
        bRecording = false;
        bReady = bValid;
        return bReady;
    }
    void BeginRenderPass(const FRHIRenderPassDesc& Desc) override {
        if (bInPass || !Desc.Width || !Desc.Height || Desc.ColorAttachments.Num() > 4 ||
            (Desc.ColorAttachments.IsEmpty() && !Desc.DepthAttachment.Texture)) {
            Invalid("invalid or nested render pass");
            return;
        }
        for (const auto& Attachment : Desc.ColorAttachments) {
            auto* Texture = As<FTexture>(Attachment.Texture, State);
            if (!Texture || IsDepthFormat(Texture->Desc.Format) ||
                !HasFlag(Texture->Desc.Usage, ETextureUsage::ColorAttachment) ||
                Texture->Desc.Width != Desc.Width || Texture->Desc.Height != Desc.Height) {
                Invalid("invalid color attachment");
                return;
            }
        }
        if (Desc.DepthAttachment.Texture) {
            auto* Depth = As<FTexture>(Desc.DepthAttachment.Texture, State);
            if (!Depth || !IsDepthFormat(Depth->Desc.Format) ||
                !HasFlag(Depth->Desc.Usage, ETextureUsage::DepthStencilAttachment) ||
                Depth->Desc.Width != Desc.Width || Depth->Desc.Height != Desc.Height) {
                Invalid("invalid depth attachment");
                return;
            }
        }
        bInPass = true;
        Add([Desc](FExecution& E) {
            glBindFramebuffer(GL_FRAMEBUFFER, E.Framebuffer);
            std::array<GLenum, 4> DrawBuffers{};
            for (int32 I = 0; I < 4; ++I) {
                auto* Texture = I < Desc.ColorAttachments.Num()
                                    ? As<FTexture>(Desc.ColorAttachments[I].Texture, E.State)
                                    : nullptr;
                if (I < Desc.ColorAttachments.Num() && !Texture) return false;
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + I, GL_TEXTURE_2D,
                                       Texture ? Texture->Handle : 0, 0);
                DrawBuffers[I] = Texture ? GL_COLOR_ATTACHMENT0 + I : GL_NONE;
            }
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
            if (Desc.DepthAttachment.Texture) {
                auto* Depth = As<FTexture>(Desc.DepthAttachment.Texture, E.State);
                if (!Depth) return false;
                glFramebufferTexture2D(GL_FRAMEBUFFER,
                                       Depth->Desc.Format == EPixelFormat::D24_UNORM_S8_UINT
                                           ? GL_DEPTH_STENCIL_ATTACHMENT
                                           : GL_DEPTH_ATTACHMENT,
                                       GL_TEXTURE_2D, Depth->Handle, 0);
            }
            glDrawBuffers(std::max(1, Desc.ColorAttachments.Num()), DrawBuffers.data());
            glReadBuffer(Desc.ColorAttachments.IsEmpty() ? GL_NONE : GL_COLOR_ATTACHMENT0);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
                return E.State->Fail("incomplete render-pass framebuffer");
            E.TargetHeight = Desc.Height;
            glDisable(GL_SCISSOR_TEST);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glDepthMask(GL_TRUE);
            glStencilMask(~0u);
            for (int32 I = 0; I < Desc.ColorAttachments.Num(); ++I) {
                if (Desc.ColorAttachments[I].LoadOp == ELoadOp::Clear) {
                    const auto& C = Desc.ColorAttachments[I].ClearColor;
                    const GLfloat Clear[] = {C.R, C.G, C.B, C.A};
                    glClearBufferfv(GL_COLOR, I, Clear);
                }
            }
            if (Desc.DepthAttachment.Texture && Desc.DepthAttachment.LoadOp == ELoadOp::Clear) {
                const auto* Depth = static_cast<FTexture*>(Desc.DepthAttachment.Texture);
                if (Depth->Desc.Format == EPixelFormat::D24_UNORM_S8_UINT)
                    glClearBufferfi(GL_DEPTH_STENCIL, 0, Desc.DepthAttachment.ClearDepth,
                                    Desc.DepthAttachment.ClearStencil);
                else
                    glClearBufferfv(GL_DEPTH, 0, &Desc.DepthAttachment.ClearDepth);
            }
            return true;
        });
    }
    void EndRenderPass() override {
        if (!bInPass) {
            Invalid("EndRenderPass without BeginRenderPass");
            return;
        }
        bInPass = false;
        Add([](FExecution&) {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            return true;
        });
    }
    void SetViewport(float X, float Y, float Width, float Height, float MinDepth,
                     float MaxDepth) override {
        if (!std::isfinite(X) || !std::isfinite(Y) || !std::isfinite(Width) ||
            !std::isfinite(Height) || Width <= 0 || Height == 0 || Width > 32768 ||
            std::abs(Height) > 32768 || std::abs(X) > 32768 || std::abs(Y) > 32768 ||
            !std::isfinite(MinDepth) || !std::isfinite(MaxDepth)) {
            Invalid("invalid viewport");
            return;
        }
        Add([=](FExecution& E) {
            const float Bottom = Height < 0 ? E.TargetHeight - Y : E.TargetHeight - Y - Height;
            glViewport(static_cast<GLint>(X), static_cast<GLint>(Bottom),
                       static_cast<GLsizei>(Width), static_cast<GLsizei>(std::abs(Height)));
            glDepthRangef(MinDepth, MaxDepth);
            return true;
        });
    }
    void SetScissor(int32 X, int32 Y, uint32 Width, uint32 Height) override {
        if (Width > 32768 || Height > 32768 || X < 0 || Y < 0 || X > 32768 || Y > 32768) {
            Invalid("invalid scissor");
            return;
        }
        Add([=](FExecution& E) {
            glEnable(GL_SCISSOR_TEST);
            glScissor(X, static_cast<GLint>(E.TargetHeight) - Y - static_cast<GLint>(Height), Width,
                      Height);
            return true;
        });
    }
    void SetPipeline(IRHIPipeline* Pipeline) override {
        Add([Pipeline](FExecution& E) {
            auto* P = As<FPipeline>(Pipeline, E.State);
            if (!P) return false;
            E.Pipeline = P;
            glUseProgram(P->Handle);
            const auto& D = P->Desc;
            if (D.CullMode == ECullMode::None)
                glDisable(GL_CULL_FACE);
            else {
                glEnable(GL_CULL_FACE);
                glCullFace(D.CullMode == ECullMode::Back ? GL_BACK : GL_FRONT);
            }
            glFrontFace(D.FrontFace == EFrontFace::Clockwise ? GL_CW : GL_CCW);
            if (D.bDepthTest)
                glEnable(GL_DEPTH_TEST);
            else
                glDisable(GL_DEPTH_TEST);
            glDepthMask(D.bDepthWrite ? GL_TRUE : GL_FALSE);
            constexpr GLenum Comparisons[] = {GL_NEVER,   GL_LESS,     GL_EQUAL,  GL_LEQUAL,
                                              GL_GREATER, GL_NOTEQUAL, GL_GEQUAL, GL_ALWAYS};
            glDepthFunc(Comparisons[static_cast<uint32>(D.DepthCompare)]);
            const GLboolean ColorWrite = D.bColorWrite ? GL_TRUE : GL_FALSE;
            glColorMask(ColorWrite, ColorWrite, ColorWrite, ColorWrite);
            if (D.bStencilTest) {
                glEnable(GL_STENCIL_TEST);
                glStencilFunc(Comparisons[static_cast<uint32>(D.StencilCompare)], static_cast<GLint>(D.StencilReference), 255);
                glStencilMask(D.bStencilReplace ? 255 : 0);
                glStencilOp(GL_KEEP, GL_KEEP, D.bStencilReplace ? GL_REPLACE : GL_KEEP);
            } else glDisable(GL_STENCIL_TEST);
            if (D.BlendMode == EBlendMode::Opaque)
                glDisable(GL_BLEND);
            else {
                glEnable(GL_BLEND);
                glBlendEquation(GL_FUNC_ADD);
                if (D.BlendMode == EBlendMode::AlphaBlend)
                    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE,
                                        GL_ONE_MINUS_SRC_ALPHA);
                else
                    glBlendFunc(GL_ONE, GL_ONE);
            }
            return true;
        });
    }
    void BindDescriptorSet(IRHIPipelineLayout* Layout, uint32 SetIndex,
                           IRHIDescriptorSet* Set) override {
        if (SetIndex != 0) {
            Invalid("initial GLES backend supports descriptor set zero only");
            return;
        }
        Add([Layout, Set](FExecution& E) {
            auto* L = As<FLayout>(Layout, E.State);
            auto* S = As<FSet>(Set, E.State);
            if (!L || !S || !E.Pipeline || E.Pipeline->Desc.Layout != Layout ||
                L->Desc.SetLayouts.Num() != 1)
                return E.State->Fail("descriptor/pipeline layout mismatch");
            auto* Expected = As<FSetLayout>(L->Desc.SetLayouts[0], E.State);
            if (!Expected || Expected->Desc.Bindings.Num() != S->Desc.Bindings.Num()) return false;
            for (const auto& B : Expected->Desc.Bindings) {
                const auto It = S->Writes.find(B.Binding);
                if (It == S->Writes.end() || It->second.Type != B.Type)
                    return E.State->Fail("missing descriptor write");
                const auto& W = It->second;
                if (W.Type == EDescriptorType::CombinedImageSampler) {
                    auto* T = As<FTexture>(W.Texture, E.State);
                    auto* Sampler = As<FSampler>(W.Sampler, E.State);
                    if (!T || !Sampler) return false;
                    glActiveTexture(GL_TEXTURE0 + W.Binding);
                    glBindTexture(GL_TEXTURE_2D, T->Handle);
                    glBindSampler(W.Binding, Sampler->Handle);
                } else {
                    auto* Bfr = As<FBuffer>(W.Buffer, E.State);
                    if (!Bfr || Bfr->bMapped) return false;
                    glBindBufferRange(W.Type == EDescriptorType::UniformBuffer
                                          ? GL_UNIFORM_BUFFER
                                          : GL_SHADER_STORAGE_BUFFER,
                                      W.Binding, Bfr->Handle, W.BufferOffset, W.BufferRange);
                }
            }
            return true;
        });
    }
    void SetPushConstants(IRHIPipelineLayout* Layout, EShaderStageFlags Stages, uint32 Offset,
                          uint32 Size, const void* Data) override {
        auto* L = As<FLayout>(Layout, State);
        bool bCovered = false;
        if (L)
            for (const auto& R : L->Desc.PushConstants) {
                bCovered |= Offset >= R.Offset && Range(Offset - R.Offset, Size, R.Size) &&
                            (static_cast<uint32>(R.Stages) & static_cast<uint32>(Stages)) ==
                                static_cast<uint32>(Stages);
            }
        if (!Data || !Size || !bCovered || !Range(Offset, Size, 128)) {
            Invalid("invalid push constant range");
            return;
        }
        std::memcpy(PushValues.data() + Offset, Data, Size);
        const auto Alignment = static_cast<std::size_t>(State->UniformAlignment);
        const auto Stride = (PushValues.size() + Alignment - 1) / Alignment * Alignment;
        const auto BufferOffset = PushData.size();
        PushData.resize(BufferOffset + Stride, 0);
        std::memcpy(PushData.data() + BufferOffset, PushValues.data(), PushValues.size());
        Add([Layout, BufferOffset](FExecution& E) {
            if (!E.Pipeline || E.Pipeline->Desc.Layout != Layout)
                return E.State->Fail("push constant layout mismatch");
            glBindBufferRange(GL_UNIFORM_BUFFER, E.State->PushBinding, E.PushBuffer,
                              static_cast<GLintptr>(BufferOffset), 128);
            return true;
        });
    }
    void BindVertexBuffer(uint32 Slot, IRHIBuffer* Buffer, uint64 Offset) override {
        if (Slot >= 8) {
            Invalid("vertex binding out of range");
            return;
        }
        Add([=](FExecution& E) {
            auto* B = As<FBuffer>(Buffer, E.State);
            if (!B || B->bMapped || !HasFlag(B->Desc.Usage, EBufferUsage::Vertex) ||
                Offset >= B->Desc.Size)
                return false;
            E.Vertices[Slot] = B;
            E.VertexOffsets[Slot] = Offset;
            return true;
        });
    }
    void BindIndexBuffer(IRHIBuffer* Buffer, EIndexType Type, uint64 Offset) override {
        Add([=](FExecution& E) {
            auto* B = As<FBuffer>(Buffer, E.State);
            if (!B || B->bMapped || !HasFlag(B->Desc.Usage, EBufferUsage::Index) ||
                Offset >= B->Desc.Size || Offset % (Type == EIndexType::UInt32 ? 4 : 2))
                return false;
            E.Indices = B;
            E.IndexOffset = Offset;
            E.IndexType = Type;
            return true;
        });
    }
    void Draw(uint32 Count, uint32 Instances, uint32 First, uint32 FirstInstance) override {
        if (!bInPass || FirstInstance || Count > INT32_MAX || Instances > INT32_MAX ||
            First > INT32_MAX) {
            Invalid("unsupported draw range or draw outside pass");
            return;
        }
        Add([=](FExecution& E) {
            if (!E.VertexInput()) return false;
            glDrawArraysInstanced(GL_TRIANGLES, First, Count, Instances);
            return true;
        });
    }
    void DrawIndexed(uint32 Count, uint32 Instances, uint32 First, int32 Base,
                     uint32 FirstInstance) override {
        if (!bInPass || FirstInstance || Count > INT32_MAX || Instances > INT32_MAX) {
            Invalid("unsupported indexed draw range or draw outside pass");
            return;
        }
        Add([=](FExecution& E) {
            auto* B = As<FBuffer>(E.Indices, E.State);
            if (!B || !E.VertexInput(Base)) return false;
            const uint64 ElementSize = E.IndexType == EIndexType::UInt32 ? 4 : 2;
            const uint64 ByteOffset = E.IndexOffset + static_cast<uint64>(First) * ElementSize;
            if (!Range(ByteOffset, static_cast<uint64>(Count) * ElementSize, B->Desc.Size))
                return E.State->Fail("index range outside buffer");
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, B->Handle);
            glDrawElementsInstanced(
                GL_TRIANGLES, Count, ElementSize == 4 ? GL_UNSIGNED_INT : GL_UNSIGNED_SHORT,
                reinterpret_cast<const void*>(static_cast<uintptr_t>(ByteOffset)), Instances);
            return true;
        });
    }
    void CopyBuffer(IRHIBuffer* Src, IRHIBuffer* Dst, uint64 Size, uint64 SrcOffset,
                    uint64 DstOffset) override {
        if (bInPass) {
            Invalid("copy inside render pass");
            return;
        }
        Add([=](FExecution& E) {
            auto* S = As<FBuffer>(Src, E.State);
            auto* D = As<FBuffer>(Dst, E.State);
            if (!S || !D || S->bMapped || D->bMapped || !Range(SrcOffset, Size, S->Desc.Size) ||
                !Range(DstOffset, Size, D->Desc.Size) ||
                !HasFlag(S->Desc.Usage, EBufferUsage::TransferSrc) ||
                !HasFlag(D->Desc.Usage, EBufferUsage::TransferDst))
                return E.State->Fail("invalid buffer copy");
            glBindBuffer(GL_COPY_READ_BUFFER, S->Handle);
            glBindBuffer(GL_COPY_WRITE_BUFFER, D->Handle);
            glCopyBufferSubData(GL_COPY_READ_BUFFER, GL_COPY_WRITE_BUFFER, SrcOffset, DstOffset,
                                Size);
            return true;
        });
    }
    void CopyBufferToTexture(IRHIBuffer* Src, IRHITexture* Dst, uint32 Mip) override {
        if (bInPass) {
            Invalid("copy inside render pass");
            return;
        }
        Add([=](FExecution& E) {
            auto* S = As<FBuffer>(Src, E.State);
            auto* D = As<FTexture>(Dst, E.State);
            if (!S || !D || S->bMapped || Mip >= D->Desc.MipLevels ||
                !HasFlag(S->Desc.Usage, EBufferUsage::TransferSrc) ||
                !HasFlag(D->Desc.Usage, ETextureUsage::TransferDst))
                return E.State->Fail("invalid texture upload");
            const uint32 W = std::max(1u, D->Desc.Width >> Mip),
                         H = std::max(1u, D->Desc.Height >> Mip);
            const uint64 Size = ComputeImageDataSize(D->Desc.Format, W, H);
            if (S->Desc.Size < Size) return E.State->Fail("texture upload buffer too small");
            const auto F = Format(D->Desc.Format);
            glBindBuffer(GL_PIXEL_UNPACK_BUFFER, S->Handle);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glBindTexture(GL_TEXTURE_2D, D->Handle);
            if (IsASTCFormat(D->Desc.Format))
                glCompressedTexSubImage2D(GL_TEXTURE_2D, Mip, 0, 0, W, H, F.Internal, Size,
                                          nullptr);
            else
                glTexSubImage2D(GL_TEXTURE_2D, Mip, 0, 0, W, H, F.External, F.Type, nullptr);
            glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
            return true;
        });
    }
    void CopyTextureToBuffer(IRHITexture* Src, IRHIBuffer* Dst, uint32 Mip) override {
        if (bInPass) {
            Invalid("copy inside render pass");
            return;
        }
        Add([=](FExecution& E) {
            auto* S = As<FTexture>(Src, E.State);
            auto* D = As<FBuffer>(Dst, E.State);
            if (!S || !D || D->bMapped || Mip >= S->Desc.MipLevels ||
                S->Desc.Format != EPixelFormat::R8G8B8A8_UNORM ||
                !HasFlag(S->Desc.Usage, ETextureUsage::TransferSrc) ||
                !HasFlag(D->Desc.Usage, EBufferUsage::TransferDst))
                return E.State->Fail("readback requires RGBA8 transfer resources");
            const uint32 W = std::max(1u, S->Desc.Width >> Mip),
                         H = std::max(1u, S->Desc.Height >> Mip);
            if (D->Desc.Size < static_cast<uint64>(W) * H * 4)
                return E.State->Fail("readback buffer too small");
            // A separate framebuffer avoids stale depth/MRT attachments from the render pass.
            GLuint ReadFbo = 0;
            glGenFramebuffers(1, &ReadFbo);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, ReadFbo);
            glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                                   S->Handle, Mip);
            glReadBuffer(GL_COLOR_ATTACHMENT0);
            const bool bComplete =
                glCheckFramebufferStatus(GL_READ_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
            if (bComplete) {
                glBindBuffer(GL_PIXEL_PACK_BUFFER, D->Handle);
                glPixelStorei(GL_PACK_ALIGNMENT, 1);
                glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
            }
            glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
            glDeleteFramebuffers(1, &ReadFbo);
            return bComplete || E.State->Fail("incomplete readback framebuffer");
        });
    }
    void ResourceBarrier(const FRHIBarrier* Barriers, uint32 Count) override {
        if (Count && !Barriers) {
            Invalid("null barriers");
            return;
        }
        for (uint32 I = 0; I < Count; ++I) {
            if ((Barriers[I].Texture && !As<FTexture>(Barriers[I].Texture, State)) ||
                (Barriers[I].Buffer && !As<FBuffer>(Barriers[I].Buffer, State))) {
                Invalid("invalid barrier resource");
                return;
            }
        }
        Add([](FExecution&) {
            glMemoryBarrier(GL_ALL_BARRIER_BITS);
            return true;
        });
    }
    void WriteTimestamp(uint32) override {
        Invalid("GLES timestamps are not supported; check device capabilities");
    }
    void BeginDebugMarker(const char* Name, const FLinearColor&) override {
        if (!Name) {
            Invalid("null debug marker");
            return;
        }
        ++MarkerDepth;
        Add([Name = std::string(Name)](FExecution&) {
            glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, -1, Name.c_str());
            return true;
        });
    }
    void EndDebugMarker() override {
        if (!MarkerDepth) {
            Invalid("unbalanced debug marker");
            return;
        }
        --MarkerDepth;
        Add([](FExecution&) {
            glPopDebugGroup();
            return true;
        });
    }
    void InsertDebugMarker(const char* Name, const FLinearColor&) override {
        if (!Name) {
            Invalid("null debug marker");
            return;
        }
        Add([Name = std::string(Name)](FExecution&) {
            glDebugMessageInsert(GL_DEBUG_SOURCE_APPLICATION, GL_DEBUG_TYPE_MARKER, 0,
                                 GL_DEBUG_SEVERITY_NOTIFICATION, -1, Name.c_str());
            return true;
        });
    }
    bool Execute() {
        if (!bReady || !bValid || !State->Current()) return false;
        FExecution Execution(State, PushData);
        for (auto& Operation : Operations) {
            if (!Operation(Execution) || !State->Check()) return false;
        }
        return State->Check();
    }
};

struct FSwapchain final : TOwned<IRHISwapchain, EKind::Swapchain> {
    TUniquePtr<FTexture> Image;
    EGLDisplay Display = eglGetCurrentDisplay();
    EGLSurface Surface = eglGetCurrentSurface(EGL_DRAW);
    void* NativeWindow;
    bool bAcquired = false;
    uint32 Frame = 0;
    FSwapchain(TSharedPtr<FState> InState, const FRHISwapchainDesc& Desc)
        : TOwned(std::move(InState)), NativeWindow(Desc.NativeWindowHandle) {}
    bool Resize(uint32 Width, uint32 Height) override {
        if (!State->Current() || bAcquired || !Width || !Height ||
            Width > State->Caps.MaxTextureDimension2D || Height > State->Caps.MaxTextureDimension2D)
            return false;
        glFinish();
        FTextureDesc Desc{Width,
                          Height,
                          1,
                          EPixelFormat::R8G8B8A8_UNORM,
                          ETextureUsage::ColorAttachment | ETextureUsage::TransferSrc,
                          "GlesSwapImage"};
        auto NewImage = MakeUnique<FTexture>(State, Desc);
        if (!State->Check()) return false;
        Image = std::move(NewImage);
        return true;
    }
    ERHISwapchainStatus AcquireNextImage(uint32& OutIndex) override {
        if (!State->Current() || State->bLost) return ERHISwapchainStatus::SurfaceLost;
        if (Surface != eglGetCurrentSurface(EGL_DRAW)) return ERHISwapchainStatus::SurfaceLost;
        if (!Image || bAcquired) return ERHISwapchainStatus::Error;
        EGLint W = 0, H = 0;
        if (!eglQuerySurface(Display, Surface, EGL_WIDTH, &W) ||
            !eglQuerySurface(Display, Surface, EGL_HEIGHT, &H))
            return ERHISwapchainStatus::SurfaceLost;
        if (W != static_cast<EGLint>(Image->Desc.Width) ||
            H != static_cast<EGLint>(Image->Desc.Height))
            return ERHISwapchainStatus::OutOfDate;
        bAcquired = true;
        OutIndex = 0;
        return ERHISwapchainStatus::Ok;
    }
    ERHISwapchainStatus Present(uint32 Index) override {
        if (!State->Current() || !bAcquired || Index || !Image) return ERHISwapchainStatus::Error;
        bAcquired = false;
        if (Surface != eglGetCurrentSurface(EGL_DRAW)) return ERHISwapchainStatus::SurfaceLost;
        GLuint Fbo = 0;
        glGenFramebuffers(1, &Fbo);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, Fbo);
        glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                               Image->Handle, 0);
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glDisable(GL_SCISSOR_TEST);
        glBlitFramebuffer(0, 0, GetWidth(), GetHeight(), 0, 0, GetWidth(), GetHeight(),
                          GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &Fbo);
        if (!State->Check()) return ERHISwapchainStatus::Error;
        if (!eglSwapBuffers(Display, Surface)) {
            const EGLint Error = eglGetError();
            State->bLost |= Error == EGL_CONTEXT_LOST;
            return Error == EGL_BAD_SURFACE || Error == EGL_CONTEXT_LOST
                       ? ERHISwapchainStatus::SurfaceLost
                       : ERHISwapchainStatus::Error;
        }
        Frame = (Frame + 1) % 2;
        return ERHISwapchainStatus::Ok;
    }
    bool RecoverSurface(void* Window, uint32 Width, uint32 Height) override {
        if (!State->Current() || State->bLost) return false;
        // The platform must first create/make current the replacement EGL surface on the same
        // context.
        NativeWindow = Window;
        Display = eglGetCurrentDisplay();
        Surface = eglGetCurrentSurface(EGL_DRAW);
        bAcquired = false;
        return Surface != EGL_NO_SURFACE && Resize(Width, Height);
    }
    uint32 GetWidth() const override { return Image ? Image->Desc.Width : 0; }
    uint32 GetHeight() const override { return Image ? Image->Desc.Height : 0; }
    uint32 GetPixelWidth() const override { return GetWidth(); }
    uint32 GetPixelHeight() const override { return GetHeight(); }
    EPixelFormat GetFormat() const override { return EPixelFormat::R8G8B8A8_UNORM; }
    ERHISurfaceTransform GetPreTransform() const override { return ERHISurfaceTransform::Identity; }
    uint32 GetImageCount() const override { return 1; }
    IRHITexture* GetImage(uint32 Index) const override {
        return Index == 0 ? Image.get() : nullptr;
    }
    uint32 GetCurrentFrameIndex() const override { return Frame; }
};

class FDevice;
struct FQueue final : IRHIQueue {
    FDevice& Device;
    EQueueType Type;
    FQueue(FDevice& InDevice, EQueueType InType) : Device(InDevice), Type(InType) {}
    EQueueType GetType() const override { return Type; }
    bool Submit(IRHICommandList* Commands, IRHIFence* Fence) override;
    bool WaitIdle() override;
};

class FDevice final : public IRHIDevice {
   public:
    TSharedPtr<FState> State = MakeShared<FState>();
    FQueue Graphics{*this, EQueueType::Graphics};
    FQueue Transfer{*this, EQueueType::Transfer};
    ~FDevice() override {
        if (State->Current()) glFinish();
    }
    ERHIBackend GetBackend() const override { return ERHIBackend::GLES; }
    const FRHIDeviceCapabilities& GetCapabilities() const override { return State->Caps; }
    IRHIQueue* GetQueue(EQueueType Type) override {
        return Type == EQueueType::Graphics   ? &Graphics
               : Type == EQueueType::Transfer ? &Transfer
                                              : nullptr;
    }
    TUniquePtr<IRHIBuffer> CreateBuffer(const FBufferDesc& Desc) override {
        if (!State->Current()) return nullptr;
        if (!Desc.Size || Desc.Size > static_cast<uint64>(std::numeric_limits<GLsizeiptr>::max())) {
            State->Fail("invalid buffer size");
            return nullptr;
        }
        auto Resource = MakeUnique<FBuffer>(State, Desc);
        if (!State->Check()) return nullptr;
        return Resource;
    }
    TUniquePtr<IRHITexture> CreateTexture(const FTextureDesc& Desc) override {
        if (!State->Current()) return nullptr;
        uint32 MaxMips = 1;
        for (uint32 Extent = std::max(Desc.Width, Desc.Height); Extent > 1; Extent >>= 1) ++MaxMips;
        if (!Desc.Width || !Desc.Height || Desc.Width > State->Caps.MaxTextureDimension2D ||
            Desc.Height > State->Caps.MaxTextureDimension2D || !Desc.MipLevels ||
            Desc.MipLevels > MaxMips || !Format(Desc.Format).Internal ||
            (IsASTCFormat(Desc.Format) && !State->Caps.bSupportsASTC_LDR) ||
            (IsASTCFormat(Desc.Format) && (HasFlag(Desc.Usage, ETextureUsage::ColorAttachment) ||
                                           HasFlag(Desc.Usage, ETextureUsage::Storage)))) {
            State->Fail("unsupported texture format, extent or usage");
            return nullptr;
        }
        auto Resource = MakeUnique<FTexture>(State, Desc);
        if (!State->Check()) return nullptr;
        return Resource;
    }
    TUniquePtr<IRHISampler> CreateSampler(const FSamplerDesc& Desc) override {
        if (!State->Current()) return nullptr;
        if (Desc.MaxAnisotropy != 1.0f) {
            State->Fail("anisotropic filtering is not exposed yet");
            return nullptr;
        }
        auto Resource = MakeUnique<FSampler>(State, Desc);
        if (!State->Check()) return nullptr;
        return Resource;
    }
    TUniquePtr<IRHIShader> CreateShader(const FShaderDesc& Desc) override {
        if (!State->Current()) return nullptr;
        if (!Desc.GlesSource || Desc.Stage == EShaderStage::Compute || !Desc.EntryPoint ||
            std::strcmp(Desc.EntryPoint, "main") ||
            (Desc.ResourceBindingCount && !Desc.ResourceBindings)) {
            State->Fail("shader requires GLES source, main entry point and a graphics stage");
            return nullptr;
        }
        for (uint32 I = 0; I < Desc.ResourceBindingCount; ++I) {
            const auto& B = Desc.ResourceBindings[I];
            if (!B.Name || B.Set != 0 || B.Binding >= 8) {
                State->Fail("unsupported reflected shader binding");
                return nullptr;
            }
        }
        auto Resource = MakeUnique<FShader>(State, Desc);
        GLint Compiled = GL_FALSE;
        glGetShaderiv(Resource->Handle, GL_COMPILE_STATUS, &Compiled);
        if (!Compiled) {
            std::array<char, 4096> Message{};
            glGetShaderInfoLog(Resource->Handle, Message.size(), nullptr, Message.data());
            LOG(LogRHI, Error, "GLES shader %s: %s", *Desc.DebugName, Message.data());
            State->Fail("shader compilation failed");
            return nullptr;
        }
        if (!State->Check()) return nullptr;
        return Resource;
    }
    TUniquePtr<IRHIDescriptorSetLayout> CreateDescriptorSetLayout(
        const FRHIDescriptorSetLayoutDesc& Desc) override {
        if (!State->Current()) return nullptr;
        uint32 Seen = 0;
        for (const auto& B : Desc.Bindings) {
            if (B.Binding >= 8 || B.Count != 1 || (Seen & (1u << B.Binding)) ||
                B.Stages == EShaderStageFlags::None ||
                HasFlag(B.Stages, EShaderStageFlags::Compute)) {
                State->Fail("unsupported descriptor layout");
                return nullptr;
            }
            Seen |= 1u << B.Binding;
        }
        return MakeUnique<FSetLayout>(State, Desc);
    }
    TUniquePtr<IRHIDescriptorSet> CreateDescriptorSet(IRHIDescriptorSetLayout* Layout) override {
        if (!State->Current()) return nullptr;
        auto* L = As<FSetLayout>(Layout, State);
        return L ? MakeUnique<FSet>(State, *L) : nullptr;
    }
    void UpdateDescriptorSet(IRHIDescriptorSet* Set, const FRHIDescriptorWrite* Writes,
                             uint32 Count) override {
        if (!State->Current()) return;
        auto* S = As<FSet>(Set, State);
        if (!S) return;
        if (Count && !Writes) {
            State->Fail("null descriptor writes");
            return;
        }
        auto Updated = S->Writes;
        for (uint32 I = 0; I < Count; ++I) {
            const auto& W = Writes[I];
            bool bFound = false;
            for (const auto& B : S->Desc.Bindings)
                bFound |= B.Binding == W.Binding && B.Type == W.Type;
            if (!bFound) {
                State->Fail("descriptor write does not match layout");
                return;
            }
            if (W.Type == EDescriptorType::CombinedImageSampler) {
                auto* T = As<FTexture>(W.Texture, State);
                if (!T || !As<FSampler>(W.Sampler, State) ||
                    !HasFlag(T->Desc.Usage, ETextureUsage::Sampled)) {
                    State->Fail("invalid sampled texture descriptor");
                    return;
                }
            } else {
                auto* B = As<FBuffer>(W.Buffer, State);
                const bool bUniform = W.Type == EDescriptorType::UniformBuffer;
                if (!B || !W.BufferRange || !Range(W.BufferOffset, W.BufferRange, B->Desc.Size) ||
                    !HasFlag(B->Desc.Usage,
                             bUniform ? EBufferUsage::Uniform : EBufferUsage::Storage) ||
                    W.BufferOffset %
                        (bUniform ? State->UniformAlignment : State->StorageAlignment)) {
                    State->Fail("invalid buffer descriptor range or alignment");
                    return;
                }
            }
            Updated[W.Binding] = W;
        }
        S->Writes = std::move(Updated);
    }
    TUniquePtr<IRHIPipelineLayout> CreatePipelineLayout(
        const FRHIPipelineLayoutDesc& Desc) override {
        if (!State->Current()) return nullptr;
        if (Desc.SetLayouts.Num() > 1) {
            State->Fail("only descriptor set zero is supported");
            return nullptr;
        }
        for (auto* L : Desc.SetLayouts)
            if (!As<FSetLayout>(L, State)) return nullptr;
        for (const auto& R : Desc.PushConstants) {
            if (!R.Size || !Range(R.Offset, R.Size, 128) || R.Offset % 4 || R.Size % 4 ||
                R.Stages == EShaderStageFlags::None ||
                HasFlag(R.Stages, EShaderStageFlags::Compute)) {
                State->Fail("unsupported push constant range");
                return nullptr;
            }
        }
        return MakeUnique<FLayout>(State, Desc);
    }
    TUniquePtr<IRHIPipeline> CreateGraphicsPipeline(const FPipelineDesc& Desc) override {
        if (!State->Current()) return nullptr;
        auto* V = As<FShader>(Desc.VertexShader, State);
        auto* F = As<FShader>(Desc.FragmentShader, State);
        auto* Layout = As<FLayout>(Desc.Layout, State);
        if (!V || !F || !Layout || V->Stage != EShaderStage::Vertex ||
            F->Stage != EShaderStage::Fragment || Desc.ColorFormats.Num() > 4 ||
            static_cast<uint32>(Desc.DepthCompare) > 7)
            return nullptr;
        uint32 Locations = 0;
        for (const auto& A : Desc.VertexLayout.Attributes) {
            const uint32 Size = A.Format == EVertexFormat::Float2   ? 8
                                : A.Format == EVertexFormat::Float3 ? 12
                                : A.Format == EVertexFormat::Float4 ? 16
                                                                    : 4;
            if (A.Location >= 16 || A.Binding >= 8 || (Locations & (1u << A.Location)) ||
                !Range(A.Offset, Size, Desc.VertexLayout.Stride) ||
                Desc.VertexLayout.Stride > 2048) {
                State->Fail("unsupported vertex layout");
                return nullptr;
            }
            Locations |= 1u << A.Location;
        }
        // Check stage reflection against the RHI layout before linking or assigning GL slots.
        for (auto* Shader : {V, F})
            for (const auto& B : Shader->Bindings) {
                bool bFound = false;
                if (Layout->Desc.SetLayouts.Num()) {
                    auto* Set = As<FSetLayout>(Layout->Desc.SetLayouts[0], State);
                    if (!Set) return nullptr;
                    for (const auto& Slot : Set->Desc.Bindings)
                        bFound |= Slot.Binding == B.Binding && Slot.Type == B.Type &&
                                  HasFlag(Slot.Stages, Shader == V ? EShaderStageFlags::Vertex
                                                                   : EShaderStageFlags::Fragment);
                }
                if (!bFound) {
                    State->Fail("shader reflection does not match pipeline descriptor layout");
                    return nullptr;
                }
            }
        auto Resource = MakeUnique<FPipeline>(State, Desc);
        GLint Linked = GL_FALSE;
        glGetProgramiv(Resource->Handle, GL_LINK_STATUS, &Linked);
        if (!Linked) {
            std::array<char, 4096> Message{};
            glGetProgramInfoLog(Resource->Handle, Message.size(), nullptr, Message.data());
            LOG(LogRHI, Error, "GLES program: %s", Message.data());
            State->Fail("program link failed");
            return nullptr;
        }
        for (auto* Shader : {V, F}) {
            if (Shader->PushBlock.empty()) continue;
            const GLuint Index =
                glGetUniformBlockIndex(Resource->Handle, Shader->PushBlock.c_str());
            if (Index == GL_INVALID_INDEX) continue;  // A fully unused block may be optimized away.
            GLint Size = 0;
            glGetActiveUniformBlockiv(Resource->Handle, Index, GL_UNIFORM_BLOCK_DATA_SIZE, &Size);
            bool bCovered = false;
            for (const auto& R : Layout->Desc.PushConstants)
                bCovered |= R.Offset == 0 && R.Size >= static_cast<uint32>(Size) &&
                            HasFlag(R.Stages, Shader == V ? EShaderStageFlags::Vertex
                                                          : EShaderStageFlags::Fragment);
            if (Size > 128 || !bCovered) {
                State->Fail("push-constant block does not match pipeline layout");
                return nullptr;
            }
        }
        GLint Previous = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &Previous);
        glUseProgram(Resource->Handle);
        for (auto* Shader : {V, F}) {
            for (const auto& B : Shader->Bindings) {
                if (B.Type == EDescriptorType::UniformBuffer) {
                    const GLuint Index = glGetUniformBlockIndex(Resource->Handle, B.Name.c_str());
                    if (Index != GL_INVALID_INDEX)
                        glUniformBlockBinding(Resource->Handle, Index, B.Binding);
                } else if (B.Type == EDescriptorType::CombinedImageSampler) {
                    const GLint Location = glGetUniformLocation(Resource->Handle, B.Name.c_str());
                    if (Location >= 0) glUniform1i(Location, B.Binding);
                }
                // ES SSBO binding qualifiers already retain the reflected binding.
            }
            if (!Shader->PushBlock.empty()) {
                const GLuint Index =
                    glGetUniformBlockIndex(Resource->Handle, Shader->PushBlock.c_str());
                if (Index != GL_INVALID_INDEX)
                    glUniformBlockBinding(Resource->Handle, Index, State->PushBinding);
            }
        }
        glUseProgram(Previous);
        if (!State->Check()) return nullptr;
        Resource->StoreBinary();
        return Resource;
    }
    TUniquePtr<IRHIFence> CreateFence(bool bSignaled) override {
        return State->Current() ? MakeUnique<FFence>(State, bSignaled) : nullptr;
    }
    TUniquePtr<IRHISwapchain> CreateSwapchain(const FRHISwapchainDesc& Desc) override {
        if (!State->Current() || eglGetCurrentSurface(EGL_DRAW) == EGL_NO_SURFACE) return nullptr;
        auto Resource = MakeUnique<FSwapchain>(State, Desc);
        if (!Resource->Resize(Desc.Width, Desc.Height)) return nullptr;
        eglSwapInterval(eglGetCurrentDisplay(), Desc.bVSync ? 1 : 0);
        return Resource;
    }
    TUniquePtr<IRHICommandList> CreateCommandList(EQueueType Type) override {
        return State->Current() && Type != EQueueType::Compute ? MakeUnique<FCommands>(State, Type)
                                                               : nullptr;
    }
    bool Submit(IRHICommandList* Commands, IRHIFence* Fence) override {
        if (!State->Current()) return false;
        auto* C = As<FCommands>(Commands, State);
        auto* F = Fence ? As<FFence>(Fence, State) : nullptr;
        if (!C || (Fence && !F) || (F && (F->Sync || F->bInitialSignaled)))
            return State->Fail("submission requires a ready list and reset fence");
        if (!C->Execute()) return false;
        if (F) F->Sync = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        glFlush();
        return State->Check();
    }
    bool SubmitToSwapchain(IRHICommandList* Commands, IRHISwapchain* Swapchain,
                           uint32 Index) override {
        auto* S = As<FSwapchain>(Swapchain, State);
        if (!S || !S->bAcquired || Index) return false;
        return Submit(Commands, nullptr);
    }
    void WaitIdle() override {
        if (State->Current()) {
            glFinish();
            State->Check();
        }
    }
    bool ResolveTimestamps(uint32, uint32, TArray<uint64>&) override { return false; }
    bool SavePipelineCache(const LString& Path) const override {
        return State->Current() && State->ProgramCache.Save(Path);
    }
    bool LoadPipelineCache(const LString& Path) override {
        if (!State->Current()) return false;
        State->CachePath = Path;
        const bool bLoaded = State->ProgramCache.Load(Path);
        LOG(LogRHI, Display, "GLES program cache %s", bLoaded ? "loaded" : "missing or rejected");
        return bLoaded;
    }
    uint64 GetPipelineCacheSize() const override { return State->ProgramCache.Size(); }
    uint32 GetValidationErrorCount() const override { return State->Errors; }
    bool IsDeviceLost() const override { return State->bLost; }
};

bool FQueue::Submit(IRHICommandList* Commands, IRHIFence* Fence) {
    return Commands && Commands->GetQueueType() == Type && Device.Submit(Commands, Fence);
}
bool FQueue::WaitIdle() {
    Device.WaitIdle();
    return !Device.IsDeviceLost();
}

}  // namespace

TUniquePtr<IRHIDevice> CreateGlesRHIDevice() {
    if (eglGetCurrentContext() == EGL_NO_CONTEXT) {
        LOG(LogRHI, Error, "GLES RHI requires a current EGL context");
        return nullptr;
    }
    GLint Major = 0, Minor = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &Major);
    glGetIntegerv(GL_MINOR_VERSION, &Minor);
    if (Major < 3 || (Major == 3 && Minor < 2)) {
        LOG(LogRHI, Error, "GLES RHI requires OpenGL ES 3.2");
        return nullptr;
    }
    auto Device = MakeUnique<FDevice>();
    auto& State = *Device->State;
    State.Caps.DeviceName = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    State.Caps.ApiVersion = static_cast<uint32>(Major * 100 + Minor * 10);
    State.Caps.MaxPushConstantsSize = 128;
    GLint Value = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &Value);
    State.Caps.MaxTextureDimension2D = Value;
    glGetIntegerv(GL_MAX_UNIFORM_BUFFER_BINDINGS, &Value);
    State.PushBinding = Value - 1;
    if (Value < 9) return nullptr;
    glGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &Value);
    State.UniformAlignment = Value;
    glGetIntegerv(GL_SHADER_STORAGE_BUFFER_OFFSET_ALIGNMENT, &Value);
    State.StorageAlignment = Value;
    GLint Extensions = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &Extensions);
    for (GLint I = 0; I < Extensions; ++I) {
        const char* Extension = reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS, I));
        if (Extension && std::strcmp(Extension, "GL_KHR_texture_compression_astc_ldr") == 0)
            State.Caps.bSupportsASTC_LDR = true;
    }
    if (!State.Check()) return nullptr;
    LOG(LogRHI, Display, "GLES 3.2 RHI: %s", *State.Caps.DeviceName);
    return Device;
}
