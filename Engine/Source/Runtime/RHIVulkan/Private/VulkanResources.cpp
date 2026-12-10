#include "VulkanResources.h"

#include <cstring>

#include "VulkanDevice.h"

FVulkanBuffer::FVulkanBuffer(FVulkanDevice& InDevice, const FBufferDesc& InDesc, VkBuffer InBuffer,
                             VmaAllocation InAllocation, void* InMappedPtr)
    : Device(InDevice),
      Desc(InDesc),
      Buffer(InBuffer),
      Allocation(InAllocation),
      MappedPtr(InMappedPtr) {}

FVulkanBuffer::~FVulkanBuffer() {
    if (bManuallyMapped && Allocation != VK_NULL_HANDLE) {
        vmaUnmapMemory(Device.GetAllocator(), Allocation);
        bManuallyMapped = false;
    }
    if (Buffer != VK_NULL_HANDLE && Allocation != VK_NULL_HANDLE) {
        vmaDestroyBuffer(Device.GetAllocator(), Buffer, Allocation);
    }
    Buffer = VK_NULL_HANDLE;
    Allocation = VK_NULL_HANDLE;
    MappedPtr = nullptr;
}

void* FVulkanBuffer::Map() {
    if (!Desc.bHostVisible || Allocation == VK_NULL_HANDLE) {
        return nullptr;
    }
    if (MappedPtr != nullptr) {
        if (vmaInvalidateAllocation(Device.GetAllocator(), Allocation, 0, VK_WHOLE_SIZE) != VK_SUCCESS)
            return nullptr;
        return MappedPtr;
    }
    void* Ptr = nullptr;
    if (vmaMapMemory(Device.GetAllocator(), Allocation, &Ptr) != VK_SUCCESS) {
        return nullptr;
    }
    bManuallyMapped = true;
    MappedPtr = Ptr;
    if (vmaInvalidateAllocation(Device.GetAllocator(), Allocation, 0, VK_WHOLE_SIZE) != VK_SUCCESS) {
        Unmap();
        return nullptr;
    }
    return Ptr;
}

void FVulkanBuffer::Unmap() {
    // VMA may keep the allocation persistently mapped; API Unmap still publishes CPU writes.
    if (MappedPtr != nullptr && Allocation != VK_NULL_HANDLE)
        vmaFlushAllocation(Device.GetAllocator(), Allocation, 0, VK_WHOLE_SIZE);
    if (bManuallyMapped && Allocation != VK_NULL_HANDLE) {
        vmaUnmapMemory(Device.GetAllocator(), Allocation);
        bManuallyMapped = false;
        MappedPtr = nullptr;
    }
}

bool FVulkanBuffer::Update(const void* Data, uint64 Size, uint64 Offset) {
    if (Data == nullptr || Size == 0 || Offset > Desc.Size || Size > Desc.Size - Offset ||
        !Desc.bHostVisible) {
        return false;
    }
    const bool bWasMapped = (MappedPtr != nullptr) || bManuallyMapped;
    void* Base = MappedPtr != nullptr ? MappedPtr : Map();
    if (Base == nullptr) {
        return false;
    }
    std::memcpy(static_cast<uint8*>(Base) + Offset, Data, static_cast<size_t>(Size));
    const VkResult Result = vmaFlushAllocation(Device.GetAllocator(), Allocation, Offset, Size);
    if (!bWasMapped) {
        Unmap();
    }
    return Result == VK_SUCCESS;
}

FVulkanTexture::FVulkanTexture(FVulkanDevice& InDevice, const FTextureDesc& InDesc, VkImage InImage,
                               VmaAllocation InAllocation, VkImageView InView)
    : Device(InDevice),
      Desc(InDesc),
      Image(InImage),
      Allocation(InAllocation),
      View(InView),
      bOwnsImage(true) {}

FVulkanTexture::FVulkanTexture(FVulkanDevice& InDevice, const FTextureDesc& InDesc,
                               VkImage InSwapchainImage, VkImageView InView)
    : Device(InDevice),
      Desc(InDesc),
      Image(InSwapchainImage),
      Allocation(VK_NULL_HANDLE),
      View(InView),
      bOwnsImage(false) {}

FVulkanTexture::~FVulkanTexture() {
    const auto& Vk = Device.GetVk();
    if (View != VK_NULL_HANDLE) {
        Device.NotifyImageViewDestroyed(View);
        Vk.DestroyImageView(Device.GetDevice(), View, nullptr);
        View = VK_NULL_HANDLE;
    }
    if (bOwnsImage && Image != VK_NULL_HANDLE && Allocation != VK_NULL_HANDLE) {
        vmaDestroyImage(Device.GetAllocator(), Image, Allocation);
    }
    Image = VK_NULL_HANDLE;
    Allocation = VK_NULL_HANDLE;
}

