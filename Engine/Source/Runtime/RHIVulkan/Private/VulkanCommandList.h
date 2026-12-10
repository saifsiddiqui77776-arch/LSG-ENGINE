#pragma once

#include "RHICommandList.h"
#include "VulkanLoader.h"

class FVulkanDevice;

class FVulkanCommandList final : public IRHICommandList {
public:
    FVulkanCommandList(FVulkanDevice& InDevice, VkCommandBuffer InCommandBuffer, EQueueType InQueue);
    ~FVulkanCommandList() override;
    EQueueType GetQueueType() const override { return Queue; }

    bool Begin() override;
    bool End() override;

    void BeginRenderPass(const FRHIRenderPassDesc& Desc) override;
    void EndRenderPass() override;

    void SetViewport(float X, float Y, float Width, float Height, float MinDepth = 0.0f,
                     float MaxDepth = 1.0f) override;
    void SetScissor(int32 X, int32 Y, uint32 Width, uint32 Height) override;

    void SetPipeline(IRHIPipeline* Pipeline) override;
    void BindDescriptorSet(IRHIPipelineLayout* Layout, uint32 SetIndex,
                           IRHIDescriptorSet* Set) override;
    void SetPushConstants(IRHIPipelineLayout* Layout, EShaderStageFlags Stages, uint32 Offset,
                          uint32 Size, const void* Data) override;
    void BindVertexBuffer(uint32 Slot, IRHIBuffer* Buffer, uint64 Offset = 0) override;
    void BindIndexBuffer(IRHIBuffer* Buffer, EIndexType IndexType = EIndexType::UInt32,
                         uint64 Offset = 0) override;

    void Draw(uint32 VertexCount, uint32 InstanceCount = 1, uint32 FirstVertex = 0,
              uint32 FirstInstance = 0) override;
    void DrawIndexed(uint32 IndexCount, uint32 InstanceCount = 1, uint32 FirstIndex = 0,
                     int32 VertexOffset = 0, uint32 FirstInstance = 0) override;

    void CopyBuffer(IRHIBuffer* Src, IRHIBuffer* Dst, uint64 Size, uint64 SrcOffset = 0,
                    uint64 DstOffset = 0) override;
    void CopyBufferToTexture(IRHIBuffer* Src, IRHITexture* Dst, uint32 MipLevel = 0) override;
    void CopyTextureToBuffer(IRHITexture* Src, IRHIBuffer* Dst, uint32 MipLevel = 0) override;

    void ResourceBarrier(const FRHIBarrier* Barriers, uint32 Count) override;
    void WriteTimestamp(uint32 QueryIndex) override;

    void BeginDebugMarker(const char* Name, const FLinearColor& Color) override;
    void EndDebugMarker() override;
    void InsertDebugMarker(const char* Name, const FLinearColor& Color) override;

    VkCommandBuffer GetHandle() const { return CommandBuffer; }

private:
    FVulkanDevice& Device;
    VkCommandBuffer CommandBuffer = VK_NULL_HANDLE;
    EQueueType Queue;
    bool bInsideRenderPass = false;
    bool bRecording = false;
};
