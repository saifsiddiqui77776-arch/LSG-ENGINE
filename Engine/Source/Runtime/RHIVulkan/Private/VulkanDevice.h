#pragma once

#include <atomic>
#include <mutex>
#include <unordered_map>

#include "Containers/Array.h"
#include "Containers/LString.h"
#include "CoreTypes.h"
#include "RHIDevice.h"
#include "RHIResources.h"
#include "RHITypes.h"
#include "VulkanLoader.h"
#include "VulkanMemory.h"
#include "VulkanRHI.h"

class FVulkanTexture;
class FVulkanDevice;

class FVulkanQueue final : public IRHIQueue {
public:
    FVulkanQueue(FVulkanDevice& InDevice, EQueueType InType) : Device(InDevice), Type(InType) {}
    EQueueType GetType() const override { return Type; }
    bool Submit(IRHICommandList* Commands, IRHIFence* SignalFence) override;
    bool WaitIdle() override;
private:
    FVulkanDevice& Device;
    EQueueType Type;
};

struct FVulkanRenderPassKey {
    TArray<EPixelFormat> ColorFormats;
    TArray<ELoadOp> ColorLoadOps;
    TArray<EStoreOp> ColorStoreOps;
    EPixelFormat DepthFormat = EPixelFormat::Unknown;
    ELoadOp DepthLoadOp = ELoadOp::DontCare;
    EStoreOp DepthStoreOp = EStoreOp::DontCare;

    bool operator==(const FVulkanRenderPassKey& Other) const;
};

struct FVulkanFramebufferKey {
    VkRenderPass RenderPass = VK_NULL_HANDLE;
    TArray<VkImageView> Views;
    uint32 Width = 0;
    uint32 Height = 0;

    bool operator==(const FVulkanFramebufferKey& Other) const;
};

class FVulkanDevice final : public IRHIDevice {
public:
    FVulkanDevice() = default;
    ~FVulkanDevice() override;

    FVulkanDevice(const FVulkanDevice&) = delete;
    FVulkanDevice& operator=(const FVulkanDevice&) = delete;

    bool Initialize(const FVulkanRHICreateInfo& CreateInfo);
    void Shutdown();

    // IRHIDevice
    ERHIBackend GetBackend() const override { return ERHIBackend::Vulkan; }
    const FRHIDeviceCapabilities& GetCapabilities() const override { return Capabilities; }
    IRHIQueue* GetQueue(EQueueType Type = EQueueType::Graphics) override;

    TUniquePtr<IRHIBuffer> CreateBuffer(const FBufferDesc& Desc) override;
    TUniquePtr<IRHITexture> CreateTexture(const FTextureDesc& Desc) override;
    TUniquePtr<IRHISampler> CreateSampler(const FSamplerDesc& Desc) override;
    TUniquePtr<IRHIShader> CreateShader(const FShaderDesc& Desc) override;
    TUniquePtr<IRHIDescriptorSetLayout> CreateDescriptorSetLayout(
        const FRHIDescriptorSetLayoutDesc& Desc) override;
    TUniquePtr<IRHIDescriptorSet> CreateDescriptorSet(IRHIDescriptorSetLayout* Layout) override;
    void UpdateDescriptorSet(IRHIDescriptorSet* Set, const FRHIDescriptorWrite* Writes,
                             uint32 Count) override;
    TUniquePtr<IRHIPipelineLayout> CreatePipelineLayout(
        const FRHIPipelineLayoutDesc& Desc) override;
    TUniquePtr<IRHIPipeline> CreateGraphicsPipeline(const FPipelineDesc& Desc) override;
    TUniquePtr<IRHIFence> CreateFence(bool bSignaled = false) override;
    TUniquePtr<IRHISwapchain> CreateSwapchain(const FRHISwapchainDesc& Desc) override;
    TUniquePtr<IRHICommandList> CreateCommandList(
        EQueueType Queue = EQueueType::Graphics) override;

    bool Submit(IRHICommandList* CommandList, IRHIFence* SignalFence = nullptr) override;
    bool SubmitToSwapchain(IRHICommandList* CommandList, IRHISwapchain* Swapchain,
                           uint32 ImageIndex) override;
    void WaitIdle() override;

