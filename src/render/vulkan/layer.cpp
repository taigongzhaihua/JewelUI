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

// 推送常量，与 shaders/effects.hlsl 的 EffectsConstants 一致（128 字节）。
struct EffectsConstants {
    float opacity = 1.0f;
    float sigma = 0.0f;
    float sampleStep = 1.0f;
    float sampleRadius = 0.0f;
    float direction[2] = {1.0f, 0.0f};
    float texelSize[2] = {1.0f, 1.0f};
    float maskCenter[2] = {0.0f, 0.0f};
    float maskHalfSize[2] = {0.0f, 0.0f};
    float maskRadiiTop[2] = {0.0f, 0.0f};
    float maskRadiiBottom[2] = {0.0f, 0.0f};
    float maskCoverOrigin[2] = {0.0f, 0.0f};
    float maskCoverSize[2] = {0.0f, 0.0f};
    float premultiplied = 0.0f;
    float maskEnabled = 0.0f;
    float maskKind = 0.0f;
    float noiseOpacity = 0.0f;
    float noiseScale = 1.0f;
    float maskRange = 1.0f;
    float maskDipToPixel = 1.0f;
    float luminosity = 0.0f;
    float saturation = 1.0f;
    float padding0 = 0.0f;
    float padding1 = 0.0f;
    float padding2 = 0.0f;
};

// 每个图层序号占用的描述符集：组内容、半分辨率源、半分辨率中间、模糊结果、背景捕获。
constexpr std::uint32_t kSetsPerLayer = 5;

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
    // TRANSFER_SRC 是必需的：嵌套的模糊组会从父组纹理拷贝背景。
    info.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                 VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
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

// 把一个采样视图写进合成描述符集：binding 0 是采样器，binding 1 是纹理，
// binding 2 是裁剪遮罩（不遮罩时写源纹理本身，保证描述符始终有效）。
void writeComposeSource(const VulkanApi& api, VkDevice device, VkDescriptorSet set,
                        VkSampler sampler, VkImageView view, VkImageView maskView) {
    VkDescriptorImageInfo samplerInfo{};
    samplerInfo.sampler = sampler;
    VkDescriptorImageInfo imageInfo{};
    imageInfo.imageView = view;
    imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    VkDescriptorImageInfo maskInfo{};
    maskInfo.imageView = maskView != VK_NULL_HANDLE ? maskView : view;
    maskInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    VkWriteDescriptorSet writes[3]{};
    writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[0].dstSet = set;
    writes[0].dstBinding = 0;
    writes[0].descriptorCount = 1;
    writes[0].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
    writes[0].pImageInfo = &samplerInfo;
    writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[1].dstSet = set;
    writes[1].dstBinding = 1;
    writes[1].descriptorCount = 1;
    writes[1].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    writes[1].pImageInfo = &imageInfo;
    writes[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[2].dstSet = set;
    writes[2].dstBinding = 2;
    writes[2].descriptorCount = 1;
    writes[2].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    writes[2].pImageInfo = &maskInfo;
    api.vkUpdateDescriptorSets(device, 3, writes, 0, nullptr);
}

} // namespace

VkRect2D intersectRect(const VkRect2D& lhs, const VkRect2D& rhs) {
    const std::int32_t left = (std::max)(lhs.offset.x, rhs.offset.x);
    const std::int32_t top = (std::max)(lhs.offset.y, rhs.offset.y);
    const std::int32_t right =
        (std::min)(lhs.offset.x + static_cast<std::int32_t>(lhs.extent.width),
                   rhs.offset.x + static_cast<std::int32_t>(rhs.extent.width));
    const std::int32_t bottom =
        (std::min)(lhs.offset.y + static_cast<std::int32_t>(lhs.extent.height),
                   rhs.offset.y + static_cast<std::int32_t>(rhs.extent.height));
    if (right <= left || bottom <= top) {
        return VkRect2D{VkOffset2D{left, top}, VkExtent2D{0, 0}};
    }
    return VkRect2D{VkOffset2D{left, top},
                    VkExtent2D{static_cast<std::uint32_t>(right - left),
                               static_cast<std::uint32_t>(bottom - top)}};
}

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
        destroyColorTexture(*api_, device_, &target.blurScratchImage, &target.blurScratchMemory,
                            &target.blurScratchView);
        destroyColorTexture(*api_, device_, &target.blurResultImage, &target.blurResultMemory,
                            &target.blurResultView);
        destroyColorTexture(*api_, device_, &target.backdropImage, &target.backdropMemory,
                            &target.backdropView);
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
    if (composeSamplers_[0] != VK_NULL_HANDLE) {
        for (VkSampler& sampler : composeSamplers_) {
            if (sampler != VK_NULL_HANDLE) {
                api_->vkDestroySampler(device_, sampler, nullptr);
                sampler = VK_NULL_HANDLE;
            }
        }
    }
}

