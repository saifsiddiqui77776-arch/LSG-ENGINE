#pragma once

#include "CoreTypes.h"
#include "Math/Color.h"
#include "RHIResources.h"

/** Command recording interface for graphics, transfer, barriers, timestamps and debug markers. */
class IRHICommandList {
public:
    virtual ~IRHICommandList() = default;
    virtual EQueueType GetQueueType() const = 0;

    virtual bool Begin() = 0;
    virtual bool End() = 0;

    virtual void BeginRenderPass(const FRHIRenderPassDesc& Desc) = 0;
    virtual void EndRenderPass() = 0;

    virtual void SetViewport(float X, float Y, float Width, float Height, float MinDepth = 0.0f,
                             float MaxDepth = 1.0f) = 0;
    virtual void SetScissor(int32 X, int32 Y, uint32 Width, uint32 Height) = 0;

    virtual void SetPipeline(IRHIPipeline* Pipeline) = 0;
    virtual void BindDescriptorSet(IRHIPipelineLayout* Layout, uint32 SetIndex,
                                   IRHIDescriptorSet* Set) = 0;
    virtual void SetPushConstants(IRHIPipelineLayout* Layout, EShaderStageFlags Stages,
                                  uint32 Offset, uint32 Size, const void* Data) = 0;
    virtual void BindVertexBuffer(uint32 Slot, IRHIBuffer* Buffer, uint64 Offset = 0) = 0;
    virtual void BindIndexBuffer(IRHIBuffer* Buffer, EIndexType IndexType = EIndexType::UInt32,
                                 uint64 Offset = 0) = 0;

    virtual void Draw(uint32 VertexCount, uint32 InstanceCount = 1, uint32 FirstVertex = 0,
                      uint32 FirstInstance = 0) = 0;
    virtual void DrawIndexed(uint32 IndexCount, uint32 InstanceCount = 1, uint32 FirstIndex = 0,
                             int32 VertexOffset = 0, uint32 FirstInstance = 0) = 0;

    virtual void CopyBuffer(IRHIBuffer* Src, IRHIBuffer* Dst, uint64 Size, uint64 SrcOffset = 0,
                            uint64 DstOffset = 0) = 0;
    virtual void CopyBufferToTexture(IRHIBuffer* Src, IRHITexture* Dst, uint32 MipLevel = 0) = 0;
    virtual void CopyTextureToBuffer(IRHITexture* Src, IRHIBuffer* Dst, uint32 MipLevel = 0) = 0;

    virtual void ResourceBarrier(const FRHIBarrier* Barriers, uint32 Count) = 0;
    virtual void WriteTimestamp(uint32 QueryIndex) = 0;

    virtual void BeginDebugMarker(const char* Name,
                                  const FLinearColor& Color = FLinearColor(0.2f, 0.6f, 1.0f, 1.0f)) = 0;
    virtual void EndDebugMarker() = 0;
    virtual void InsertDebugMarker(const char* Name,
                                   const FLinearColor& Color = FLinearColor(0.2f, 0.6f, 1.0f, 1.0f)) = 0;
};
