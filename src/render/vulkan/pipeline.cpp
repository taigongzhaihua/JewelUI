// Scene pipelines: one shared layout plus one cached pipeline per
// (format, SdfKind, MaterialKind) variant. The variant is baked in through
// specialization constants, so the fragment shader has no material or shape
// branches at run time.

#include <array>
#include <cstddef>

#include "render/vulkan/vulkan_internal.hpp"
#include "render/vulkan/vulkan_shaders.hpp"

namespace jewel::render::vulkan {

namespace {

VkShaderModule
createModule(const VulkanApi& api, VkDevice device, const std::uint8_t* code, std::size_t size) {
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

/// Matches the constant_id numbering in shaders/ui.hlsl.
struct SceneSpecialization {
    std::uint32_t sdfKind = 0;
    std::uint32_t materialKind = 0;
    std::uint32_t paint = 0;
};

} // namespace

void VulkanDevice::destroyScenePipelines() {
    if (device_ == VK_NULL_HANDLE) {
        return;
    }
    for (auto& [key, pipeline] : scenePipelines_) {
        api_->vkDestroyPipeline(device_, pipeline, nullptr);
    }
    scenePipelines_.clear();
    for (auto& [key, pipeline] : glyphPipelines_) {
        api_->vkDestroyPipeline(device_, pipeline, nullptr);
    }
    glyphPipelines_.clear();
    if (glyphLayout_ != VK_NULL_HANDLE) {
        api_->vkDestroyPipelineLayout(device_, glyphLayout_, nullptr);
        glyphLayout_ = VK_NULL_HANDLE;
    }
    if (sceneLayout_ != VK_NULL_HANDLE) {
        api_->vkDestroyPipelineLayout(device_, sceneLayout_, nullptr);
        sceneLayout_ = VK_NULL_HANDLE;
    }
}

Result<VkPipelineLayout> VulkanDevice::scenePipelineLayout() {
    if (sceneLayout_ != VK_NULL_HANDLE) {
        return sceneLayout_;
    }
    if (const Result<void> descriptors = ensureSceneDescriptorSet(); !descriptors) {
        return descriptors.error();
    }

    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    pushRange.offset = 0;
    pushRange.size = sizeof(ScenePushConstants);

    VkPipelineLayoutCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    info.setLayoutCount = 1;
    info.pSetLayouts = &sceneSetLayout_;
    info.pushConstantRangeCount = 1;
    info.pPushConstantRanges = &pushRange;
    if (const Result<void> created =
            check(api_->vkCreatePipelineLayout(device_, &info, nullptr, &sceneLayout_),
                  "vkCreatePipelineLayout");
        !created) {
        return created.error();
    }
    return sceneLayout_;
}

Result<VkPipeline> VulkanDevice::scenePipeline(VkFormat format,
                                               SdfKind sdfKind,
                                               MaterialKind materialKind,
                                               ShapePaint paint) {
    const ScenePipelineKey key{format, sdfKind, materialKind, paint};
    if (const auto found = scenePipelines_.find(key); found != scenePipelines_.end()) {
        return found->second;
    }

    const Result<VkPipelineLayout> layout = scenePipelineLayout();
    if (!layout) {
        return layout.error();
    }

    const VkShaderModule vertexShader = createModule(*api_, device_, UiVS, UiVSSize);
    const VkShaderModule pixelShader = createModule(*api_, device_, UiPS, UiPSSize);
    if (vertexShader == VK_NULL_HANDLE || pixelShader == VK_NULL_HANDLE) {
        if (vertexShader != VK_NULL_HANDLE) {
            api_->vkDestroyShaderModule(device_, vertexShader, nullptr);
        }
        if (pixelShader != VK_NULL_HANDLE) {
            api_->vkDestroyShaderModule(device_, pixelShader, nullptr);
        }
        return Error{ErrorCode::Internal, "the scene shaders could not be created"};
    }

    const SceneSpecialization specialization{static_cast<std::uint32_t>(sdfKind),
                                             static_cast<std::uint32_t>(materialKind),
                                             static_cast<std::uint32_t>(paint)};
    std::array<VkSpecializationMapEntry, 3> entries{};
    entries[0].constantID = 0;
    entries[0].offset = offsetof(SceneSpecialization, sdfKind);
    entries[0].size = sizeof(std::uint32_t);
    entries[1].constantID = 1;
    entries[1].offset = offsetof(SceneSpecialization, materialKind);
    entries[1].size = sizeof(std::uint32_t);
    entries[2].constantID = 2;
    entries[2].offset = offsetof(SceneSpecialization, paint);
    entries[2].size = sizeof(std::uint32_t);

    VkSpecializationInfo specializationInfo{};
    specializationInfo.mapEntryCount = static_cast<std::uint32_t>(entries.size());
    specializationInfo.pMapEntries = entries.data();
    specializationInfo.dataSize = sizeof(SceneSpecialization);
    specializationInfo.pData = &specialization;

    std::array<VkPipelineShaderStageCreateInfo, 2> stages{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vertexShader;
    stages[0].pName = "VSMain";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = pixelShader;
    stages[1].pName = "PSMain";
    stages[1].pSpecializationInfo = &specializationInfo;
    // The vertex shader also reads PAINT_KIND, to grow the quad around a stroke.
    stages[0].pSpecializationInfo = &specializationInfo;

    VkPipelineVertexInputStateCreateInfo vertexInput{};
    vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    VkPipelineInputAssemblyStateCreateInfo assembly{};
    assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    // Four vertices per instance, expanded into a quad by the vertex shader.
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;

    VkPipelineViewportStateCreateInfo viewport{};
    viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo raster{};
    raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    // Mirrored transforms flip the winding, so culling is off.
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    raster.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisample{};
    multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineColorBlendAttachmentState blendAttachment{};
    blendAttachment.blendEnable = VK_TRUE;
    // Straight alpha source-over; the shader folds coverage into alpha.
    blendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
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

    const std::array<VkDynamicState, 2> dynamicStates{VK_DYNAMIC_STATE_VIEWPORT,
                                                      VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic{};
    dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamic.dynamicStateCount = static_cast<std::uint32_t>(dynamicStates.size());
    dynamic.pDynamicStates = dynamicStates.data();

    VkPipelineRenderingCreateInfo rendering{};
    rendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachmentFormats = &format;

    VkGraphicsPipelineCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    info.pNext = &rendering;
    info.stageCount = static_cast<std::uint32_t>(stages.size());
    info.pStages = stages.data();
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
    Result<void> result = check(
        api_->vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline),
        "vkCreateGraphicsPipelines");

    api_->vkDestroyShaderModule(device_, vertexShader, nullptr);
    api_->vkDestroyShaderModule(device_, pixelShader, nullptr);

    if (!result) {
        return result.error();
    }
    scenePipelines_.emplace(key, pipeline);
    return pipeline;
}

Result<VkPipelineLayout> VulkanDevice::glyphPipelineLayout() {
    if (glyphLayout_ != VK_NULL_HANDLE) {
        return glyphLayout_;
    }
    if (const Result<void> descriptors = ensureSceneDescriptorSet(); !descriptors) {
        return descriptors.error();
    }

    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    pushRange.offset = 0;
    pushRange.size = sizeof(ScenePushConstants);

    VkPipelineLayoutCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    info.setLayoutCount = 1;
    info.pSetLayouts = &sceneSetLayout_;
    info.pushConstantRangeCount = 1;
    info.pPushConstantRanges = &pushRange;
    if (const Result<void> created =
            check(api_->vkCreatePipelineLayout(device_, &info, nullptr, &glyphLayout_),
                  "vkCreatePipelineLayout");
        !created) {
        return created.error();
    }
    return glyphLayout_;
}

Result<VkPipeline> VulkanDevice::glyphPipeline(VkFormat format, GlyphFormat glyphFormat) {
    const GlyphPipelineKey key{format, glyphFormat};
    if (const auto found = glyphPipelines_.find(key); found != glyphPipelines_.end()) {
        return found->second;
    }

    const Result<VkPipelineLayout> layout = glyphPipelineLayout();
    if (!layout) {
        return layout.error();
    }

    const VkShaderModule vertexShader = createModule(*api_, device_, TextVS, TextVSSize);
    const VkShaderModule pixelShader = createModule(*api_, device_, TextPS, TextPSSize);
    if (vertexShader == VK_NULL_HANDLE || pixelShader == VK_NULL_HANDLE) {
        if (vertexShader != VK_NULL_HANDLE) {
            api_->vkDestroyShaderModule(device_, vertexShader, nullptr);
        }
        if (pixelShader != VK_NULL_HANDLE) {
            api_->vkDestroyShaderModule(device_, pixelShader, nullptr);
        }
        return Error{ErrorCode::Internal, "the glyph shaders could not be created"};
    }

    // GLYPH_FORMAT is the only specialization constant; the vertex stage does not
    // read it, but binding it to both stages is harmless and keeps one map.
    const std::uint32_t specialization = static_cast<std::uint32_t>(glyphFormat);
    VkSpecializationMapEntry entry{};
    entry.constantID = 0;
    entry.offset = 0;
    entry.size = sizeof(std::uint32_t);
    VkSpecializationInfo specializationInfo{};
    specializationInfo.mapEntryCount = 1;
    specializationInfo.pMapEntries = &entry;
    specializationInfo.dataSize = sizeof(std::uint32_t);
    specializationInfo.pData = &specialization;

    std::array<VkPipelineShaderStageCreateInfo, 2> stages{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vertexShader;
    stages[0].pName = "VSMain";
    stages[0].pSpecializationInfo = &specializationInfo;
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = pixelShader;
    stages[1].pName = "PSMain";
    stages[1].pSpecializationInfo = &specializationInfo;

    VkPipelineVertexInputStateCreateInfo vertexInput{};
    vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    VkPipelineInputAssemblyStateCreateInfo assembly{};
    assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;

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

    // Same straight-alpha source-over blend as the shape pass, so text and shapes
    // composite identically.
    VkPipelineColorBlendAttachmentState blendAttachment{};
    blendAttachment.blendEnable = VK_TRUE;
    blendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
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

    const std::array<VkDynamicState, 2> dynamicStates{VK_DYNAMIC_STATE_VIEWPORT,
                                                      VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic{};
    dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamic.dynamicStateCount = static_cast<std::uint32_t>(dynamicStates.size());
    dynamic.pDynamicStates = dynamicStates.data();

    VkPipelineRenderingCreateInfo rendering{};
    rendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachmentFormats = &format;

    VkGraphicsPipelineCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    info.pNext = &rendering;
    info.stageCount = static_cast<std::uint32_t>(stages.size());
    info.pStages = stages.data();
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
    const Result<void> result = check(
        api_->vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline),
        "vkCreateGraphicsPipelines");

    api_->vkDestroyShaderModule(device_, vertexShader, nullptr);
    api_->vkDestroyShaderModule(device_, pixelShader, nullptr);

    if (!result) {
        return result.error();
    }
    glyphPipelines_.emplace(key, pipeline);
    return pipeline;
}

} // namespace jewel::render::vulkan