Result<VkPipelineLayout> VulkanDevice::composePipelineLayout() {
    if (composeLayout_ != VK_NULL_HANDLE) {
        return composeLayout_;
    }

    VkDescriptorSetLayoutBinding bindings[3]{};
    bindings[0].binding = 0;
    bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
    bindings[0].descriptorCount = 1;
    bindings[0].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    bindings[1].binding = 1;
    bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    bindings[1].descriptorCount = 1;
    bindings[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    bindings[2].binding = 2;
    bindings[2].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    bindings[2].descriptorCount = 1;
    bindings[2].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = 3;
    layoutInfo.pBindings = bindings;
    if (const Result<void> created = check(
            api_->vkCreateDescriptorSetLayout(device_, &layoutInfo, nullptr, &composeSetLayout_),
            "vkCreateDescriptorSetLayout");
        !created) {
        return created.error();
    }

    // 每个图层序号三个描述符集：组内容、模糊中间纹理、背景捕获。
    constexpr std::uint32_t kSets = kFramesInFlight * kMaxFrameLayers * kSetsPerLayer;
    VkDescriptorPoolSize sizes[2]{};
    sizes[0].type = VK_DESCRIPTOR_TYPE_SAMPLER;
    sizes[0].descriptorCount = kSets;
    sizes[1].type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    sizes[1].descriptorCount = kSets * 2;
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
    constexpr std::uint32_t kSetsPerSlot = kMaxFrameLayers * kSetsPerLayer;
    composeSets_.resize(kFramesInFlight);
    for (std::uint32_t slot = 0; slot < kFramesInFlight; ++slot) {
        const auto first = static_cast<std::ptrdiff_t>(slot) * kSetsPerSlot;
        composeSets_[slot].assign(sets.begin() + first, sets.begin() + first + kSetsPerSlot);
    }

    // 三种边缘方式各一个采样器：模糊画刷/亚克力的 `EdgeMode` 决定用哪个。
    constexpr VkSamplerAddressMode kAddressModes[3] = {
        VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT,
        VK_SAMPLER_ADDRESS_MODE_REPEAT};
    for (std::size_t index = 0; index < composeSamplers_.size(); ++index) {
        VkSamplerCreateInfo samplerInfo{};
        samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        samplerInfo.magFilter = VK_FILTER_LINEAR;
        samplerInfo.minFilter = VK_FILTER_LINEAR;
        samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        samplerInfo.addressModeU = kAddressModes[index];
        samplerInfo.addressModeV = kAddressModes[index];
        samplerInfo.addressModeW = kAddressModes[index];
        samplerInfo.maxLod = 0.25f;
        if (const Result<void> created = check(
                api_->vkCreateSampler(device_, &samplerInfo, nullptr, &composeSamplers_[index]),
                "vkCreateSampler");
            !created) {
            return created.error();
        }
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

Result<LayerTarget*> VulkanDevice::layerTarget(std::uint32_t slot, std::uint32_t depth,
                                               VkExtent2D extent, VkFormat format) {
    if (slot >= kFramesInFlight || depth >= kMaxComposeLayers) {
        return Error{ErrorCode::InvalidArgument, "the layer depth is out of range"};
    }
    if (layerTargets_.size() < static_cast<std::size_t>(kFramesInFlight * kMaxComposeLayers)) {
        layerTargets_.resize(static_cast<std::size_t>(kFramesInFlight * kMaxComposeLayers));
    }
    LayerTarget& target = layerTargets_[slot * kMaxComposeLayers + depth];
    if (target.image != VK_NULL_HANDLE && target.extent.width == extent.width &&
        target.extent.height == extent.height && target.format == format) {
        return &target;
    }
    destroyColorTexture(*api_, device_, &target.image, &target.memory, &target.view);
    destroyColorTexture(*api_, device_, &target.blurImage, &target.blurMemory, &target.blurView);
    destroyColorTexture(*api_, device_, &target.blurScratchImage, &target.blurScratchMemory,
                        &target.blurScratchView);
    destroyColorTexture(*api_, device_, &target.blurResultImage, &target.blurResultMemory,
                        &target.blurResultView);
    destroyColorTexture(*api_, device_, &target.backdropImage, &target.backdropMemory,
                        &target.backdropView);
    target.extent = extent;
    target.format = format;
    if (!createColorTexture(*api_, physicalDevice_, device_, extent, format, &target.image,
                            &target.memory, &target.view)) {
        target = {};
        return Error{ErrorCode::Unsupported, "a layer target could not be created"};
    }
    return &target;
}

Result<void> VulkanDevice::ensureBlurTargets(LayerTarget& layer) {
    if (layer.blurImage != VK_NULL_HANDLE) {
        return {};
    }
    const VkExtent2D half{(std::max)(layer.extent.width / 2u, 1u),
                          (std::max)(layer.extent.height / 2u, 1u)};
    if (!createColorTexture(*api_, physicalDevice_, device_, half, layer.format, &layer.blurImage,
                            &layer.blurMemory, &layer.blurView) ||
        !createColorTexture(*api_, physicalDevice_, device_, half, layer.format,
                            &layer.blurScratchImage, &layer.blurScratchMemory,
                            &layer.blurScratchView) ||
        !createColorTexture(*api_, physicalDevice_, device_, half, layer.format,
                            &layer.blurResultImage, &layer.blurResultMemory,
                            &layer.blurResultView)) {
        destroyColorTexture(*api_, device_, &layer.blurImage, &layer.blurMemory, &layer.blurView);
        destroyColorTexture(*api_, device_, &layer.blurScratchImage, &layer.blurScratchMemory,
                            &layer.blurScratchView);
        destroyColorTexture(*api_, device_, &layer.blurResultImage, &layer.blurResultMemory,
                            &layer.blurResultView);
        return Error{ErrorCode::Unsupported, "a layer blur target could not be created"};
    }
    return {};
}

Result<void> VulkanDevice::blurTexture(VkCommandBuffer commandBuffer, VkExtent2D extent,
                                       VkFormat format, float sigma, VkSampler sampler,
                                       VkRect2D scissor, VkDescriptorSet downSet,
                                       LayerTarget& layer, VkDescriptorSet halfSet,
                                       VkDescriptorSet scratchSet) {
    const Result<VkPipelineLayout> layout = composePipelineLayout();
    if (!layout) {
        return layout.error();
    }
    const Result<VkPipeline> pipeline = composePipeline(format, kBlur);
    if (!pipeline) {
        return pipeline.error();
    }
    const Result<VkPipeline> straight = composePipeline(format, kComposeStraight);
    if (!straight) {
        return straight.error();
    }
    if (const Result<void> ensured = ensureBlurTargets(layer); !ensured) {
        return ensured;
    }

    // 半分辨率下 σ 与剪刀都折半；核支撑按半分辨率像素计。
    const VkExtent2D half{(std::max)(extent.width / 2u, 1u), (std::max)(extent.height / 2u, 1u)};
    const VkRect2D halfScissor{VkOffset2D{scissor.offset.x / 2, scissor.offset.y / 2},
                               VkExtent2D{(std::max)(scissor.extent.width / 2u, 1u),
                                          (std::max)(scissor.extent.height / 2u, 1u)}};
    const float halfSigma = sigma * 0.5f;
    const float support = halfSigma * 3.0f;
    const float taps = std::clamp(std::ceil(support), 1.0f, 24.0f);

    EffectsConstants constants;
    constants.premultiplied = 1.0f;
    constants.texelSize[0] = 1.0f / static_cast<float>(half.width);
    constants.texelSize[1] = 1.0f / static_cast<float>(half.height);

    // 0. 降采样：全分辨率源 → 半分辨率。双线性采样自带一点预滤波。
    beginColorTarget(*api_, commandBuffer, layer.blurImage, layer.blurView, half);
    api_->vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, straight.value());
    api_->vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, layout.value(), 0,
                                  1, &downSet, 0, nullptr);
    api_->vkCmdPushConstants(commandBuffer, layout.value(), VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                             static_cast<std::uint32_t>(sizeof(EffectsConstants)), &constants);
    api_->vkCmdSetScissor(commandBuffer, 0, 1, &halfScissor);
    api_->vkCmdDraw(commandBuffer, 3, 1, 0, 0);
    endColorTarget(*api_, commandBuffer, layer.blurImage, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    // 1. 水平：降采样结果 → 半分辨率中间纹理。
    writeComposeSource(*api_, device_, halfSet, sampler, layer.blurView, VK_NULL_HANDLE);
    constants.sigma = halfSigma;
    constants.sampleRadius = taps;
    constants.sampleStep = (std::max)(support / taps, 1.0f);
    constants.direction[0] = 1.0f;
    constants.direction[1] = 0.0f;
    beginColorTarget(*api_, commandBuffer, layer.blurScratchImage, layer.blurScratchView, half);
    api_->vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.value());
    api_->vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, layout.value(), 0,
                                  1, &halfSet, 0, nullptr);
    api_->vkCmdPushConstants(commandBuffer, layout.value(), VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                             static_cast<std::uint32_t>(sizeof(EffectsConstants)), &constants);
    api_->vkCmdSetScissor(commandBuffer, 0, 1, &halfScissor);
    api_->vkCmdDraw(commandBuffer, 3, 1, 0, 0);
    endColorTarget(*api_, commandBuffer, layer.blurScratchImage,
                   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    // 2. 垂直：中间纹理 → 结果（输入已预乘，输出也预乘）。
    writeComposeSource(*api_, device_, scratchSet, sampler, layer.blurScratchView,
                       VK_NULL_HANDLE);
    constants.direction[0] = 0.0f;
    constants.direction[1] = 1.0f;
    beginColorTarget(*api_, commandBuffer, layer.blurResultImage, layer.blurResultView, half);
    api_->vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.value());
    api_->vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, layout.value(), 0,
                                  1, &scratchSet, 0, nullptr);
    api_->vkCmdPushConstants(commandBuffer, layout.value(), VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                             static_cast<std::uint32_t>(sizeof(EffectsConstants)), &constants);
    api_->vkCmdSetScissor(commandBuffer, 0, 1, &halfScissor);
    api_->vkCmdDraw(commandBuffer, 3, 1, 0, 0);
    endColorTarget(*api_, commandBuffer, layer.blurResultImage,
                   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    return {};
}