FVulkanSampler::FVulkanSampler(FVulkanDevice& InDevice, VkSampler InSampler)
    : Device(InDevice), Sampler(InSampler) {}

FVulkanSampler::~FVulkanSampler() {
    if (Sampler != VK_NULL_HANDLE) {
        Device.GetVk().DestroySampler(Device.GetDevice(), Sampler, nullptr);
        Sampler = VK_NULL_HANDLE;
    }
}

FVulkanShader::FVulkanShader(FVulkanDevice& InDevice, EShaderStage InStage, VkShaderModule InModule,
                             const LString& InEntryPoint)
    : Device(InDevice), Stage(InStage), Module(InModule), EntryPoint(InEntryPoint) {}

FVulkanShader::~FVulkanShader() {
    if (Module != VK_NULL_HANDLE) {
        Device.GetVk().DestroyShaderModule(Device.GetDevice(), Module, nullptr);
        Module = VK_NULL_HANDLE;
    }
}

FVulkanDescriptorSetLayout::FVulkanDescriptorSetLayout(FVulkanDevice& InDevice,
                                                       VkDescriptorSetLayout InLayout)
    : Device(InDevice), Layout(InLayout) {}

FVulkanDescriptorSetLayout::~FVulkanDescriptorSetLayout() {
    if (Layout != VK_NULL_HANDLE) {
        Device.GetVk().DestroyDescriptorSetLayout(Device.GetDevice(), Layout, nullptr);
        Layout = VK_NULL_HANDLE;
    }
}

FVulkanDescriptorSet::FVulkanDescriptorSet(FVulkanDevice& InDevice, VkDescriptorSet InSet)
    : Device(InDevice), Set(InSet) {}

FVulkanDescriptorSet::~FVulkanDescriptorSet() {
    if (Set != VK_NULL_HANDLE && Device.GetDescriptorPool() != VK_NULL_HANDLE) {
        Device.GetVk().FreeDescriptorSets(Device.GetDevice(), Device.GetDescriptorPool(), 1, &Set);
        Set = VK_NULL_HANDLE;
    }
}

FVulkanPipelineLayout::FVulkanPipelineLayout(FVulkanDevice& InDevice, VkPipelineLayout InLayout)
    : Device(InDevice), Layout(InLayout) {}

FVulkanPipelineLayout::~FVulkanPipelineLayout() {
    if (Layout != VK_NULL_HANDLE) {
        Device.GetVk().DestroyPipelineLayout(Device.GetDevice(), Layout, nullptr);
        Layout = VK_NULL_HANDLE;
    }
}

FVulkanPipeline::FVulkanPipeline(FVulkanDevice& InDevice, VkPipeline InPipeline)
    : Device(InDevice), Pipeline(InPipeline) {}

FVulkanPipeline::~FVulkanPipeline() {
    if (Pipeline != VK_NULL_HANDLE) {
        Device.GetVk().DestroyPipeline(Device.GetDevice(), Pipeline, nullptr);
        Pipeline = VK_NULL_HANDLE;
    }
}

FVulkanFence::FVulkanFence(FVulkanDevice& InDevice, VkFence InFence)
    : Device(InDevice), Fence(InFence) {}

FVulkanFence::~FVulkanFence() {
    if (Fence != VK_NULL_HANDLE) {
        Device.GetVk().DestroyFence(Device.GetDevice(), Fence, nullptr);
        Fence = VK_NULL_HANDLE;
    }
}

bool FVulkanFence::Wait(uint64 TimeoutNanoseconds) {
    if (Fence == VK_NULL_HANDLE) {
        return false;
    }
    const VkResult Result =
        Device.GetVk().WaitForFences(Device.GetDevice(), 1, &Fence, VK_TRUE, TimeoutNanoseconds);
    if (Result == VK_ERROR_DEVICE_LOST) {
        Device.MarkDeviceLost();
    }
    return Result == VK_SUCCESS;
}

void FVulkanFence::Reset() {
    if (Fence != VK_NULL_HANDLE) {
        Device.GetVk().ResetFences(Device.GetDevice(), 1, &Fence);
    }
}

bool FVulkanFence::IsSignaled() const {
    if (Fence == VK_NULL_HANDLE) {
        return false;
    }
    return Device.GetVk().GetFenceStatus(Device.GetDevice(), Fence) == VK_SUCCESS;
}
