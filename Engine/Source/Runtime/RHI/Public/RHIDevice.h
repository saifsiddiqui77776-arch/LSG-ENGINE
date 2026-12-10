#pragma once

#include "Containers/Array.h"
#include "Containers/LString.h"
#include "CoreTypes.h"
#include "RHICommandList.h"
#include "RHIQueue.h"
#include "RHIResources.h"
#include "RHITypes.h"
#include "Templates/SmartPointers.h"

/** Hardware capabilities and limits reported by the active RHI device. */
struct FRHIDeviceCapabilities {
    LString DeviceName;
    uint32 ApiVersion = 0;
    uint32 VendorId = 0;
    uint32 DeviceId = 0;
    bool bSupportsASTC_LDR = false;
    bool bSupportsTimestamps = false;
    bool bValidationEnabled = false;
    bool bSupportsPreRotation = false;
    bool bSupportsComputeQueue = false;
    float TimestampPeriodNs = 0.0f;
    uint32 TimestampValidBits = 0;
    uint32 MaxTextureDimension2D = 4096;
    uint32 MaxPushConstantsSize = 128;
    EPixelFormat PreferredDepthFormat = EPixelFormat::D32_SFLOAT;
};

/** Top-level graphics device owning resources, queues, pipeline cache and swapchains. */
class IRHIDevice {
public:
    virtual ~IRHIDevice() = default;

    virtual ERHIBackend GetBackend() const = 0;
    virtual const FRHIDeviceCapabilities& GetCapabilities() const = 0;
    virtual IRHIQueue* GetQueue(EQueueType Type = EQueueType::Graphics) = 0;

    virtual TUniquePtr<IRHIBuffer> CreateBuffer(const FBufferDesc& Desc) = 0;
    virtual TUniquePtr<IRHITexture> CreateTexture(const FTextureDesc& Desc) = 0;
    virtual TUniquePtr<IRHISampler> CreateSampler(const FSamplerDesc& Desc) = 0;
    virtual TUniquePtr<IRHIShader> CreateShader(const FShaderDesc& Desc) = 0;
    virtual TUniquePtr<IRHIDescriptorSetLayout> CreateDescriptorSetLayout(
        const FRHIDescriptorSetLayoutDesc& Desc) = 0;
    virtual TUniquePtr<IRHIDescriptorSet> CreateDescriptorSet(IRHIDescriptorSetLayout* Layout) = 0;
    virtual void UpdateDescriptorSet(IRHIDescriptorSet* Set, const FRHIDescriptorWrite* Writes,
                                     uint32 Count) = 0;
    virtual TUniquePtr<IRHIPipelineLayout> CreatePipelineLayout(
        const FRHIPipelineLayoutDesc& Desc) = 0;
    virtual TUniquePtr<IRHIPipeline> CreateGraphicsPipeline(const FPipelineDesc& Desc) = 0;
    virtual TUniquePtr<IRHIFence> CreateFence(bool bSignaled = false) = 0;
    virtual TUniquePtr<IRHISwapchain> CreateSwapchain(const FRHISwapchainDesc& Desc) = 0;
    virtual TUniquePtr<IRHICommandList> CreateCommandList(
        EQueueType Queue = EQueueType::Graphics) = 0;

    virtual bool Submit(IRHICommandList* CommandList, IRHIFence* SignalFence = nullptr) = 0;
    virtual bool SubmitToSwapchain(IRHICommandList* CommandList, IRHISwapchain* Swapchain,
                                   uint32 ImageIndex) = 0;
    virtual void WaitIdle() = 0;

    virtual bool ResolveTimestamps(uint32 FirstQuery, uint32 QueryCount,
                                   TArray<uint64>& OutTicks) = 0;
    virtual bool SavePipelineCache(const LString& FilePath) const = 0;
    virtual bool LoadPipelineCache(const LString& FilePath) = 0;
    virtual uint64 GetPipelineCacheSize() const = 0;

    virtual uint32 GetValidationErrorCount() const = 0;
    virtual bool IsDeviceLost() const = 0;
};
