#pragma once

#include "Containers/Array.h"
#include "Containers/LString.h"
#include "CoreTypes.h"
#include "Math/Color.h"
#include "RHITypes.h"

/** Descriptor for creating a GPU buffer. */
struct FBufferDesc {
    uint64 Size = 0;
    EBufferUsage Usage = EBufferUsage::None;
    bool bHostVisible = false;
    LString DebugName;
};

/** Descriptor for creating a 2D GPU texture. */
struct FTextureDesc {
    uint32 Width = 1;
    uint32 Height = 1;
    uint32 MipLevels = 1;
    EPixelFormat Format = EPixelFormat::R8G8B8A8_UNORM;
    ETextureUsage Usage = ETextureUsage::Sampled;
    LString DebugName;
};

/** Descriptor for creating a texture sampler. */
struct FSamplerDesc {
    EFilterMode MinFilter = EFilterMode::Linear;
    EFilterMode MagFilter = EFilterMode::Linear;
    EFilterMode MipFilter = EFilterMode::Linear;
    EAddressMode AddressU = EAddressMode::Repeat;
    EAddressMode AddressV = EAddressMode::Repeat;
    EAddressMode AddressW = EAddressMode::Repeat;
    float MaxAnisotropy = 1.0f;
    LString DebugName;
};

/** Reflected resource name used to map explicit RHI slots to GLES program bindings. */
struct FRHIShaderResourceBinding {
    const char* Name = nullptr;
    uint32 Set = 0;
    uint32 Binding = 0;
    EDescriptorType Type = EDescriptorType::UniformBuffer;
};

/** Backend shader payloads generated from the same source. Pointers need only survive creation. */
struct FShaderDesc {
    EShaderStage Stage = EShaderStage::Vertex;
    const uint32* SpirvWords = nullptr;
    uint32 WordCount = 0;
    const char* EntryPoint = "main";
    LString DebugName;
    const char* GlesSource = nullptr;
    const FRHIShaderResourceBinding* ResourceBindings = nullptr;
    uint32 ResourceBindingCount = 0;
    const char* GlesPushConstantBlock = nullptr;
};

/** One descriptor slot inside a descriptor set layout. */
struct FRHIDescriptorBinding {
    uint32 Binding = 0;
    EDescriptorType Type = EDescriptorType::UniformBuffer;
    EShaderStageFlags Stages = EShaderStageFlags::AllGraphics;
    uint32 Count = 1;
};

/** Descriptor for creating a descriptor set layout. */
struct FRHIDescriptorSetLayoutDesc {
    TArray<FRHIDescriptorBinding> Bindings;
    LString DebugName;
};

/** Push-constant byte range inside a pipeline layout. */
struct FRHIPushConstantRange {
    EShaderStageFlags Stages = EShaderStageFlags::Vertex;
    uint32 Offset = 0;
    uint32 Size = 0;
};

class IRHIDescriptorSetLayout;

/** Descriptor for creating a pipeline layout. */
struct FRHIPipelineLayoutDesc {
    TArray<IRHIDescriptorSetLayout*> SetLayouts;
    TArray<FRHIPushConstantRange> PushConstants;
    LString DebugName;
};

/** One vertex attribute inside a vertex layout. */
struct FVertexAttribute {
    uint32 Location = 0;
    uint32 Binding = 0;
    uint32 Offset = 0;
    EVertexFormat Format = EVertexFormat::Float3;
};

/** Vertex input buffer binding and attributes. */
struct FVertexLayout {
    uint32 Stride = 0;
    TArray<FVertexAttribute> Attributes;
};

class IRHIShader;
class IRHIPipelineLayout;

/** Descriptor for creating a graphics pipeline. */
struct FPipelineDesc {
    IRHIShader* VertexShader = nullptr;
    IRHIShader* FragmentShader = nullptr;
    IRHIPipelineLayout* Layout = nullptr;
    FVertexLayout VertexLayout;
    TArray<EPixelFormat> ColorFormats;
    EPixelFormat DepthFormat = EPixelFormat::Unknown;
    ECullMode CullMode = ECullMode::Back;
    EFrontFace FrontFace = EFrontFace::CounterClockwise;
    bool bDepthTest = true;
    bool bDepthWrite = true;
    ECompareOp DepthCompare = ECompareOp::Less;
    EBlendMode BlendMode = EBlendMode::Opaque;
    LString DebugName;
    bool bStencilTest = false, bStencilReplace = false, bColorWrite = true;
    ECompareOp StencilCompare = ECompareOp::Always;
    uint32 StencilReference = 0;
};

/** Descriptor for creating a platform swapchain. */
struct FRHISwapchainDesc {
    void* NativeWindowHandle = nullptr;
    uint32 Width = 0;
    uint32 Height = 0;
    bool bVSync = true;
    uint32 PreferredImageCount = 3;
};

