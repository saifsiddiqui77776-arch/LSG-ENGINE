#include "VulkanCommandList.h"

#include <algorithm>

#include "Assert.h"
#include "Logging.h"
#include "VulkanDevice.h"
#include "VulkanResources.h"

namespace {

struct FVkResourceStateInfo {
    VkImageLayout Layout;
    VkAccessFlags Access;
    VkPipelineStageFlags Stage;
};

FVkResourceStateInfo MapResourceState(EResourceState State) {
    switch (State) {
        case EResourceState::Undefined:
            return {VK_IMAGE_LAYOUT_UNDEFINED, 0, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT};
        case EResourceState::General:
            return {VK_IMAGE_LAYOUT_GENERAL,
                    VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT,
                    VK_PIPELINE_STAGE_ALL_COMMANDS_BIT};
        case EResourceState::VertexBuffer:
            return {VK_IMAGE_LAYOUT_UNDEFINED, VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT,
                    VK_PIPELINE_STAGE_VERTEX_INPUT_BIT};
        case EResourceState::IndexBuffer:
            return {VK_IMAGE_LAYOUT_UNDEFINED, VK_ACCESS_INDEX_READ_BIT,
                    VK_PIPELINE_STAGE_VERTEX_INPUT_BIT};
        case EResourceState::UniformBuffer:
            return {VK_IMAGE_LAYOUT_UNDEFINED, VK_ACCESS_UNIFORM_READ_BIT,
                    VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT};
        case EResourceState::ShaderRead:
            return {VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_SHADER_READ_BIT,
                    VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT};
        case EResourceState::ColorAttachment:
            return {VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                    VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                    VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
        case EResourceState::DepthStencilWrite:
            return {VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
                    VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                        VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                    VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                        VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT};
        case EResourceState::DepthStencilRead:
            return {VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,
                    VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_SHADER_READ_BIT,
                    VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                        VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT |
                        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT};
        case EResourceState::TransferSrc:
            return {VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_ACCESS_TRANSFER_READ_BIT,
                    VK_PIPELINE_STAGE_TRANSFER_BIT};
        case EResourceState::TransferDst:
            return {VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT,
                    VK_PIPELINE_STAGE_TRANSFER_BIT};
        case EResourceState::Present:
            return {VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, 0, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT};
    }
    return {VK_IMAGE_LAYOUT_UNDEFINED, 0, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT};
}

VkImageAspectFlags GetImageAspect(EPixelFormat Format) {
    if (Format == EPixelFormat::D24_UNORM_S8_UINT) {
        return VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
    }
    if (Format == EPixelFormat::D32_SFLOAT || Format == EPixelFormat::D16_UNORM) {
        return VK_IMAGE_ASPECT_DEPTH_BIT;
    }
    return VK_IMAGE_ASPECT_COLOR_BIT;
}

VkShaderStageFlags ToVkShaderStages(EShaderStageFlags Flags) {
    VkShaderStageFlags Result = 0;
    if (HasFlag(Flags, EShaderStageFlags::Vertex)) {
        Result |= VK_SHADER_STAGE_VERTEX_BIT;
    }
    if (HasFlag(Flags, EShaderStageFlags::Fragment)) {
        Result |= VK_SHADER_STAGE_FRAGMENT_BIT;
    }
    if (HasFlag(Flags, EShaderStageFlags::Compute)) {
        Result |= VK_SHADER_STAGE_COMPUTE_BIT;
    }
    return Result;
}

}  // namespace

FVulkanCommandList::FVulkanCommandList(FVulkanDevice& InDevice, VkCommandBuffer InCommandBuffer,
                                       EQueueType InQueue)
    : Device(InDevice), CommandBuffer(InCommandBuffer), Queue(InQueue) {}

FVulkanCommandList::~FVulkanCommandList() {
    if (CommandBuffer != VK_NULL_HANDLE && Device.GetCommandPool() != VK_NULL_HANDLE) {
        Device.GetVk().FreeCommandBuffers(Device.GetDevice(), Device.GetCommandPool(), 1,
                                          &CommandBuffer);
        CommandBuffer = VK_NULL_HANDLE;
    }
}

bool FVulkanCommandList::Begin() {
    if (CommandBuffer == VK_NULL_HANDLE) {
        return false;
    }
    const auto& Vk = Device.GetVk();
    if (bRecording || Vk.ResetCommandBuffer(CommandBuffer, 0) != VK_SUCCESS) return false;

    VkCommandBufferBeginInfo BeginInfo{};
    BeginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    BeginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (Vk.BeginCommandBuffer(CommandBuffer, &BeginInfo) != VK_SUCCESS) {
        return false;
    }
    bInsideRenderPass = false;
    bRecording = true;
    return true;
}

bool FVulkanCommandList::End() {
    if (!bRecording) {
        return false;
    }
    if (bInsideRenderPass) {
        EndRenderPass();
    }
    bRecording = false;
    return Device.GetVk().EndCommandBuffer(CommandBuffer) == VK_SUCCESS;
}

void FVulkanCommandList::BeginRenderPass(const FRHIRenderPassDesc& Desc) {
    if (!bRecording || bInsideRenderPass || Desc.Width == 0 || Desc.Height == 0) {
        return;
    }

    FVulkanRenderPassKey RPKey;
    FVulkanFramebufferKey FBKey;
    FBKey.Width = Desc.Width;
    FBKey.Height = Desc.Height;

    TArray<VkClearValue> Clears;

    for (int32 I = 0; I < Desc.ColorAttachments.Num(); ++I) {
        const FRHIColorAttachment& Att = Desc.ColorAttachments[I];
        auto* VkTex = static_cast<FVulkanTexture*>(Att.Texture);
        if (VkTex == nullptr) {
            return;
        }
        RPKey.ColorFormats.Add(VkTex->GetFormat());
        RPKey.ColorLoadOps.Add(Att.LoadOp);
        RPKey.ColorStoreOps.Add(Att.StoreOp);
        FBKey.Views.Add(VkTex->GetView());

        VkClearValue Clear{};
        Clear.color.float32[0] = Att.ClearColor.R;
        Clear.color.float32[1] = Att.ClearColor.G;
        Clear.color.float32[2] = Att.ClearColor.B;
        Clear.color.float32[3] = Att.ClearColor.A;
        Clears.Add(Clear);
    }

    if (Desc.DepthAttachment.Texture != nullptr) {
        auto* VkDepth = static_cast<FVulkanTexture*>(Desc.DepthAttachment.Texture);
        RPKey.DepthFormat = VkDepth->GetFormat();
        RPKey.DepthLoadOp = Desc.DepthAttachment.LoadOp;
        RPKey.DepthStoreOp = Desc.DepthAttachment.StoreOp;
        FBKey.Views.Add(VkDepth->GetView());

        VkClearValue Clear{};
        Clear.depthStencil.depth = Desc.DepthAttachment.ClearDepth;
        Clear.depthStencil.stencil = Desc.DepthAttachment.ClearStencil;
        Clears.Add(Clear);
    }

    VkRenderPass RP = Device.GetOrCreateRenderPass(RPKey);
    if (RP == VK_NULL_HANDLE) {
        return;
    }
    FBKey.RenderPass = RP;
    VkFramebuffer FB = Device.GetOrCreateFramebuffer(FBKey);
    if (FB == VK_NULL_HANDLE) {
        return;
    }

    VkRenderPassBeginInfo BeginInfo{};
    BeginInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    BeginInfo.renderPass = RP;
    BeginInfo.framebuffer = FB;
    BeginInfo.renderArea.offset = {0, 0};
    BeginInfo.renderArea.extent = {Desc.Width, Desc.Height};
    BeginInfo.clearValueCount = static_cast<uint32>(Clears.Num());
    BeginInfo.pClearValues = Clears.GetData();

    Device.GetVk().CmdBeginRenderPass(CommandBuffer, &BeginInfo, VK_SUBPASS_CONTENTS_INLINE);
    bInsideRenderPass = true;
}

void FVulkanCommandList::EndRenderPass() {
    if (!bInsideRenderPass) {
        return;
    }
    Device.GetVk().CmdEndRenderPass(CommandBuffer);
    bInsideRenderPass = false;
}

void FVulkanCommandList::SetViewport(float X, float Y, float Width, float Height, float MinDepth,
                                     float MaxDepth) {
    VkViewport Viewport{};
    Viewport.x = X;
    Viewport.y = Y;
    Viewport.width = Width;
    Viewport.height = Height;
    Viewport.minDepth = MinDepth;
    Viewport.maxDepth = MaxDepth;
    Device.GetVk().CmdSetViewport(CommandBuffer, 0, 1, &Viewport);
}

void FVulkanCommandList::SetScissor(int32 X, int32 Y, uint32 Width, uint32 Height) {
    VkRect2D Scissor{};
    Scissor.offset = {X, Y};
    Scissor.extent = {Width, Height};
    Device.GetVk().CmdSetScissor(CommandBuffer, 0, 1, &Scissor);
}

void FVulkanCommandList::SetPipeline(IRHIPipeline* Pipeline) {
    if (Pipeline == nullptr) {
        return;
    }
    auto* VkPipe = static_cast<FVulkanPipeline*>(Pipeline);
    Device.GetVk().CmdBindPipeline(CommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                   VkPipe->GetHandle());
}

void FVulkanCommandList::BindDescriptorSet(IRHIPipelineLayout* Layout, uint32 SetIndex,
                                           IRHIDescriptorSet* Set) {
    if (Layout == nullptr || Set == nullptr) {
        return;
    }
    auto* VkLayout = static_cast<FVulkanPipelineLayout*>(Layout);
    auto* VkSet = static_cast<FVulkanDescriptorSet*>(Set);
    VkDescriptorSet Handle = VkSet->GetHandle();
    Device.GetVk().CmdBindDescriptorSets(CommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                         VkLayout->GetHandle(), SetIndex, 1, &Handle, 0, nullptr);
}

void FVulkanCommandList::SetPushConstants(IRHIPipelineLayout* Layout, EShaderStageFlags Stages,
                                          uint32 Offset, uint32 Size, const void* Data) {
    if (Layout == nullptr || Data == nullptr || Size == 0) {
        return;
    }
    auto* VkLayout = static_cast<FVulkanPipelineLayout*>(Layout);
    Device.GetVk().CmdPushConstants(CommandBuffer, VkLayout->GetHandle(), ToVkShaderStages(Stages),
                                    Offset, Size, Data);
}

void FVulkanCommandList::BindVertexBuffer(uint32 Slot, IRHIBuffer* Buffer, uint64 Offset) {
    if (Buffer == nullptr) {
        return;
    }
    auto* VkBuf = static_cast<FVulkanBuffer*>(Buffer);
    VkBuffer Handle = VkBuf->GetHandle();
    VkDeviceSize VkOffset = Offset;
    Device.GetVk().CmdBindVertexBuffers(CommandBuffer, Slot, 1, &Handle, &VkOffset);
}

void FVulkanCommandList::BindIndexBuffer(IRHIBuffer* Buffer, EIndexType IndexType, uint64 Offset) {
    if (Buffer == nullptr) {
        return;
    }
    auto* VkBuf = static_cast<FVulkanBuffer*>(Buffer);
    const VkIndexType VkType =
        (IndexType == EIndexType::UInt16) ? VK_INDEX_TYPE_UINT16 : VK_INDEX_TYPE_UINT32;
    Device.GetVk().CmdBindIndexBuffer(CommandBuffer, VkBuf->GetHandle(), Offset, VkType);
}

void FVulkanCommandList::Draw(uint32 VertexCount, uint32 InstanceCount, uint32 FirstVertex,
                              uint32 FirstInstance) {
    Device.GetVk().CmdDraw(CommandBuffer, VertexCount, InstanceCount, FirstVertex, FirstInstance);
}

void FVulkanCommandList::DrawIndexed(uint32 IndexCount, uint32 InstanceCount, uint32 FirstIndex,
                                     int32 VertexOffset, uint32 FirstInstance) {
    Device.GetVk().CmdDrawIndexed(CommandBuffer, IndexCount, InstanceCount, FirstIndex,
                                  VertexOffset, FirstInstance);
}

void FVulkanCommandList::CopyBuffer(IRHIBuffer* Src, IRHIBuffer* Dst, uint64 Size,
                                    uint64 SrcOffset, uint64 DstOffset) {
    if (Src == nullptr || Dst == nullptr || Size == 0 || bInsideRenderPass) {
        return;
    }
    auto* VkSrc = static_cast<FVulkanBuffer*>(Src);
    auto* VkDst = static_cast<FVulkanBuffer*>(Dst);
    VkBufferCopy Region{};
    Region.srcOffset = SrcOffset;
    Region.dstOffset = DstOffset;
    Region.size = Size;
    Device.GetVk().CmdCopyBuffer(CommandBuffer, VkSrc->GetHandle(), VkDst->GetHandle(), 1, &Region);
}

void FVulkanCommandList::CopyBufferToTexture(IRHIBuffer* Src, IRHITexture* Dst, uint32 MipLevel) {
    if (Src == nullptr || Dst == nullptr || bInsideRenderPass || !bRecording ||
        MipLevel >= Dst->GetDesc().MipLevels) {
        return;
    }
    auto* VkSrc = static_cast<FVulkanBuffer*>(Src);
    auto* VkDst = static_cast<FVulkanTexture*>(Dst);

    VkBufferImageCopy Region{};
    Region.bufferOffset = 0;
    Region.bufferRowLength = 0;
    Region.bufferImageHeight = 0;
    Region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    Region.imageSubresource.mipLevel = MipLevel;
    Region.imageSubresource.baseArrayLayer = 0;
    Region.imageSubresource.layerCount = 1;
    Region.imageOffset = {0, 0, 0};
    Region.imageExtent = {std::max(1u, VkDst->GetWidth() >> MipLevel),
                          std::max(1u, VkDst->GetHeight() >> MipLevel), 1};

    Device.GetVk().CmdCopyBufferToImage(CommandBuffer, VkSrc->GetHandle(), VkDst->GetImage(),
                                        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &Region);
}

void FVulkanCommandList::CopyTextureToBuffer(IRHITexture* Src, IRHIBuffer* Dst, uint32 MipLevel) {
    if (Src == nullptr || Dst == nullptr || bInsideRenderPass || !bRecording ||
        MipLevel >= Src->GetDesc().MipLevels) {
        return;
    }
    auto* VkSrc = static_cast<FVulkanTexture*>(Src);
    auto* VkDst = static_cast<FVulkanBuffer*>(Dst);

    VkBufferImageCopy Region{};
    Region.bufferOffset = 0;
    Region.bufferRowLength = 0;
    Region.bufferImageHeight = 0;
    Region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    Region.imageSubresource.mipLevel = MipLevel;
    Region.imageSubresource.baseArrayLayer = 0;
    Region.imageSubresource.layerCount = 1;
    Region.imageOffset = {0, 0, 0};
    Region.imageExtent = {std::max(1u, VkSrc->GetWidth() >> MipLevel),
                          std::max(1u, VkSrc->GetHeight() >> MipLevel), 1};

    Device.GetVk().CmdCopyImageToBuffer(CommandBuffer, VkSrc->GetImage(),
                                        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VkDst->GetHandle(), 1,
                                        &Region);
}

void FVulkanCommandList::ResourceBarrier(const FRHIBarrier* Barriers, uint32 Count) {
    if (Barriers == nullptr || Count == 0 || bInsideRenderPass) {
        return;
    }
    TArray<VkBufferMemoryBarrier> BufBarriers;
    TArray<VkImageMemoryBarrier> ImgBarriers;
    VkPipelineStageFlags SrcStages = 0;
    VkPipelineStageFlags DstStages = 0;

    for (uint32 I = 0; I < Count; ++I) {
        const FRHIBarrier& B = Barriers[I];
        const FVkResourceStateInfo Before = MapResourceState(B.Before);
        const FVkResourceStateInfo After = MapResourceState(B.After);
        SrcStages |= Before.Stage;
        DstStages |= After.Stage;

        if (B.Texture != nullptr) {
            auto* VkTex = static_cast<FVulkanTexture*>(B.Texture);
            VkImageMemoryBarrier Img{};
            Img.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
            Img.srcAccessMask = Before.Access;
            Img.dstAccessMask = After.Access;
            Img.oldLayout = Before.Layout;
            Img.newLayout = After.Layout;
            Img.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            Img.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            Img.image = VkTex->GetImage();
            Img.subresourceRange.aspectMask = GetImageAspect(VkTex->GetFormat());
            Img.subresourceRange.baseMipLevel = 0;
            Img.subresourceRange.levelCount = VkTex->GetDesc().MipLevels;
            Img.subresourceRange.baseArrayLayer = 0;
            Img.subresourceRange.layerCount = 1;
            ImgBarriers.Add(Img);
        } else if (B.Buffer != nullptr) {
            auto* VkBuf = static_cast<FVulkanBuffer*>(B.Buffer);
            VkBufferMemoryBarrier Buf{};
            Buf.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
            Buf.srcAccessMask = Before.Access;
            Buf.dstAccessMask = After.Access;
            Buf.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            Buf.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            Buf.buffer = VkBuf->GetHandle();
            Buf.offset = 0;
            Buf.size = VkBuf->GetSize();
            BufBarriers.Add(Buf);
        }
    }

    if (BufBarriers.Num() == 0 && ImgBarriers.Num() == 0) {
        return;
    }
    if (SrcStages == 0) {
        SrcStages = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
    }
    if (DstStages == 0) {
        DstStages = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;
    }

    Device.GetVk().CmdPipelineBarrier(
        CommandBuffer, SrcStages, DstStages, 0, 0, nullptr, static_cast<uint32>(BufBarriers.Num()),
        BufBarriers.GetData(), static_cast<uint32>(ImgBarriers.Num()), ImgBarriers.GetData());
}

void FVulkanCommandList::WriteTimestamp(uint32 QueryIndex) {
    if (!bRecording || bInsideRenderPass || Device.GetTimestampQueryPool() == VK_NULL_HANDLE ||
        QueryIndex >= Device.GetMaxTimestampQueries()) {
        return;
    }
    const auto& Vk = Device.GetVk();
    if (!bInsideRenderPass) {
        Vk.CmdResetQueryPool(CommandBuffer, Device.GetTimestampQueryPool(), QueryIndex, 1);
    }
    Vk.CmdWriteTimestamp(CommandBuffer, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                         Device.GetTimestampQueryPool(), QueryIndex);
}

void FVulkanCommandList::BeginDebugMarker(const char* Name, const FLinearColor& Color) {
    if (!bRecording || Device.GetVk().CmdBeginDebugUtilsLabelEXT == nullptr || Name == nullptr) {
        return;
    }
    VkDebugUtilsLabelEXT Label{};
    Label.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT;
    Label.pLabelName = Name;
    Label.color[0] = Color.R;
    Label.color[1] = Color.G;
    Label.color[2] = Color.B;
    Label.color[3] = Color.A;
    Device.GetVk().CmdBeginDebugUtilsLabelEXT(CommandBuffer, &Label);
}

void FVulkanCommandList::EndDebugMarker() {
    if (!bRecording || Device.GetVk().CmdEndDebugUtilsLabelEXT == nullptr) {
        return;
    }
    Device.GetVk().CmdEndDebugUtilsLabelEXT(CommandBuffer);
}

void FVulkanCommandList::InsertDebugMarker(const char* Name, const FLinearColor& Color) {
    if (!bRecording || Device.GetVk().CmdInsertDebugUtilsLabelEXT == nullptr || Name == nullptr) {
        return;
    }
    VkDebugUtilsLabelEXT Label{};
    Label.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT;
    Label.pLabelName = Name;
    Label.color[0] = Color.R;
    Label.color[1] = Color.G;
    Label.color[2] = Color.B;
    Label.color[3] = Color.A;
    Device.GetVk().CmdInsertDebugUtilsLabelEXT(CommandBuffer, &Label);
}
