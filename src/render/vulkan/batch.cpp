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
                                         float dpiScale,
                                         std::uint32_t firstInstance,
                                         std::uint32_t instanceCount,
                                         bool includeGlyphs) {
    if (scene.batches.empty() || (instanceCount == 0 && !includeGlyphs)) {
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
    push.imageSlot = 0;

    DrawKind boundKind = DrawKind::Shape;
    VkPipelineLayout boundLayout = VK_NULL_HANDLE;
    VkPipeline boundPipeline = VK_NULL_HANDLE;
    VkDescriptorSet boundSet = VK_NULL_HANDLE;
    std::uint32_t boundSlot = 0;
    VkRect2D boundScissor{};
    bool stateSet = false;
    bool scissorSet = false;

    const std::uint64_t rangeEnd = static_cast<std::uint64_t>(firstInstance) + instanceCount;
    for (const DrawBatch& batch : scene.batches) {
        const bool isGlyph = batch.key.kind == DrawKind::Glyph;
        std::uint32_t drawFirst = 0;
        std::uint32_t drawCount = 0;
        if (isGlyph) {
            // 字形实例在下标从 0 开始的独立空间里，区间只约束形状批次：整批画或整批跳过。
            if (!includeGlyphs) {
                continue;
            }
            drawFirst = batch.firstInstance;
            drawCount = batch.instanceCount;
        } else {
            // 只画与请求区间相交的部分：离屏图层按实例区间单独渲染。
            const std::uint64_t batchEnd =
                static_cast<std::uint64_t>(batch.firstInstance) + batch.instanceCount;
            const std::uint64_t begin =
                (std::max)(static_cast<std::uint64_t>(batch.firstInstance),
                           static_cast<std::uint64_t>(firstInstance));
            const std::uint64_t end = (std::min)(batchEnd, rangeEnd);
            if (begin >= end) {
                continue;
            }
            drawFirst = static_cast<std::uint32_t>(begin);
            drawCount = static_cast<std::uint32_t>(end - begin);
        }
        // Batches that sample their own texture still bind the pass default set: the
        // image array lives in that same set, so switching image is a push constant
        // update and no state has to be rebound.
        const VkDescriptorSet set = isGlyph ? glyphBuffers_[slot].descriptorSet
                                            : instanceBuffers_[slot].descriptorSet;
        const bool samplesTexture =
            !isGlyph && (batch.key.materialKind == MaterialKind::Image ||
                         batch.key.sdfKind == SdfKind::Texture);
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
            // 换布局或描述符集时这条分支已经吃掉了本次批次，后面按纹理槽切换的
            // `else if` 不会再跑：纹理槽必须在这里按当前批次重设，否则字形批次之后
            // 的第一批 SDF 路径（菜单图标、无容器的图标按钮）会沿用上一张纹理。
            push.imageSlot = samplesTexture ? batch.key.imageSlot : 0;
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
            boundSlot = push.imageSlot;
        } else if (samplesTexture && batch.key.imageSlot != boundSlot) {
            // 换图只改推送常量：管线与描述符集都不用动。
            push.imageSlot = batch.key.imageSlot;
            api_->vkCmdPushConstants(commandBuffer,
                                     boundLayout,
                                     VK_SHADER_STAGE_VERTEX_BIT,
                                     0,
                                     static_cast<std::uint32_t>(sizeof(ScenePushConstants)),
                                     &push);
            boundSlot = push.imageSlot;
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

        const VkRect2D scissor = intersectRect(batchScissor(batch.key, extent), scenePass_.rect);
        if (scissor.extent.width == 0 || scissor.extent.height == 0) {
            continue;
        }
        if (!scissorSet || !sameScissor(scissor, boundScissor)) {
            api_->vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
            boundScissor = scissor;
            scissorSet = true;
        }

        // Four vertices expanded into a quad, one instance per shape or glyph.
        api_->vkCmdDraw(commandBuffer, 4, drawCount, 0, drawFirst);
    }
    return {};
}

} // namespace jewel::render::vulkan
