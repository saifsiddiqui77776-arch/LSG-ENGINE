#pragma once

#include "RHIResources.h"
#include "VulkanLoader.h"
#include "VulkanMemory.h"

class FVulkanDevice;

class FVulkanBuffer final : public IRHIBuffer {
public:
    FVulkanBuffer(FVulkanDevice& InDevice, const FBufferDesc& InDesc, VkBuffer InBuffer,
                  VmaAllocation InAllocation, void* InMappedPtr);
    ~FVulkanBuffer() override;

    uint64 GetSize() const override { return Desc.Size; }
    EBufferUsage GetUsage() const override { return Desc.Usage; }
    bool IsHostVisible() const override { return Desc.bHostVisible; }
    void* Map() override;
    void Unmap() override;
    bool Update(const void* Data, uint64 Size, uint64 Offset = 0) override;

    VkBuffer GetHandle() const { return Buffer; }

private:
    FVulkanDevice& Device;
    FBufferDesc Desc;
    VkBuffer Buffer = VK_NULL_HANDLE;
    VmaAllocation Allocation = VK_NULL_HANDLE;
    void* MappedPtr = nullptr;
    bool bManuallyMapped = false;
};

class FVulkanTexture final : public IRHITexture {
public:
    // Owning VMA-allocated texture.
    FVulkanTexture(FVulkanDevice& InDevice, const FTextureDesc& InDesc, VkImage InImage,
                   VmaAllocation InAllocation, VkImageView InView);
    // Non-owning swapchain image wrapper (owns only its VkImageView).
    FVulkanTexture(FVulkanDevice& InDevice, const FTextureDesc& InDesc, VkImage InSwapchainImage,
                   VkImageView InView);
    ~FVulkanTexture() override;

    const FTextureDesc& GetDesc() const override { return Desc; }
    uint32 GetWidth() const override { return Desc.Width; }
    uint32 GetHeight() const override { return Desc.Height; }
    EPixelFormat GetFormat() const override { return Desc.Format; }

    VkImage GetImage() const { return Image; }
    VkImageView GetView() const { return View; }

private:
    FVulkanDevice& Device;
    FTextureDesc Desc;
    VkImage Image = VK_NULL_HANDLE;
    VmaAllocation Allocation = VK_NULL_HANDLE;
    VkImageView View = VK_NULL_HANDLE;
    bool bOwnsImage = true;
};

class FVulkanSampler final : public IRHISampler {
public:
    FVulkanSampler(FVulkanDevice& InDevice, VkSampler InSampler);
    ~FVulkanSampler() override;

    VkSampler GetHandle() const { return Sampler; }

private:
    FVulkanDevice& Device;
    VkSampler Sampler = VK_NULL_HANDLE;
};

class FVulkanShader final : public IRHIShader {
public:
    FVulkanShader(FVulkanDevice& InDevice, EShaderStage InStage, VkShaderModule InModule,
                  const LString& InEntryPoint);
    ~FVulkanShader() override;

    EShaderStage GetStage() const override { return Stage; }
    VkShaderModule GetModule() const { return Module; }
    const char* GetEntryPoint() const { return EntryPoint.c_str(); }

private:
    FVulkanDevice& Device;
    EShaderStage Stage;
    VkShaderModule Module = VK_NULL_HANDLE;
    LString EntryPoint;
};

class FVulkanDescriptorSetLayout final : public IRHIDescriptorSetLayout {
public:
    FVulkanDescriptorSetLayout(FVulkanDevice& InDevice, VkDescriptorSetLayout InLayout);
    ~FVulkanDescriptorSetLayout() override;

    VkDescriptorSetLayout GetHandle() const { return Layout; }

private:
    FVulkanDevice& Device;
    VkDescriptorSetLayout Layout = VK_NULL_HANDLE;
};

class FVulkanDescriptorSet final : public IRHIDescriptorSet {
public:
    FVulkanDescriptorSet(FVulkanDevice& InDevice, VkDescriptorSet InSet);
    ~FVulkanDescriptorSet() override;

    VkDescriptorSet GetHandle() const { return Set; }

private:
    FVulkanDevice& Device;
    VkDescriptorSet Set = VK_NULL_HANDLE;
};

class FVulkanPipelineLayout final : public IRHIPipelineLayout {
public:
    FVulkanPipelineLayout(FVulkanDevice& InDevice, VkPipelineLayout InLayout);
    ~FVulkanPipelineLayout() override;

    VkPipelineLayout GetHandle() const { return Layout; }

private:
    FVulkanDevice& Device;
    VkPipelineLayout Layout = VK_NULL_HANDLE;
};

class FVulkanPipeline final : public IRHIPipeline {
public:
    FVulkanPipeline(FVulkanDevice& InDevice, VkPipeline InPipeline);
    ~FVulkanPipeline() override;

    VkPipeline GetHandle() const { return Pipeline; }

private:
    FVulkanDevice& Device;
    VkPipeline Pipeline = VK_NULL_HANDLE;
};

class FVulkanFence final : public IRHIFence {
public:
    FVulkanFence(FVulkanDevice& InDevice, VkFence InFence);
    ~FVulkanFence() override;

    bool Wait(uint64 TimeoutNanoseconds = UINT64_MAX) override;
    void Reset() override;
    bool IsSignaled() const override;

    VkFence GetHandle() const { return Fence; }

private:
    FVulkanDevice& Device;
    VkFence Fence = VK_NULL_HANDLE;
};
