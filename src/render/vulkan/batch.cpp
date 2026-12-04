// Draw submission: walks the batches of a built scene in painting order, binds the
// pipeline of each variant, applies the scissor of each clip and issues one
// instanced draw per batch. Shape and glyph batches share the loop but not the
// pipeline, the pipeline layout or the instance buffer.

#include "render/vulkan/vulkan_internal.hpp"

namespace jewel::render::vulkan {

namespace {

VkRect2D batchScissor(const BatchKey& key, VkExtent2D extent) {
    if (!key.clipped) {
        return VkRect2D{VkOffset2D{0, 0}, extent};
    }
    return VkRect2D{VkOffset2D{key.left, key.top},
                    VkExtent2D{static_cast<std::uint32_t>(key.right - key.left),
                               static_cast<std::uint32_t>(key.bottom - key.top)}};
}

bool sameScissor(const VkRect2D& lhs, const VkRect2D& rhs) {
    return lhs.offset.x == rhs.offset.x && lhs.offset.y == rhs.offset.y &&
           lhs.extent.width == rhs.extent.width && lhs.extent.height == rhs.extent.height;
}

} // namespace

Result<void> VulkanDevice::recordBatches(VkCommandBuffer commandBuffer,
                                         const BuiltScene& scene,
                                         std::uint32_t slot,
                                         VkFormat format,
                                         VkExtent2D extent,
                                         float dpiScale) {
    if (scene.batches.empty()) {
        return {};
    }
    if (slot >= instanceBuffers_.size() || instanceBuffers_[slot].descriptorSet == VK_NULL_HANDLE) {
        return Error{ErrorCode::InvalidHandle, "no instance buffer for this frame"};
    }
    const float scale = dpiScale > 0.0f ? dpiScale : 1.0f;

    const Result<VkPipelineLayout> sceneLayout = scenePipelineLayout();
    if (!sceneLayout) {
        return sceneLayout.error();
    }
    const Result<VkPipelineLayout> glyphLayout = glyphPipelineLayout();
    if (!glyphLayout) {
        return glyphLayout.error();
    }

    ScenePushConstants push;
    push.dipToNdc[0] = 2.0f * scale / static_cast<float>(extent.width);
    // Vulkan NDC y points down, exactly like scene space, so both axes scale the
    // same way and only the origin is offset.
    push.dipToNdc[1] = 2.0f * scale / static_cast<float>(extent.height);
    push.paddingDip = 2.0f / scale;
    push.dpiScale = scale;

    DrawKind boundKind = DrawKind::Shape;
    VkPipelineLayout boundLayout = VK_NULL_HANDLE;
    VkPipeline boundPipeline = VK_NULL_HANDLE;
    VkDescriptorSet boundSet = VK_NULL_HANDLE;
    VkRect2D boundScissor{};
    bool stateSet = false;
    bool scissorSet = false;

    for (const DrawBatch& batch : scene.batches) {
        const bool isGlyph = batch.key.kind == DrawKind::Glyph;
        // Batches that sample their own texture bind the descriptor set of their slot:
        // image materials sample the color texture, path fills sample the baked distance
        // field. Everything else uses the pass default set (which carries a dummy texture).
        VkDescriptorSet set = isGlyph ? glyphBuffers_[slot].descriptorSet
                                      : instanceBuffers_[slot].descriptorSet;
        const bool samplesTexture = batch.key.materialKind == MaterialKind::Image ||
                                    batch.key.sdfKind == SdfKind::Texture;
        if (!isGlyph && samplesTexture && slot < imageSets_.size() &&
            batch.key.imageSlot < imageSets_[slot].size()) {
            set = imageSets_[slot][batch.key.imageSlot];
        }
        if (!stateSet || batch.key.kind != boundKind || set != boundSet) {
            boundKind = batch.key.kind;
            boundLayout = isGlyph ? glyphLayout.value() : sceneLayout.value();
            api_->vkCmdBindDescriptorSets(commandBuffer,
                                          VK_PIPELINE_BIND_POINT_GRAPHICS,
                                          boundLayout,
                                          0,
                                          1,
                                          &set,
                                          0,
                                          nullptr);
            api_->vkCmdPushConstants(commandBuffer,
                                     boundLayout,
                                     VK_SHADER_STAGE_VERTEX_BIT,
                                     0,
                                     static_cast<std::uint32_t>(sizeof(ScenePushConstants)),
                                     &push);
            boundSet = set;
            // Pipelines belong to a layout, so a layout switch always rebinds.
            boundPipeline = VK_NULL_HANDLE;
            stateSet = true;
        }

        const Result<VkPipeline> pipeline =
            isGlyph
                ? glyphPipeline(format, batch.key.glyphFormat)
                : scenePipeline(format, batch.key.sdfKind, batch.key.materialKind, batch.key.paint);
        if (!pipeline) {
            return pipeline.error();
        }
        if (pipeline.value() != boundPipeline) {
            boundPipeline = pipeline.value();
            api_->vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, boundPipeline);
        }

        const VkRect2D scissor = batchScissor(batch.key, extent);
        if (!scissorSet || !sameScissor(scissor, boundScissor)) {
            api_->vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
            boundScissor = scissor;
            scissorSet = true;
        }

        // Four vertices expanded into a quad, one instance per shape or glyph.
        api_->vkCmdDraw(commandBuffer, 4, batch.instanceCount, 0, batch.firstInstance);
    }
    return {};
}

} // namespace jewel::render::vulkan