    bool ResolveTimestamps(uint32 FirstQuery, uint32 QueryCount,
                           TArray<uint64>& OutTicks) override;
    bool SavePipelineCache(const LString& FilePath) const override;
    bool LoadPipelineCache(const LString& FilePath) override;
    uint64 GetPipelineCacheSize() const override;

    uint32 GetValidationErrorCount() const override { return ValidationErrorCount.load(); }
    bool IsDeviceLost() const override { return bDeviceLost.load(); }

    // Internal Vulkan accessors
    const FVulkanDispatch& GetVk() const { return Vk; }
    VkInstance GetInstance() const { return Instance; }
    VkPhysicalDevice GetPhysicalDevice() const { return PhysicalDevice; }
    VkDevice GetDevice() const { return Device; }
    VkQueue GetGraphicsQueue() const { return GraphicsQueue; }
    uint32 GetGraphicsQueueFamily() const { return GraphicsQueueFamily; }
    VkCommandPool GetCommandPool() const { return CommandPool; }
    VkDescriptorPool GetDescriptorPool() const { return DescriptorPool; }
    VkPipelineCache GetPipelineCache() const { return PipelineCache; }
    VkQueryPool GetTimestampQueryPool() const { return TimestampQueryPool; }
    uint32 GetMaxTimestampQueries() const { return MaxTimestampQueries; }
    VmaAllocator GetAllocator() const { return Allocator; }

    void SetObjectDebugName(VkObjectType Type, uint64 Handle, const char* Name) const;
    VkRenderPass GetOrCreateRenderPass(const FVulkanRenderPassKey& Key);
    VkFramebuffer GetOrCreateFramebuffer(const FVulkanFramebufferKey& Key);
    void NotifyImageViewDestroyed(VkImageView View);
    void MarkDeviceLost() { bDeviceLost.store(true); }
    void IncrementValidationErrors() { ValidationErrorCount.fetch_add(1); }

    static VkFormat ToVkFormat(EPixelFormat Format);
    static EPixelFormat FromVkFormat(VkFormat Format);

private:
    static constexpr uint32 MaxTimestampQueries = 64;

    bool CreateInstance(const FVulkanRHICreateInfo& CreateInfo);
    bool SelectPhysicalDevice(bool bRequireSurfaceSupport);
    bool CreateLogicalDevice();
    bool CreatePoolsAndCache(const LString& PipelineCachePath);

    FVulkanDispatch Vk;
    VkInstance Instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT DebugMessenger = VK_NULL_HANDLE;
    VkPhysicalDevice PhysicalDevice = VK_NULL_HANDLE;
    VkDevice Device = VK_NULL_HANDLE;
    VkQueue GraphicsQueue = VK_NULL_HANDLE;
    FVulkanQueue GraphicsSubmission{*this, EQueueType::Graphics};
    FVulkanQueue TransferSubmission{*this, EQueueType::Transfer};
    FVulkanQueue ComputeSubmission{*this, EQueueType::Compute};
    uint32 GraphicsQueueFamily = UINT32_MAX;
    VkCommandPool CommandPool = VK_NULL_HANDLE;
    VkDescriptorPool DescriptorPool = VK_NULL_HANDLE;
    VkPipelineCache PipelineCache = VK_NULL_HANDLE;
    VkQueryPool TimestampQueryPool = VK_NULL_HANDLE;
    VmaAllocator Allocator = VK_NULL_HANDLE;

    VkPhysicalDeviceProperties PhysicalProps{};
    FRHIDeviceCapabilities Capabilities;
    LString AutoPipelineCachePath;
    bool bHasDebugUtils = false;
    std::atomic<uint32> ValidationErrorCount{0};
    std::atomic<bool> bDeviceLost{false};

    mutable std::mutex CacheMutex;
    struct FRenderPassEntry {
        FVulkanRenderPassKey Key;
        VkRenderPass Handle = VK_NULL_HANDLE;
    };
    struct FFramebufferEntry {
        FVulkanFramebufferKey Key;
        VkFramebuffer Handle = VK_NULL_HANDLE;
    };
    TArray<FRenderPassEntry> RenderPassCache;
    TArray<FFramebufferEntry> FramebufferCache;
};