class IRHIBuffer {
public:
    virtual ~IRHIBuffer() = default;
    virtual uint64 GetSize() const = 0;
    virtual EBufferUsage GetUsage() const = 0;
    virtual bool IsHostVisible() const = 0;
    virtual void* Map() = 0;
    virtual void Unmap() = 0;
    virtual bool Update(const void* Data, uint64 Size, uint64 Offset = 0) = 0;
};

class IRHITexture {
public:
    virtual ~IRHITexture() = default;
    virtual const FTextureDesc& GetDesc() const = 0;
    virtual uint32 GetWidth() const = 0;
    virtual uint32 GetHeight() const = 0;
    virtual EPixelFormat GetFormat() const = 0;
};

class IRHISampler {
public:
    virtual ~IRHISampler() = default;
};

class IRHIShader {
public:
    virtual ~IRHIShader() = default;
    virtual EShaderStage GetStage() const = 0;
};

class IRHIDescriptorSetLayout {
public:
    virtual ~IRHIDescriptorSetLayout() = default;
};

class IRHIDescriptorSet {
public:
    virtual ~IRHIDescriptorSet() = default;
};

class IRHIPipelineLayout {
public:
    virtual ~IRHIPipelineLayout() = default;
};

class IRHIPipeline {
public:
    virtual ~IRHIPipeline() = default;
};

class IRHIFence {
public:
    virtual ~IRHIFence() = default;
    virtual bool Wait(uint64 TimeoutNanoseconds = UINT64_MAX) = 0;
    virtual void Reset() = 0;
    virtual bool IsSignaled() const = 0;
};

class IRHISwapchain {
public:
    virtual ~IRHISwapchain() = default;
    virtual ERHISwapchainStatus AcquireNextImage(uint32& OutImageIndex) = 0;
    virtual ERHISwapchainStatus Present(uint32 ImageIndex) = 0;
    virtual bool Resize(uint32 Width, uint32 Height) = 0;
    virtual bool RecoverSurface(void* NativeWindowHandle, uint32 Width, uint32 Height) = 0;
    virtual uint32 GetWidth() const = 0;
    virtual uint32 GetHeight() const = 0;
    virtual uint32 GetPixelWidth() const = 0;
    virtual uint32 GetPixelHeight() const = 0;
    virtual EPixelFormat GetFormat() const = 0;
    virtual ERHISurfaceTransform GetPreTransform() const = 0;
    virtual uint32 GetImageCount() const = 0;
    virtual IRHITexture* GetImage(uint32 Index) const = 0;
    virtual uint32 GetCurrentFrameIndex() const = 0;
};

/** Descriptor update entry binding a buffer or sampled texture to a descriptor set. */
struct FRHIDescriptorWrite {
    uint32 Binding = 0;
    EDescriptorType Type = EDescriptorType::UniformBuffer;
    IRHIBuffer* Buffer = nullptr;
    uint64 BufferOffset = 0;
    uint64 BufferRange = 0;
    IRHITexture* Texture = nullptr;
    IRHISampler* Sampler = nullptr;
};

/** Resource state transition barrier for buffers or textures. */
struct FRHIBarrier {
    IRHITexture* Texture = nullptr;
    IRHIBuffer* Buffer = nullptr;
    EResourceState Before = EResourceState::Undefined;
    EResourceState After = EResourceState::Undefined;
};

/** Color and depth-stencil clear values. */
struct FRHIClearValue {
    FLinearColor Color = FLinearColor(0.0f, 0.0f, 0.0f, 1.0f);
    float Depth = 1.0f;
    uint32 Stencil = 0;
};

/** Color attachment configuration for a render pass. */
struct FRHIColorAttachment {
    IRHITexture* Texture = nullptr;
    ELoadOp LoadOp = ELoadOp::Clear;
    EStoreOp StoreOp = EStoreOp::Store;
    FLinearColor ClearColor = FLinearColor(0.05f, 0.08f, 0.14f, 1.0f);
};

/** Depth-stencil attachment configuration for a render pass. */
struct FRHIDepthAttachment {
    IRHITexture* Texture = nullptr;
    ELoadOp LoadOp = ELoadOp::Clear;
    EStoreOp StoreOp = EStoreOp::DontCare;
    float ClearDepth = 1.0f;
    uint32 ClearStencil = 0;
};

/** Render pass attachments and dimensions. */
struct FRHIRenderPassDesc {
    TArray<FRHIColorAttachment> ColorAttachments;
    FRHIDepthAttachment DepthAttachment;
    uint32 Width = 0;
    uint32 Height = 0;
    LString DebugName;
};
