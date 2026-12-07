// One descriptor set per frame in flight and per instance stream. Both the shape
// pass and the glyph pass use the same layout: binding 0 is the instance storage
// buffer, bindings 1 and 2 are the coverage and color atlas arrays, binding 3 is the
// image texture a shape batch samples. Every set writes the atlases; the glyph sets
// write their own glyph storage buffer, while the shape sets and the image sets only
// differ in the buffer and the texture they reference.

#include <array>

#include "render/vulkan/vulkan_internal.hpp"

namespace jewel::render::vulkan {

void VulkanDevice::destroySceneDescriptors() {
    if (device_ == VK_NULL_HANDLE) {
        return;
    }
    if (sceneDescriptorPool_ != VK_NULL_HANDLE) {
        // The pool owns the sets, so destroying it frees them.
        api_->vkDestroyDescriptorPool(device_, sceneDescriptorPool_, nullptr);
        sceneDescriptorPool_ = VK_NULL_HANDLE;
    }
    for (InstanceBuffer& slot : instanceBuffers_) {
        slot.descriptorSet = VK_NULL_HANDLE;
    }
    for (InstanceBuffer& slot : glyphBuffers_) {
        slot.descriptorSet = VK_NULL_HANDLE;
    }
    if (sceneSetLayout_ != VK_NULL_HANDLE) {
        api_->vkDestroyDescriptorSetLayout(device_, sceneSetLayout_, nullptr);
        sceneSetLayout_ = VK_NULL_HANDLE;
    }
}

Result<void> VulkanDevice::ensureSceneDescriptorSet() {
    if (sceneDescriptorPool_ != VK_NULL_HANDLE) {
        return {};
    }
    // The atlas arrays are referenced by the sets, so they have to exist first.
    if (const Result<void> atlas = ensureAtlasTextures(); !atlas) {
        return atlas;
    }

    // Binding 3 is one descriptor array of every image the frame can sample, and
    // binding 4 is the shared sampler. Switching image therefore costs a push
    // constant, not a descriptor set: the batch key keeps its slot, and the shader
    // indexes the array with it.
    constexpr std::uint32_t kBindings = 5;
    std::array<VkDescriptorSetLayoutBinding, kBindings> bindings{};
    bindings[0].binding = 0;
    bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    bindings[0].descriptorCount = 1;
    bindings[0].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    bindings[1].binding = 1;
    bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    bindings[1].descriptorCount = 1;
    bindings[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    bindings[2] = bindings[1];
    bindings[2].binding = 2;
    bindings[3].binding = 3;
    bindings[3].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    bindings[3].descriptorCount = kImageSlots;
    bindings[3].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    bindings[4].binding = 4;
    bindings[4].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
    bindings[4].descriptorCount = 1;
    bindings[4].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = static_cast<std::uint32_t>(bindings.size());
    layoutInfo.pBindings = bindings.data();
    if (const Result<void> created = check(
            api_->vkCreateDescriptorSetLayout(device_, &layoutInfo, nullptr, &sceneSetLayout_),
            "vkCreateDescriptorSetLayout");
        !created) {
        return created;
    }

    // One set per frame for shapes and one for glyphs.
    constexpr std::uint32_t kSets = kFramesInFlight * 2;
    std::array<VkDescriptorPoolSize, 4> sizes{};
    sizes[0].type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    sizes[0].descriptorCount = kSets;
    sizes[1].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    sizes[1].descriptorCount = kSets * 2;
    sizes[2].type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    sizes[2].descriptorCount = kSets * kImageSlots;
    sizes[3].type = VK_DESCRIPTOR_TYPE_SAMPLER;
    sizes[3].descriptorCount = kSets;
    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.maxSets = kSets;
    poolInfo.poolSizeCount = static_cast<std::uint32_t>(sizes.size());
    poolInfo.pPoolSizes = sizes.data();
    if (const Result<void> created =
            check(api_->vkCreateDescriptorPool(device_, &poolInfo, nullptr, &sceneDescriptorPool_),
                  "vkCreateDescriptorPool");
        !created) {
        return created;
    }

    std::array<VkDescriptorSetLayout, kSets> layouts{};
    layouts.fill(sceneSetLayout_);
    VkDescriptorSetAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocate.descriptorPool = sceneDescriptorPool_;
    allocate.descriptorSetCount = kSets;
    allocate.pSetLayouts = layouts.data();

    std::array<VkDescriptorSet, kSets> sets{};
    if (const Result<void> allocated =
            check(api_->vkAllocateDescriptorSets(device_, &allocate, sets.data()),
                  "vkAllocateDescriptorSets");
        !allocated) {
        return allocated;
    }
    for (std::uint32_t slot = 0; slot < kFramesInFlight; ++slot) {
        instanceBuffers_[slot].descriptorSet = sets[slot];
        glyphBuffers_[slot].descriptorSet = sets[kFramesInFlight + slot];
    }

    if (const Result<void> sampler = ensureImageSampler(); !sampler) {
        return sampler;
    }
    // The shape shader declares the image array in every variant, so every slot must
    // hold a valid image even when the material never samples it.
    static const std::vector<std::uint8_t> kWhitePixel{255, 255, 255, 255};
    dummyImage_ = imageTextureFor(Bitmap::fromPixels(Size{1.0f, 1.0f}, kWhitePixel));
    if (!dummyImage_.has_value()) {
        return Error{ErrorCode::Unsupported, "no memory for the dummy image"};
    }

    // Bindings 1 and 2 never change: the arrays live as long as the device.
    std::array<VkDescriptorImageInfo, 2> atlases{};
    atlases[0].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    atlases[0].imageView = coverageAtlas_.view;
    atlases[0].sampler = atlasSampler_;
    atlases[1] = atlases[0];
    atlases[1].imageView = colorAtlas_.view;

    VkDescriptorImageInfo samplerInfo{};
    samplerInfo.sampler = imageSampler_;
    std::vector<VkDescriptorImageInfo> imageInfos(kImageSlots);
    for (VkDescriptorImageInfo& info : imageInfos) {
        info.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        info.imageView = imageTextures_[*dummyImage_].view;
    }

    std::vector<VkWriteDescriptorSet> writes;
    writes.reserve(sets.size() * 4);
    for (const VkDescriptorSet set : sets) {
        for (std::uint32_t index = 0; index < atlases.size(); ++index) {
            VkWriteDescriptorSet write{};
            write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            write.dstSet = set;
            write.dstBinding = index + 1;
            write.descriptorCount = 1;
            write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            write.pImageInfo = &atlases[index];
            writes.push_back(write);
        }
        VkWriteDescriptorSet samplerWrite{};
        samplerWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        samplerWrite.dstSet = set;
        samplerWrite.dstBinding = 4;
        samplerWrite.descriptorCount = 1;
        samplerWrite.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
        samplerWrite.pImageInfo = &samplerInfo;
        writes.push_back(samplerWrite);

        VkWriteDescriptorSet imagesWrite{};
        imagesWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        imagesWrite.dstSet = set;
        imagesWrite.dstBinding = 3;
        imagesWrite.descriptorCount = kImageSlots;
        imagesWrite.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        imagesWrite.pImageInfo = imageInfos.data();
        writes.push_back(imagesWrite);
    }
    api_->vkUpdateDescriptorSets(
        device_, static_cast<std::uint32_t>(writes.size()), writes.data(), 0, nullptr);
    return {};
}

} // namespace jewel::render::vulkan
