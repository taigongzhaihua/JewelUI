// 图层合成与模糊（设计 03 §7.2、§7.3）。
//
// 顶层合成组先渲染到离屏颜色附件，需要时做两遍可分离高斯模糊，再按整组不透明度
// 合成回父目标。父目标在合成前后以 `LOAD` 重新打开，像素因此不会丢。

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "render/vulkan/vulkan_internal.hpp"
#include "render/vulkan/vulkan_shaders.hpp"

namespace jewel::render::vulkan {

namespace {

constexpr VkImageSubresourceRange kColorRange{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

// 效果通道：与 composePipeline() 的 pass 参数一致。
enum EffectPass : std::uint32_t {
    kComposeStraight = 0, ///< 直通 alpha 合成。
    kComposePremultiplied = 1, ///< 预乘 alpha 合成。
    kBlur = 2, ///< 可分离高斯模糊的一遍。
};

// 推送常量，与 shaders/effects.hlsl 的 EffectsConstants 一致（48 字节）。
struct EffectsConstants {
    float opacity = 1.0f;
    float sigma = 0.0f;
    float sampleStep = 1.0f;
    float sampleRadius = 0.0f;
    float direction[2] = {1.0f, 0.0f};
    float texelSize[2] = {1.0f, 1.0f};
    float premultiplied = 0.0f;
    float padding0 = 0.0f;
    float padding1 = 0.0f;
    float padding2 = 0.0f;
};

VkShaderModule createModule(const VulkanApi& api, VkDevice device, const std::uint8_t* code,
                            std::size_t size) {
    VkShaderModuleCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    info.codeSize = size;
    info.pCode = reinterpret_cast<const std::uint32_t*>(code);
    VkShaderModule module = VK_NULL_HANDLE;
    if (api.vkCreateShaderModule(device, &info, nullptr, &module) != VK_SUCCESS) {
        return VK_NULL_HANDLE;
    }
    return module;
}

// 创建一个颜色附件；图层与模糊中间纹理都要能作为采样源。
bool createColorTexture(const VulkanApi& api, VkPhysicalDevice physical, VkDevice device,
                        VkExtent2D extent, VkFormat format, VkImage* image, VkDeviceMemory* memory,
                        VkImageView* view) {
    VkImageCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = format;
    info.extent = VkExtent3D{extent.width, extent.height, 1};
    info.mipLevels = 1;
    info.arrayLayers = 1;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (api.vkCreateImage(device, &info, nullptr, image) != VK_SUCCESS) {
        return false;
    }
    VkMemoryRequirements requirements{};
    api.vkGetImageMemoryRequirements(device, *image, &requirements);
    const std::optional<std::uint32_t> type = findMemoryType(
        api, physical, requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (!type.has_value()) {
        api.vkDestroyImage(device, *image, nullptr);
        return false;
    }
    VkMemoryAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocate.allocationSize = requirements.size;
    allocate.memoryTypeIndex = *type;
    if (api.vkAllocateMemory(device, &allocate, nullptr, memory) != VK_SUCCESS) {
        api.vkDestroyImage(device, *image, nullptr);
        return false;
    }
    if (api.vkBindImageMemory(device, *image, *memory, 0) != VK_SUCCESS) {
        api.vkFreeMemory(device, *memory, nullptr);
        api.vkDestroyImage(device, *image, nullptr);
        return false;
    }
    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = *image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = format;
    viewInfo.subresourceRange = kColorRange;
    if (api.vkCreateImageView(device, &viewInfo, nullptr, view) != VK_SUCCESS) {
        api.vkFreeMemory(device, *memory, nullptr);
        api.vkDestroyImage(device, *image, nullptr);
        return false;
    }
    return true;
}

void destroyColorTexture(const VulkanApi& api, VkDevice device, VkImage* image,
                         VkDeviceMemory* memory, VkImageView* view) {
    if (*view != VK_NULL_HANDLE) {
        api.vkDestroyImageView(device, *view, nullptr);
    }
    if (*image != VK_NULL_HANDLE) {
        api.vkDestroyImage(device, *image, nullptr);
    }
    if (*memory != VK_NULL_HANDLE) {
        api.vkFreeMemory(device, *memory, nullptr);
    }
    *view = VK_NULL_HANDLE;
    *image = VK_NULL_HANDLE;
    *memory = VK_NULL_HANDLE;
}

} // namespace

void VulkanDevice::destroyComposeResources() {
    if (device_ == VK_NULL_HANDLE) {
        return;
    }
    for (auto& [key, pipeline] : composePipelines_) {
        api_->vkDestroyPipeline(device_, pipeline, nullptr);
    }
    composePipelines_.clear();
    for (LayerTarget& target : layerTargets_) {
        destroyColorTexture(*api_, device_, &target.image, &target.memory, &target.view);
        destroyColorTexture(*api_, device_, &target.blurImage, &target.blurMemory, &target.blurView);
        target = {};
    }
    layerTargets_.clear();
    composeSets_.clear();
    if (composePool_ != VK_NULL_HANDLE) {
        api_->vkDestroyDescriptorPool(device_, composePool_, nullptr);
        composePool_ = VK_NULL_HANDLE;
    }
    if (composeSetLayout_ != VK_NULL_HANDLE) {
        api_->vkDestroyDescriptorSetLayout(device_, composeSetLayout_, nullptr);
        composeSetLayout_ = VK_NULL_HANDLE;
    }
    if (composeLayout_ != VK_NULL_HANDLE) {
        api_->vkDestroyPipelineLayout(device_, composeLayout_, nullptr);
        composeLayout_ = VK_NULL_HANDLE;
    }
    if (composeSampler_ != VK_NULL_HANDLE) {
        api_->vkDestroySampler(device_, composeSampler_, nullptr);
        composeSampler_ = VK_NULL_HANDLE;
    }
}

Result<VkPipelineLayout> VulkanDevice::composePipelineLayout() {
    if (composeLayout_ != VK_NULL_HANDLE) {
        return composeLayout_;
    }

    VkDescriptorSetLayoutBinding bindings[2]{};
    bindings[0].binding = 0;
    bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
    bindings[0].descriptorCount = 1;
    bindings[0].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    bindings[1].binding = 1;
    bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    bindings[1].descriptorCount = 1;
    bindings[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = 2;
    layoutInfo.pBindings = bindings;
    if (const Result<void> created = check(
            api_->vkCreateDescriptorSetLayout(device_, &layoutInfo, nullptr, &composeSetLayout_),
            "vkCreateDescriptorSetLayout");
        !created) {
        return created.error();
    }

    // 每个图层序号两个描述符集：一个读图层纹理，一个读模糊中间纹理。
    constexpr std::uint32_t kSetsPerSlot = kMaxComposeLayers * 2;
    constexpr std::uint32_t kSets = kFramesInFlight * kSetsPerSlot;
    VkDescriptorPoolSize sizes[2]{};
    sizes[0].type = VK_DESCRIPTOR_TYPE_SAMPLER;
    sizes[0].descriptorCount = kSets;
    sizes[1].type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    sizes[1].descriptorCount = kSets;
    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.maxSets = kSets;
    poolInfo.poolSizeCount = 2;
    poolInfo.pPoolSizes = sizes;
    if (const Result<void> created =
            check(api_->vkCreateDescriptorPool(device_, &poolInfo, nullptr, &composePool_),
                  "vkCreateDescriptorPool");
        !created) {
        return created.error();
    }
    std::array<VkDescriptorSetLayout, kSets> layouts{};
    layouts.fill(composeSetLayout_);
    VkDescriptorSetAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocate.descriptorPool = composePool_;
    allocate.descriptorSetCount = kSets;
    allocate.pSetLayouts = layouts.data();
    std::array<VkDescriptorSet, kSets> sets{};
    if (const Result<void> allocated =
            check(api_->vkAllocateDescriptorSets(device_, &allocate, sets.data()),
                  "vkAllocateDescriptorSets");
        !allocated) {
        return allocated.error();
    }
    composeSets_.resize(kFramesInFlight);
    for (std::uint32_t slot = 0; slot < kFramesInFlight; ++slot) {
        const auto first = static_cast<std::ptrdiff_t>(slot) * kSetsPerSlot;
        composeSets_[slot].assign(sets.begin() + first, sets.begin() + first + kSetsPerSlot);
    }

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.maxLod = 0.25f;
    if (const Result<void> created =
            check(api_->vkCreateSampler(device_, &samplerInfo, nullptr, &composeSampler_),
                  "vkCreateSampler");
        !created) {
        return created.error();
    }

    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    pushRange.offset = 0;
    pushRange.size = sizeof(EffectsConstants);
    VkPipelineLayoutCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    info.setLayoutCount = 1;
    info.pSetLayouts = &composeSetLayout_;
    info.pushConstantRangeCount = 1;
    info.pPushConstantRanges = &pushRange;
    if (const Result<void> created =
            check(api_->vkCreatePipelineLayout(device_, &info, nullptr, &composeLayout_),
                  "vkCreatePipelineLayout");
        !created) {
        return created.error();
    }
    return composeLayout_;
}

Result<VkPipeline> VulkanDevice::composePipeline(VkFormat format, std::uint32_t pass) {
    const auto key = std::make_pair(format, pass);
    if (const auto found = composePipelines_.find(key); found != composePipelines_.end()) {
        return found->second;
    }
    const Result<VkPipelineLayout> layout = composePipelineLayout();
    if (!layout) {
        return layout.error();
    }
    const VkShaderModule vertexShader = createModule(*api_, device_, EffectsVS, EffectsVSSize);
    const char* entry = "PSCompose";
    const std::uint8_t* pixelCode = EffectsComposePS;
    std::size_t pixelSize = EffectsComposePSSize;
    if (pass == kBlur) {
        entry = "PSBlur";
        pixelCode = EffectsBlurPS;
        pixelSize = EffectsBlurPSSize;
    } else if (pass == kComposePremultiplied) {
        entry = "PSComposePremultiplied";
        pixelCode = EffectsComposePremultipliedPS;
        pixelSize = EffectsComposePremultipliedPSSize;
    }
    const VkShaderModule pixelShader = createModule(*api_, device_, pixelCode, pixelSize);
    if (vertexShader == VK_NULL_HANDLE || pixelShader == VK_NULL_HANDLE) {
        if (vertexShader != VK_NULL_HANDLE) {
            api_->vkDestroyShaderModule(device_, vertexShader, nullptr);
        }
        if (pixelShader != VK_NULL_HANDLE) {
            api_->vkDestroyShaderModule(device_, pixelShader, nullptr);
        }
        return Error{ErrorCode::Internal, "the effect shaders could not be created"};
    }

    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vertexShader;
    stages[0].pName = "VSMain";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = pixelShader;
    stages[1].pName = entry;

    VkPipelineVertexInputStateCreateInfo vertexInput{};
    vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    VkPipelineInputAssemblyStateCreateInfo assembly{};
    assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkPipelineViewportStateCreateInfo viewport{};
    viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo raster{};
    raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    raster.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisample{};
    multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineColorBlendAttachmentState blendAttachment{};
    blendAttachment.blendEnable = pass == kBlur ? VK_FALSE : VK_TRUE;
    if (pass == kComposePremultiplied) {
        blendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
    } else {
        blendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    }
    blendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
    blendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    blendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
    blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                     VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo blend{};
    blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blend.attachmentCount = 1;
    blend.pAttachments = &blendAttachment;

    const VkDynamicState dynamicStates[2]{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic{};
    dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamic.dynamicStateCount = 2;
    dynamic.pDynamicStates = dynamicStates;

    VkPipelineRenderingCreateInfo rendering{};
    rendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachmentFormats = &format;

    VkGraphicsPipelineCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    info.pNext = &rendering;
    info.stageCount = 2;
    info.pStages = stages;
    info.pVertexInputState = &vertexInput;
    info.pInputAssemblyState = &assembly;
    info.pViewportState = &viewport;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &multisample;
    info.pColorBlendState = &blend;
    info.pDynamicState = &dynamic;
    info.layout = layout.value();
    info.renderPass = VK_NULL_HANDLE;

    VkPipeline pipeline = VK_NULL_HANDLE;
    const Result<void> result =
        check(api_->vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline),
              "vkCreateGraphicsPipelines");
    api_->vkDestroyShaderModule(device_, vertexShader, nullptr);
    api_->vkDestroyShaderModule(device_, pixelShader, nullptr);
    if (!result) {
        return result.error();
    }
    composePipelines_.emplace(key, pipeline);
    return pipeline;
}

Result<LayerTarget*> VulkanDevice::layerTarget(std::uint32_t slot, std::uint32_t index,
                                               VkExtent2D extent, VkFormat format) {
    if (slot >= kFramesInFlight || index >= kMaxComposeLayers) {
        return Error{ErrorCode::InvalidArgument, "the layer target index is out of range"};
    }
    if (layerTargets_.size() < static_cast<std::size_t>(kFramesInFlight * kMaxComposeLayers)) {
        layerTargets_.resize(static_cast<std::size_t>(kFramesInFlight * kMaxComposeLayers));
    }
    LayerTarget& target = layerTargets_[slot * kMaxComposeLayers + index];
    if (target.image != VK_NULL_HANDLE && target.extent.width == extent.width &&
        target.extent.height == extent.height && target.format == format) {
        return &target;
    }
    destroyColorTexture(*api_, device_, &target.image, &target.memory, &target.view);
    destroyColorTexture(*api_, device_, &target.blurImage, &target.blurMemory, &target.blurView);
    target.extent = extent;
    target.format = format;
    if (!createColorTexture(*api_, physicalDevice_, device_, extent, format, &target.image,
                            &target.memory, &target.view)) {
        target = {};
        return Error{ErrorCode::Unsupported, "a layer target could not be created"};
    }
    return &target;
}

Result<void> VulkanDevice::compositeLayer(VkCommandBuffer commandBuffer, const BuiltScene& scene,
                                          std::uint32_t index, std::uint32_t slot, VkFormat format,
                                          VkExtent2D extent, float dpiScale, VkImage targetImage,
                                          VkImageView targetView) {
    const Result<VkPipelineLayout> layout = composePipelineLayout();
    if (!layout) {
        return layout.error();
    }
    const std::uint32_t layerIndex = index % kMaxComposeLayers;
    const Result<LayerTarget*> resolved = layerTarget(slot, layerIndex, extent, format);
    if (!resolved) {
        return resolved.error();
    }
    LayerTarget& layer = *resolved.value();
    const LayerSpan& span = scene.layers[index];
    const bool blurred = span.blurRadius > 0.0f;

    // 父目标先让位：结束它的渲染作用域（内容保留），图层画完再重新打开。
    endColorTarget(*api_, commandBuffer, targetImage, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

    beginColorTarget(*api_, commandBuffer, layer.image, layer.view, extent);
    drawClearTriangle(*api_, commandBuffer, extent, ClearColor{0.0f, 0.0f, 0.0f, 0.0f}, pipeline_,
                      pipelineLayout_);
    if (const Result<void> drawn =
            recordBatches(commandBuffer, scene, slot, format, extent, dpiScale, span.firstInstance,
                          span.instanceCount);
        !drawn) {
        return drawn;
    }
    endColorTarget(*api_, commandBuffer, layer.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    VkDescriptorSet sourceSet = composeSets_[slot][layerIndex * 2];
    VkDescriptorSet blurSet = composeSets_[slot][layerIndex * 2 + 1];
    VkDescriptorImageInfo samplerInfo{};
    samplerInfo.sampler = composeSampler_;
    VkDescriptorImageInfo imageInfo{};
    imageInfo.imageView = layer.view;
    imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    VkWriteDescriptorSet writes[2]{};
    writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[0].dstSet = sourceSet;
    writes[0].dstBinding = 0;
    writes[0].descriptorCount = 1;
    writes[0].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
    writes[0].pImageInfo = &samplerInfo;
    writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[1].dstSet = sourceSet;
    writes[1].dstBinding = 1;
    writes[1].descriptorCount = 1;
    writes[1].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    writes[1].pImageInfo = &imageInfo;
    api_->vkUpdateDescriptorSets(device_, 2, writes, 0, nullptr);

    const std::uint32_t composePass = kComposePremultiplied;
    if (blurred) {
        if (layer.blurImage == VK_NULL_HANDLE &&
            !createColorTexture(*api_, physicalDevice_, device_, extent, format, &layer.blurImage,
                                &layer.blurMemory, &layer.blurView)) {
            return Error{ErrorCode::Unsupported, "a layer blur target could not be created"};
        }

        // 模糊半径是场景 DIP：核支撑就是半径（像素），σ 取半径的三分之一，使视觉扩散
        // 大致等于半径本身，而不是两三倍。
        const float scale = dpiScale > 0.0f ? dpiScale : 1.0f;
        // σ 取半径本身，核支撑到 3σ，得到设计里"类高斯"的强度。
        const float sigma = (std::max)(span.blurRadius * scale, 0.5f);
        const float support = sigma * 3.0f;
        const float taps = std::clamp(std::ceil(support), 1.0f, 24.0f);
        EffectsConstants constants;
        constants.sigma = sigma;
        constants.sampleRadius = taps;
        constants.sampleStep = (std::max)(support / taps, 1.0f);
        constants.texelSize[0] = 1.0f / static_cast<float>(extent.width);
        constants.texelSize[1] = 1.0f / static_cast<float>(extent.height);

        const Result<VkPipeline> blurPipeline = composePipeline(format, kBlur);
        if (!blurPipeline) {
            return blurPipeline.error();
        }
        // 水平：图层 → 中间纹理。图层内容从透明清屏开始累积，已经是预乘 alpha。
        constants.direction[0] = 1.0f;
        constants.direction[1] = 0.0f;
        constants.premultiplied = 1.0f;
        beginColorTarget(*api_, commandBuffer, layer.blurImage, layer.blurView, extent);
        api_->vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                blurPipeline.value());
        api_->vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                      layout.value(), 0, 1, &sourceSet, 0, nullptr);
        api_->vkCmdPushConstants(commandBuffer, layout.value(), VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                                 static_cast<std::uint32_t>(sizeof(EffectsConstants)), &constants);
        api_->vkCmdDraw(commandBuffer, 3, 1, 0, 0);
        endColorTarget(*api_, commandBuffer, layer.blurImage,
                       VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        // 垂直：中间纹理 → 图层（输入已预乘，输出也预乘）。
        VkDescriptorImageInfo blurInfo{};
        blurInfo.imageView = layer.blurView;
        blurInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        VkWriteDescriptorSet blurWrite{};
        blurWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        blurWrite.dstSet = blurSet;
        blurWrite.dstBinding = 1;
        blurWrite.descriptorCount = 1;
        blurWrite.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        blurWrite.pImageInfo = &blurInfo;
        api_->vkUpdateDescriptorSets(device_, 1, &blurWrite, 0, nullptr);
        VkDescriptorSet samplerOnly = blurSet;
        VkWriteDescriptorSet samplerWrite{};
        samplerWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        samplerWrite.dstSet = samplerOnly;
        samplerWrite.dstBinding = 0;
        samplerWrite.descriptorCount = 1;
        samplerWrite.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
        samplerWrite.pImageInfo = &samplerInfo;
        api_->vkUpdateDescriptorSets(device_, 1, &samplerWrite, 0, nullptr);

        constants.direction[0] = 0.0f;
        constants.direction[1] = 1.0f;
        constants.premultiplied = 1.0f;
        beginColorTarget(*api_, commandBuffer, layer.image, layer.view, extent);
        api_->vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                blurPipeline.value());
        api_->vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                      layout.value(), 0, 1, &blurSet, 0, nullptr);
        api_->vkCmdPushConstants(commandBuffer, layout.value(), VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                                 static_cast<std::uint32_t>(sizeof(EffectsConstants)), &constants);
        api_->vkCmdDraw(commandBuffer, 3, 1, 0, 0);
        endColorTarget(*api_, commandBuffer, layer.image,
                       VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }

    resumeColorTarget(*api_, commandBuffer, targetImage, targetView, extent);

    const Result<VkPipeline> pipeline = composePipeline(format, composePass);
    if (!pipeline) {
        return pipeline.error();
    }
    // 合成只覆盖组包围盒外扩 blurRadius 的区域；再往外没有任何内容。
    const float scale = dpiScale > 0.0f ? dpiScale : 1.0f;
    const float grow = (std::max)(span.blurRadius, 0.0f) * 3.0f + 2.0f / scale;
    jewel::Rect reach{span.bounds.x - grow, span.bounds.y - grow, span.bounds.width + 2.0f * grow,
                      span.bounds.height + 2.0f * grow};
    if (span.clip.has_value()) {
        // 组打开时的裁剪（例如卡片圆角矩形）是硬边界：模糊不能溢出它。
        reach = reach.intersected(*span.clip);
    }
    const std::int32_t left = (std::max)(static_cast<std::int32_t>(std::floor(reach.x * scale)), 0);
    const std::int32_t top = (std::max)(static_cast<std::int32_t>(std::floor(reach.y * scale)), 0);
    const std::int32_t right = (std::min)(
        static_cast<std::int32_t>(std::ceil(reach.right() * scale)),
        static_cast<std::int32_t>(extent.width));
    const std::int32_t bottom = (std::min)(
        static_cast<std::int32_t>(std::ceil(reach.bottom() * scale)),
        static_cast<std::int32_t>(extent.height));
    if (right <= left || bottom <= top) {
        return {};
    }
    EffectsConstants constants;
    constants.opacity = span.opacity;
    api_->vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.value());
    api_->vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, layout.value(), 0,
                                  1, &sourceSet, 0, nullptr);
    api_->vkCmdPushConstants(commandBuffer, layout.value(), VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                             static_cast<std::uint32_t>(sizeof(EffectsConstants)), &constants);
    const VkRect2D scissor{VkOffset2D{left, top},
                           VkExtent2D{static_cast<std::uint32_t>(right - left),
                                      static_cast<std::uint32_t>(bottom - top)}};
    api_->vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
    api_->vkCmdDraw(commandBuffer, 3, 1, 0, 0);
    return {};
}

Result<void> VulkanDevice::recordScene(VkCommandBuffer commandBuffer, const BuiltScene& scene,
                                       std::uint32_t slot, VkFormat format, VkExtent2D extent,
                                       VkImage targetImage, VkImageView targetView, float dpiScale,
                                       const ClearColor& clearColor) {
    if (const Result<void> pipeline = ensurePipeline(format); !pipeline) {
        return pipeline;
    }
    beginColorTarget(*api_, commandBuffer, targetImage, targetView, extent);
    drawClearTriangle(*api_, commandBuffer, extent, clearColor, pipeline_, pipelineLayout_);

    // 只有顶层合成组走离屏路径；嵌套组的不透明度已由 UI 层折进条目。
    std::uint32_t cursor = 0;
    for (std::uint32_t index = 0; index < scene.layers.size(); ++index) {
        const LayerSpan& span = scene.layers[index];
        if (span.parent != kRootLayerSpan || span.instanceCount == 0 ||
            span.firstInstance < cursor) {
            continue;
        }
        if (span.firstInstance > cursor) {
            if (const Result<void> before = recordBatches(commandBuffer, scene, slot, format, extent,
                                                         dpiScale, cursor,
                                                         span.firstInstance - cursor);
                !before) {
                return before;
            }
        }
        if (const Result<void> composed = compositeLayer(commandBuffer, scene, index, slot, format,
                                                        extent, dpiScale, targetImage, targetView);
            !composed) {
            return composed;
        }
        cursor = span.firstInstance + span.instanceCount;
    }

    // 渲染作用域保持打开：调用方随后用 `endColorTarget()` 转到最终布局。
    if (const Result<void> batches =
            recordBatches(commandBuffer, scene, slot, format, extent, dpiScale, cursor,
                          0xFFFFFFFFu - cursor);
        !batches) {
        return batches;
    }
    return {};
}

} // namespace jewel::render::vulkan