Result<void> VulkanDevice::createTexture(VkExtent2D extent, VkFormat format, OffscreenImage& out) {
    if (extent.width == 0 || extent.height == 0 || format == VK_FORMAT_UNDEFINED) {
        return Error{ErrorCode::InvalidArgument, "a texture needs a non-empty extent and a format"};
    }
    if (!createColorTexture(*api_, physicalDevice_, device_, extent, format, &out.image,
                            &out.memory, &out.view)) {
        return Error{ErrorCode::Unsupported, "a colour texture could not be created"};
    }
    out.extent = extent;
    out.format = format;
    return {};
}

void VulkanDevice::destroyTexture(OffscreenImage& image) {
    if (image.image == VK_NULL_HANDLE) {
        return;
    }
    destroyColorTexture(*api_, device_, &image.image, &image.memory, &image.view);
    image.extent = VkExtent2D{0, 0};
    image.format = VK_FORMAT_UNDEFINED;
}

Result<void> VulkanDevice::captureBackdrop(VkCommandBuffer commandBuffer, VkImage targetImage,
                                           LayerTarget& layer, VkRect2D region) {
    if (layer.backdropImage == VK_NULL_HANDLE &&
        !createColorTexture(*api_, physicalDevice_, device_, layer.extent, layer.format,
                            &layer.backdropImage, &layer.backdropMemory, &layer.backdropView)) {
        return Error{ErrorCode::Unsupported, "a blur backdrop target could not be created"};
    }

    VkImageMemoryBarrier before[2]{};
    // 父目标：颜色附件 → 拷贝源。
    before[0].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    before[0].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    before[0].dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    before[0].oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    before[0].newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    before[0].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    before[0].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    before[0].image = targetImage;
    before[0].subresourceRange = kColorRange;
    // 背景纹理：上一次的内容不再需要，直接从未定义转成拷贝目标。
    before[1] = before[0];
    before[1].srcAccessMask = 0;
    before[1].dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    before[1].oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    before[1].newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    before[1].image = layer.backdropImage;
    api_->vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                               VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 2,
                               before);

    VkImageCopy copy{};
    copy.srcSubresource = VkImageSubresourceLayers{VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copy.dstSubresource = copy.srcSubresource;
    // 只拷贝需要的那一块：目标与背景纹理同尺寸，偏移一致。
    copy.srcOffset = VkOffset3D{region.offset.x, region.offset.y, 0};
    copy.dstOffset = copy.srcOffset;
    copy.extent = VkExtent3D{region.extent.width, region.extent.height, 1};
    api_->vkCmdCopyImage(commandBuffer, targetImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                         layer.backdropImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);

    VkImageMemoryBarrier after[2]{};
    // 父目标：拷贝源 → 颜色附件（随后由 `resumeColorTarget` 重新打开）。
    after[0].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    after[0].srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    after[0].dstAccessMask =
        VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT;
    after[0].oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    after[0].newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    after[0].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    after[0].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    after[0].image = targetImage;
    after[0].subresourceRange = kColorRange;
    // 背景纹理：拷贝目标 → 采样源，随后交给模糊通道。
    after[1] = after[0];
    after[1].srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    after[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    after[1].oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    after[1].newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    after[1].image = layer.backdropImage;
    api_->vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_TRANSFER_BIT,
                               VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                                   VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                               0, 0, nullptr, 0, nullptr, 2, after);
    return {};
}

