#pragma once

#include "CoreTypes.h"
#include "Logging.h"

extern FLogCategory LogRHI;

/** Graphics backend identifier. */
enum class ERHIBackend : uint8 { Vulkan, GLES, Null };

/** Surface and texture pixel formats, including mobile ASTC compressed formats. */
enum class EPixelFormat : uint8 {
    Unknown = 0,
    R8G8B8A8_UNORM,
    R8G8B8A8_SRGB,
    B8G8R8A8_UNORM,
    B8G8R8A8_SRGB,
    R16G16B16A16_SFLOAT,
    R32_SFLOAT,
    D16_UNORM,
    D24_UNORM_S8_UINT,
    D32_SFLOAT,
    ASTC_4x4_UNORM,
    ASTC_4x4_SRGB,
    ASTC_6x6_UNORM,
    ASTC_6x6_SRGB,
    ASTC_8x8_UNORM,
    ASTC_8x8_SRGB
};

/** Bitmask of GPU buffer usages. */
enum class EBufferUsage : uint32 {
    None = 0,
    Vertex = 1u << 0,
    Index = 1u << 1,
    Uniform = 1u << 2,
    Storage = 1u << 3,
    TransferSrc = 1u << 4,
    TransferDst = 1u << 5
};

inline constexpr EBufferUsage operator|(EBufferUsage A, EBufferUsage B) {
    return static_cast<EBufferUsage>(static_cast<uint32>(A) | static_cast<uint32>(B));
}
inline constexpr bool HasFlag(EBufferUsage Flags, EBufferUsage Test) {
    return (static_cast<uint32>(Flags) & static_cast<uint32>(Test)) != 0;
}

/** Bitmask of GPU texture usages. */
enum class ETextureUsage : uint32 {
    None = 0,
    Sampled = 1u << 0,
    ColorAttachment = 1u << 1,
    DepthStencilAttachment = 1u << 2,
    Storage = 1u << 3,
    TransferSrc = 1u << 4,
    TransferDst = 1u << 5
};

inline constexpr ETextureUsage operator|(ETextureUsage A, ETextureUsage B) {
    return static_cast<ETextureUsage>(static_cast<uint32>(A) | static_cast<uint32>(B));
}
inline constexpr bool HasFlag(ETextureUsage Flags, ETextureUsage Test) {
    return (static_cast<uint32>(Flags) & static_cast<uint32>(Test)) != 0;
}

/** Shader pipeline stage. */
enum class EShaderStage : uint8 { Vertex, Fragment, Compute };

/** Bitmask of shader stages for descriptor and push-constant visibility. */
enum class EShaderStageFlags : uint32 {
    None = 0,
    Vertex = 1u << 0,
    Fragment = 1u << 1,
    Compute = 1u << 2,
    AllGraphics = Vertex | Fragment
};

inline constexpr EShaderStageFlags operator|(EShaderStageFlags A, EShaderStageFlags B) {
    return static_cast<EShaderStageFlags>(static_cast<uint32>(A) | static_cast<uint32>(B));
}
inline constexpr bool HasFlag(EShaderStageFlags Flags, EShaderStageFlags Test) {
    return (static_cast<uint32>(Flags) & static_cast<uint32>(Test)) != 0;
}

/** Sampler filter mode. */
enum class EFilterMode : uint8 { Nearest, Linear };

/** Sampler UV addressing mode. */
enum class EAddressMode : uint8 { Repeat, ClampToEdge, MirroredRepeat };

/** Coarse GPU resource state used for barrier synthesis and render-graph tracking. */
enum class EResourceState : uint8 {
    Undefined = 0,
    General,
    VertexBuffer,
    IndexBuffer,
    UniformBuffer,
    ShaderRead,
    ColorAttachment,
    DepthStencilWrite,
    DepthStencilRead,
    TransferSrc,
    TransferDst,
    Present
};

/** GPU command queue type. */
enum class EQueueType : uint8 { Graphics, Transfer, Compute };

/** Triangle face culling mode. */
enum class ECullMode : uint8 { None, Front, Back };

/** Front-face triangle winding order. */
enum class EFrontFace : uint8 { CounterClockwise, Clockwise };

/** Depth/stencil comparison operator. */
enum class ECompareOp : uint8 {
    Never,
    Less,
    Equal,
    LessOrEqual,
    Greater,
    NotEqual,
    GreaterOrEqual,
    Always
};

/** Color attachment blend preset. */
enum class EBlendMode : uint8 { Opaque, AlphaBlend, Additive };

/** Render-pass attachment load behavior. */
enum class ELoadOp : uint8 { Load, Clear, DontCare };

/** Render-pass attachment store behavior. */
enum class EStoreOp : uint8 { Store, DontCare };

/** Vertex attribute input format. */
enum class EVertexFormat : uint8 { Float2, Float3, Float4, UByte4Norm };

/** Descriptor binding resource category. */
enum class EDescriptorType : uint8 { UniformBuffer, CombinedImageSampler, StorageBuffer };

/** Index buffer element width. */
enum class EIndexType : uint8 { UInt16, UInt32 };

/** Display surface pre-rotation transform. */
enum class ERHISurfaceTransform : uint8 { Identity, Rotate90, Rotate180, Rotate270 };

/** Result of swapchain acquire or present operations. */
enum class ERHISwapchainStatus : uint8 { Ok, Suboptimal, OutOfDate, SurfaceLost, Error };

bool IsDepthFormat(EPixelFormat Format);
bool IsASTCFormat(EPixelFormat Format);
bool IsSRGBFormat(EPixelFormat Format);
void GetFormatBlockExtent(EPixelFormat Format, uint32& OutBlockWidth, uint32& OutBlockHeight);
uint32 GetFormatBytesPerBlock(EPixelFormat Format);
uint64 ComputeImageDataSize(EPixelFormat Format, uint32 Width, uint32 Height);
