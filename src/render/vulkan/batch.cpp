// Draw submission: walks the batches of a built scene, binds one pipeline per
// variant, applies the scissor of each clip and issues one instanced draw per
// batch. Painting order is preserved.

#include "render/vulkan/vulkan_internal.hpp"

namespace jewel::render::vulkan {

Result<void> VulkanDevice::recordBatches(VkCommandBuffer commandBuffer, const BuiltScene& scene,
                                        std::uint32_t slot, VkFormat format, VkExtent2D extent,
                                        float dpiScale) {
    if (scene.batches.empty()) {
        return {};
    }
    if (slot >= instanceBuffers_.size() ||
        instanceBuffers_[slot].descriptorSet == VK_NULL_HANDLE) {
        return Error{ErrorCode::InvalidHandle, "no instance buffer for this frame"};
    }
    const float scale = dpiScale > 0.0f ? dpiScale : 1.0f;

    const Result<VkPipelineLayout> layout = scenePipelineLayout();
    if (!layout) {
        return layout.error();
    }

    ScenePushConstants push;
    push.dipToNdc[0] = 2.0f * scale / static_cast<float>(extent.width);
    // Vulkan NDC y points down, exactly like scene space, so both axes scale the
    // same way and only the origin is offset.
    push.dipToNdc[1] = 2.0f * scale / static_cast<float>(extent.height);
    push.paddingDip = 2.0f / scale;
    push.dpiScale = scale;

    VkDescriptorSet descriptorSet = instanceBuffers_[slot].descriptorSet;
    api_->vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, layout.value(), 0,
                                  1, &descriptorSet, 0, nullptr);
    api_->vkCmdPushConstants(commandBuffer, layout.value(), VK_SHADER_STAGE_VERTEX_BIT, 0,
                             static_cast<std::uint32_t>(sizeof(ScenePushConstants)), &push);

    VkPipeline boundPipeline = VK_NULL_HANDLE;
    VkRect2D boundScissor{};
    bool scissorSet = false;

    for (const DrawBatch& batch : scene.batches) {
        const Result<VkPipeline> pipeline =
            scenePipeline(format, batch.key.sdfKind, batch.key.materialKind, batch.key.paint);
        if (!pipeline) {
            return pipeline.error();
        }
        if (pipeline.value() != boundPipeline) {
            boundPipeline = pipeline.value();
            api_->vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, boundPipeline);
        }

        const VkRect2D scissor =
            batch.key.clipped
                ? VkRect2D{VkOffset2D{batch.key.left, batch.key.top},
                           VkExtent2D{static_cast<std::uint32_t>(batch.key.right - batch.key.left),
                                      static_cast<std::uint32_t>(batch.key.bottom - batch.key.top)}}
                : VkRect2D{VkOffset2D{0, 0}, extent};
        if (!scissorSet || scissor.offset.x != boundScissor.offset.x ||
            scissor.offset.y != boundScissor.offset.y ||
            scissor.extent.width != boundScissor.extent.width ||
            scissor.extent.height != boundScissor.extent.height) {
            api_->vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
            boundScissor = scissor;
            scissorSet = true;
        }

        // Four vertices expanded into a quad, one instance per shape.
        api_->vkCmdDraw(commandBuffer, 4, batch.instanceCount, 0, batch.firstInstance);
    }
    return {};
}

} // namespace jewel::render::vulkan