Result<void> VulkanDevice::compositeLayer(VkCommandBuffer commandBuffer, const BuiltScene& scene,
                                          std::uint32_t index, std::uint32_t slot, VkFormat format,
                                          VkExtent2D extent, float dpiScale, VkImage targetImage,
                                          VkImageView targetView) {
    const Result<VkPipelineLayout> layout = composePipelineLayout();
    if (!layout) {
        return layout.error();
    }
    const LayerSpan& span = scene.layers[index];
    // 背景越界时的边缘方式：画刷的 `EdgeMode` 决定用哪个采样器。
    const VkSampler sampler =
        composeSamplers_[static_cast<std::size_t>(span.edge) % composeSamplers_.size()];
    const Result<LayerTarget*> resolved = layerTarget(slot, span.depth, extent, format);
    if (!resolved) {
        return resolved.error();
    }
    LayerTarget& layer = *resolved.value();
    const float scale = dpiScale > 0.0f ? dpiScale : 1.0f;
    const bool blurred = span.blurRadius > 0.0f;
    const bool backdrop = span.backdropBlurRadius > 0.0f;

    // 需要有效像素的合成范围（设备像素）：组的裁剪矩形或包围盒，外扩模糊支撑。
    // 组外的像素可以随便，模糊遍与合成遍都用它做剪刀，避免整屏填充。
    const float grow = (std::max)(span.blurRadius, 0.0f) * 3.0f + 2.0f / scale;
    jewel::Rect reach = span.bounds;
    if (backdrop && span.clip.has_value()) {
        reach = *span.clip;
    } else if (span.clip.has_value()) {
        reach = jewel::Rect{span.bounds.x - grow, span.bounds.y - grow,
                            span.bounds.width + 2.0f * grow,
                            span.bounds.height + 2.0f * grow}
                    .intersected(*span.clip);
    } else {
        reach = jewel::Rect{span.bounds.x - grow, span.bounds.y - grow,
                            span.bounds.width + 2.0f * grow,
                            span.bounds.height + 2.0f * grow};
    }
    const auto deviceRect = [&](const jewel::Rect& area, float margin) {
        VkRect2D rect{};
        const std::int32_t left =
            (std::max)(static_cast<std::int32_t>(std::floor(area.x * scale - margin)), 0);
        const std::int32_t top =
            (std::max)(static_cast<std::int32_t>(std::floor(area.y * scale - margin)), 0);
        const std::int32_t right =
            (std::min)(static_cast<std::int32_t>(std::ceil(area.right() * scale + margin)),
                       static_cast<std::int32_t>(extent.width));
        const std::int32_t bottom =
            (std::min)(static_cast<std::int32_t>(std::ceil(area.bottom() * scale + margin)),
                       static_cast<std::int32_t>(extent.height));
        if (right > left && bottom > top) {
            rect.offset = VkOffset2D{left, top};
            rect.extent = VkExtent2D{static_cast<std::uint32_t>(right - left),
                                     static_cast<std::uint32_t>(bottom - top)};
        }
        return rect;
    };
    const VkRect2D composeRect = intersectRect(deviceRect(reach, 0.0f), scenePass_.rect);
    if (composeRect.extent.width == 0 || composeRect.extent.height == 0) {
        return {};
    }
    // 背景捕获要比合成范围再外扩一份模糊支撑：模糊核需要区域外的源像素。
    const VkRect2D captureRect =
        backdrop ? deviceRect(reach, span.backdropBlurRadius * scale * 3.0f + 2.0f) : VkRect2D{};

    // 描述符集按图层序号分配：同一条命令缓冲里写过的集合不能再写。
    VkDescriptorSet contentSet = composeSets_[slot][index * kSetsPerLayer];
    VkDescriptorSet halfSet = composeSets_[slot][index * kSetsPerLayer + 1];
    VkDescriptorSet scratchSet = composeSets_[slot][index * kSetsPerLayer + 2];
    VkDescriptorSet resultSet = composeSets_[slot][index * kSetsPerLayer + 3];
    VkDescriptorSet backdropSet = composeSets_[slot][index * kSetsPerLayer + 4];

    // 组内容与裁剪遮罩的描述符只写一次：`blurRadius` 的组要先做模糊遍、再做合成，
    // 两遍采样的是同一张图层纹理，绑定之后再写会命中 "set was updated while bound"。
    EffectsConstants constants;
    constants.opacity = span.opacity;
    constants.noiseOpacity = span.noiseOpacity;
    // 裁剪形状遮罩：模糊与组内容一起被裁在裁剪几何内，而不只是它的包围盒。
    VkImageView maskView = layer.view;
    if (span.clip.has_value() && span.clipMask != ClipMaskKind::Rect) {
        const Rect& clip = *span.clip;
        constants.maskEnabled = 1.0f;
        constants.maskCenter[0] = (clip.x + clip.width * 0.5f) * scale;
        constants.maskCenter[1] = (clip.y + clip.height * 0.5f) * scale;
        constants.maskHalfSize[0] = clip.width * 0.5f * scale;
        constants.maskHalfSize[1] = clip.height * 0.5f * scale;
        if (span.clipMask == ClipMaskKind::Ellipse) {
            constants.maskKind = 1.0f;
        } else if (span.clipMask == ClipMaskKind::Sdf) {
            constants.maskKind = 2.0f;
            constants.maskCoverOrigin[0] = span.clipMaskCover.x * scale;
            constants.maskCoverOrigin[1] = span.clipMaskCover.y * scale;
            constants.maskCoverSize[0] = span.clipMaskCover.width * scale;
            constants.maskCoverSize[1] = span.clipMaskCover.height * scale;
            constants.maskRange = span.clipMaskRange;
            constants.maskDipToPixel = scale;
            bool resolvedMask = false;
            if (span.clipMaskSlot < scene.images.size()) {
                const VkImageView view = uploadedImageView(scene.images[span.clipMaskSlot]);
                if (view != VK_NULL_HANDLE) {
                    maskView = view;
                    resolvedMask = true;
                }
            }
            if (!resolvedMask) {
                // 贴图不可用时退回剪刀矩形，避免把图层内容当成距离场采样。
                constants.maskEnabled = 0.0f;
                constants.maskKind = 0.0f;
            }
        } else {
            constants.maskRadiiTop[0] = span.clipRadii.topLeft * scale;
            constants.maskRadiiTop[1] = span.clipRadii.topRight * scale;
            constants.maskRadiiBottom[0] = span.clipRadii.bottomRight * scale;
            constants.maskRadiiBottom[1] = span.clipRadii.bottomLeft * scale;
        }
    }
    writeComposeSource(*api_, device_, contentSet, sampler, layer.view, maskView);

    // 父目标先让位：结束它的渲染作用域（内容保留），图层画完再重新打开。
    endColorTarget(*api_, commandBuffer, targetImage, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

    // 背景捕获（模糊画刷）：父目标此刻的画面先拷贝出来并模糊，作为组的背板。
    // 只拷贝需要的那块，而不是整幅目标。
    if (backdrop) {
        if (const Result<void> captured =
                captureBackdrop(commandBuffer, targetImage, layer, captureRect);
            !captured) {
            return captured;
        }
        writeComposeSource(*api_, device_, backdropSet, sampler, layer.backdropView,
                           VK_NULL_HANDLE);
        const float sigma = (std::max)(span.backdropBlurRadius * scale, 0.5f);
        if (const Result<void> softened = blurTexture(commandBuffer, extent, format, sigma, sampler,
                                                      captureRect, backdropSet, layer, halfSet,
                                                      scratchSet);
            !softened) {
            return softened;
        }
        writeComposeSource(*api_, device_, resultSet, sampler, layer.blurResultView,
                           VK_NULL_HANDLE);
    }

    beginColorTarget(*api_, commandBuffer, layer.image, layer.view, extent);
    drawClearTriangle(*api_, commandBuffer, VkRect2D{VkOffset2D{0, 0}, extent},
                      ClearColor{0.0f, 0.0f, 0.0f, 0.0f}, pipeline_, pipelineLayout_);
    if (backdrop) {
        // 模糊后的背景铺满整张图层；组的圆角遮罩在最终合成时生效。
        const Result<VkPipeline> compose = composePipeline(format, kComposePremultiplied);
        if (!compose) {
            return compose.error();
        }
        EffectsConstants backdropConstants;
        backdropConstants.opacity = 1.0f;
        // 明度/饱和度作用在模糊后的背景上，tint 随后由组内的纯色形状叠加。
        backdropConstants.luminosity = span.luminosity;
        backdropConstants.saturation = span.saturation;
        api_->vkCmdSetScissor(commandBuffer, 0, 1, &composeRect);
        api_->vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, compose.value());
        api_->vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, layout.value(),
                                      0, 1, &resultSet, 0, nullptr);
        api_->vkCmdPushConstants(commandBuffer, layout.value(), VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                                 static_cast<std::uint32_t>(sizeof(EffectsConstants)),
                                 &backdropConstants);
        api_->vkCmdDraw(commandBuffer, 3, 1, 0, 0);
    }
    // 组内容：先画区间内的普通条目，遇到直接子组时递归合成进来。
    if (span.instanceCount > 0 || span.glyphCount > 0) {
        if (const Result<void> drawn =
                recordLayerContent(commandBuffer, scene, index, span.firstInstance,
                                   span.firstInstance + span.instanceCount, slot, format, extent,
                                   dpiScale, layer.image, layer.view);
            !drawn) {
            return drawn;
        }
    }
    endColorTarget(*api_, commandBuffer, layer.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    if (blurred) {
        const float sigma = (std::max)(span.blurRadius * scale, 0.5f);
        if (const Result<void> softened = blurTexture(commandBuffer, extent, format, sigma, sampler,
                                                      composeRect, contentSet, layer, halfSet,
                                                      scratchSet);
            !softened) {
            return softened;
        }
        // 合成遍改读半分辨率的模糊结果；遮罩照旧，与内容一起缩放。
        writeComposeSource(*api_, device_, resultSet, sampler, layer.blurResultView, maskView);
    }

    resumeColorTarget(*api_, commandBuffer, targetImage, targetView, extent);

    const Result<VkPipeline> pipeline = composePipeline(format, kComposePremultiplied);
    if (!pipeline) {
        return pipeline.error();
    }

    api_->vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.value());
    api_->vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, layout.value(), 0,
                                  1, blurred ? &resultSet : &contentSet, 0, nullptr);
    api_->vkCmdPushConstants(commandBuffer, layout.value(), VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                             static_cast<std::uint32_t>(sizeof(EffectsConstants)), &constants);
    api_->vkCmdSetScissor(commandBuffer, 0, 1, &composeRect);
    api_->vkCmdDraw(commandBuffer, 3, 1, 0, 0);
    return {};
}

