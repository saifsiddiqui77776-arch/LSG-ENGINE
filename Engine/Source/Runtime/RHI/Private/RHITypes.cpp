#include "RHITypes.h"

FLogCategory LogRHI{"LogRHI", ELogVerbosity::Log};

bool IsDepthFormat(EPixelFormat Format) {
    return Format == EPixelFormat::D16_UNORM || Format == EPixelFormat::D24_UNORM_S8_UINT ||
           Format == EPixelFormat::D32_SFLOAT;
}

bool IsASTCFormat(EPixelFormat Format) {
    switch (Format) {
        case EPixelFormat::ASTC_4x4_UNORM:
        case EPixelFormat::ASTC_4x4_SRGB:
        case EPixelFormat::ASTC_6x6_UNORM:
        case EPixelFormat::ASTC_6x6_SRGB:
        case EPixelFormat::ASTC_8x8_UNORM:
        case EPixelFormat::ASTC_8x8_SRGB:
            return true;
        default:
            return false;
    }
}

bool IsSRGBFormat(EPixelFormat Format) {
    switch (Format) {
        case EPixelFormat::R8G8B8A8_SRGB:
        case EPixelFormat::B8G8R8A8_SRGB:
        case EPixelFormat::ASTC_4x4_SRGB:
        case EPixelFormat::ASTC_6x6_SRGB:
        case EPixelFormat::ASTC_8x8_SRGB:
            return true;
        default:
            return false;
    }
}

void GetFormatBlockExtent(EPixelFormat Format, uint32& OutBlockWidth, uint32& OutBlockHeight) {
    switch (Format) {
        case EPixelFormat::ASTC_4x4_UNORM:
        case EPixelFormat::ASTC_4x4_SRGB:
            OutBlockWidth = 4;
            OutBlockHeight = 4;
            break;
        case EPixelFormat::ASTC_6x6_UNORM:
        case EPixelFormat::ASTC_6x6_SRGB:
            OutBlockWidth = 6;
            OutBlockHeight = 6;
            break;
        case EPixelFormat::ASTC_8x8_UNORM:
        case EPixelFormat::ASTC_8x8_SRGB:
            OutBlockWidth = 8;
            OutBlockHeight = 8;
            break;
        default:
            OutBlockWidth = 1;
            OutBlockHeight = 1;
            break;
    }
}

uint32 GetFormatBytesPerBlock(EPixelFormat Format) {
    switch (Format) {
        case EPixelFormat::D16_UNORM:
            return 2;
        case EPixelFormat::R8G8B8A8_UNORM:
        case EPixelFormat::R8G8B8A8_SRGB:
        case EPixelFormat::B8G8R8A8_UNORM:
        case EPixelFormat::B8G8R8A8_SRGB:
        case EPixelFormat::R32_SFLOAT:
        case EPixelFormat::D24_UNORM_S8_UINT:
        case EPixelFormat::D32_SFLOAT:
            return 4;
        case EPixelFormat::R16G16B16A16_SFLOAT:
            return 8;
        case EPixelFormat::ASTC_4x4_UNORM:
        case EPixelFormat::ASTC_4x4_SRGB:
        case EPixelFormat::ASTC_6x6_UNORM:
        case EPixelFormat::ASTC_6x6_SRGB:
        case EPixelFormat::ASTC_8x8_UNORM:
        case EPixelFormat::ASTC_8x8_SRGB:
            return 16;
        case EPixelFormat::Unknown:
        default:
            return 0;
    }
}

uint64 ComputeImageDataSize(EPixelFormat Format, uint32 Width, uint32 Height) {
    if (Width == 0 || Height == 0 || Format == EPixelFormat::Unknown) {
        return 0;
    }
    uint32 BlockW = 1;
    uint32 BlockH = 1;
    GetFormatBlockExtent(Format, BlockW, BlockH);
    const uint64 BlocksX = (static_cast<uint64>(Width) + BlockW - 1) / BlockW;
    const uint64 BlocksY = (static_cast<uint64>(Height) + BlockH - 1) / BlockH;
    return BlocksX * BlocksY * GetFormatBytesPerBlock(Format);
}
