#include "ShaderAcceptance.h"

#include <cstring>
#include "Files/PlatformFile.h"
#include "LitCubeScene.h"

bool WriteShaderAcceptanceImage(IRHIDevice& Device, FLitCubeRenderer& Cube, const LString& Path) {
    constexpr uint32 Width = 512, Height = 384;
    Device.WaitIdle();
    auto Target = Device.CreateTexture({Width, Height, 1, EPixelFormat::R8G8B8A8_UNORM,
        ETextureUsage::ColorAttachment | ETextureUsage::TransferSrc, "ShaderAcceptance"});
    auto Readback = Device.CreateBuffer({Width * Height * 4, EBufferUsage::TransferDst, true, "ShaderAcceptanceReadback"});
    auto Commands = Device.CreateCommandList();
    auto Fence = Device.CreateFence();
    if (!Target || !Readback || !Commands || !Fence || !Commands->Begin() ||
        !Cube.RenderFrame(Device, *Commands, Target.get(), EResourceState::Undefined,
                          EResourceState::TransferSrc, Width, Height, Width, Height,
                          ERHISurfaceTransform::Identity, 0.5f, 0, false)) return false;
    Commands->CopyTextureToBuffer(Target.get(), Readback.get());
    if (!Commands->End() || !Device.Submit(Commands.get(), Fence.get()) || !Fence->Wait()) return false;
    const auto* Source = static_cast<const uint8*>(Readback->Map());
    if (!Source) return false;
    TArray<uint8> Pixels;
    Pixels.SetNum(Width * Height * 4);
    for (uint32 Y = 0; Y < Height; ++Y) {
        const uint32 SourceY = Device.GetBackend() == ERHIBackend::GLES ? Height - Y - 1 : Y;
        std::memcpy(Pixels.GetData() + Y * Width * 4, Source + SourceY * Width * 4, Width * 4);
    }
    Readback->Unmap();
    return Device.GetValidationErrorCount() == 0 && FPlatformFile::WriteFile(Path, Pixels);
}