Result<void> VulkanDevice::recordScene(VkCommandBuffer commandBuffer, const BuiltScene& scene,
                                       std::uint32_t slot, VkFormat format, VkExtent2D extent,
                                       VkImage targetImage, VkImageView targetView, float dpiScale,
                                       const ClearColor& clearColor, const ScenePassLimit& limit,
                                       std::span<const VkRect2D> passes) {
    if (const Result<void> pipeline = ensurePipeline(format); !pipeline) {
        return pipeline;
    }
    scenePass_ = limit;
    if (scenePass_.rect.extent.width == 0 || scenePass_.rect.extent.height == 0) {
        scenePass_.rect = VkRect2D{VkOffset2D{0, 0}, extent};
    }
    if (scenePass_.partial) {
        // 接着上一帧的内容继续画：只把脏区清成背景色，其余像素留着。
        beginColorTargetKeeping(*api_, commandBuffer, targetImage, targetView, extent,
                                scenePass_.currentLayout);
    } else {
        beginColorTarget(*api_, commandBuffer, targetImage, targetView, extent);
    }

    // 脏区分趟画：每趟只清、只画自己那块。图层合成在每趟里都会结束并重开渲染
    // 作用域，因此趟与趟之间无需额外同步。
    const auto drawPass = [&](VkRect2D area) -> Result<void> {
        scenePass_.rect = area;
        drawClearTriangle(*api_, commandBuffer, area, clearColor, pipeline_, pipelineLayout_);
        // 顶层条目与顶层合成组；子组在 `recordLayerContent` 里递归合成进父组纹理。
        // 渲染作用域保持打开：调用方随后用 `endColorTarget()` 转到最终布局。
        return recordLayerContent(commandBuffer, scene, kRootLayerSpan, 0,
                                  static_cast<std::uint32_t>(scene.instances.size()), slot, format,
                                  extent, dpiScale, targetImage, targetView);
    };
    if (passes.size() < 2) {
        return drawPass(scenePass_.rect);
    }
    for (const VkRect2D& area : passes) {
        if (const Result<void> pass = drawPass(area); !pass) {
            return pass;
        }
    }
    return {};
}

