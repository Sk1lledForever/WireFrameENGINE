// VulkanCommandList.cpp - thin wrappers around vkCmd* for the current frame's command buffer.

#include "RHI/Vulkan/VulkanRenderDevice.h"

namespace WireFrame {

void VulkanCommandList::SetViewport(const RHIViewport& viewport) {
    VkViewport vp{};
    vp.x = viewport.x;
    vp.y = viewport.y;
    vp.width = viewport.width;
    vp.height = viewport.height;
    vp.minDepth = viewport.minDepth;
    vp.maxDepth = viewport.maxDepth;
    vkCmdSetViewport(cmdBuffer, 0, 1, &vp);
}

void VulkanCommandList::SetScissorRect(const RHIRect& rect) {
    VkRect2D scissor{};
    scissor.offset = { rect.x, rect.y };
    scissor.extent = { rect.width, rect.height };
    vkCmdSetScissor(cmdBuffer, 0, 1, &scissor);
}

void VulkanCommandList::SetPipeline(const Ref<IPipelineState>& pipeline) {
    auto* vkPipeline = static_cast<VulkanPipelineState*>(pipeline.get());
    vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vkPipeline->pipeline);
    currentPipelineLayout = vkPipeline->layout;
}

void VulkanCommandList::SetVertexBuffer(const Ref<IBuffer>& buffer) {
    auto* vkBuffer = static_cast<VulkanBuffer*>(buffer.get());
    VkBuffer buffers[] = { vkBuffer->buffer };
    VkDeviceSize offsets[] = { 0 };
    vkCmdBindVertexBuffers(cmdBuffer, 0, 1, buffers, offsets);
}

void VulkanCommandList::SetIndexBuffer(const Ref<IBuffer>& buffer) {
    auto* vkBuffer = static_cast<VulkanBuffer*>(buffer.get());
    vkCmdBindIndexBuffer(cmdBuffer, vkBuffer->buffer, 0, VK_INDEX_TYPE_UINT32);
}

void VulkanCommandList::SetUniformBuffer(const Ref<IBuffer>& buffer) {
    if (!buffer || currentPipelineLayout == VK_NULL_HANDLE) return;
    auto* vkBuffer = static_cast<VulkanBuffer*>(buffer.get());
    vkCmdBindDescriptorSets(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, currentPipelineLayout,
        0, 1, &vkBuffer->uboDescriptorSet, 0, nullptr);
}

void VulkanCommandList::Draw(uint32_t vertexCount, uint32_t startVertex) {
    vkCmdDraw(cmdBuffer, vertexCount, 1, startVertex, 0);
}

void VulkanCommandList::DrawIndexed(uint32_t indexCount, uint32_t startIndex, int32_t baseVertex) {
    vkCmdDrawIndexed(cmdBuffer, indexCount, 1, startIndex, baseVertex, 0);
}

} // namespace WireFrame