Result<void> VulkanDevice::recordLayerContent(VkCommandBuffer commandBuffer,
                                              const BuiltScene& scene, std::uint32_t parent,
                                              std::uint32_t begin, std::uint32_t end,
                                              std::uint32_t slot, VkFormat format,
                                              VkExtent2D extent, float dpiScale,
                                              VkImage targetImage, VkImageView targetView) {
    std::uint32_t cursor = begin;
    const bool root = parent == kRootLayerSpan;
    std::uint32_t glyphCursor = root ? 0 : scene.layers[parent].firstGlyph;
    const auto glyphEnd = root ? static_cast<std::uint32_t>(scene.glyphInstances.size())
                               : glyphCursor + scene.layers[parent].glyphCount;
    for (std::uint32_t index = 0; index < scene.layers.size(); ++index) {
        const LayerSpan& span = scene.layers[index];
        if (span.parent != parent) {
            continue;
        }
        // 描述符集按图层序号分配、纹理按深度分配，超出的组退化成普通条目。
        if (index >= kMaxFrameLayers || span.depth >= kMaxComposeLayers) {
            continue;
        }
        // 背景模糊组可以没有自己的内容（纯 `BlurBrush`），仍要合成。
        const bool backdrop = span.backdropBlurRadius > 0.0f;
        if (span.instanceCount == 0 && span.glyphCount == 0 && !backdrop) {
            continue;
        }
        // `firstInstance == end` 也要处理：纯背景模糊组没有自己的实例，允许落在末尾。
        if (span.firstInstance < begin || span.firstInstance > end || span.firstInstance < cursor) {
            continue;
        }
        if (span.firstGlyph < glyphCursor || span.firstGlyph > glyphEnd) {
            continue;
        }
        if (span.firstInstance > cursor || span.firstGlyph > glyphCursor) {
            if (const Result<void> before =
                    recordBatches(commandBuffer, scene, slot, format, extent, dpiScale, cursor,
                                  span.firstInstance - cursor, glyphCursor,
                                  span.firstGlyph - glyphCursor);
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
        glyphCursor = span.firstGlyph + span.glyphCount;
    }

    // 只绘制最后一个子组之后的形状和文字。
    const std::uint32_t remaining = end > cursor ? end - cursor : 0;
    return recordBatches(commandBuffer, scene, slot, format, extent, dpiScale, cursor, remaining,
                         glyphCursor, glyphEnd - glyphCursor);
}

} // namespace jewel::render::vulkan
