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
    imageSets_.clear();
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

    constexpr std::uint32_t kBindings = 4;
    std::array<VkDescriptorSetLayoutBinding, kBindings> bindings{};
    bindings[0].binding = 0;
    bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    bindings[0].descriptorCount = 1;
    bindings[0].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    for (std::uint32_t index = 1; index < kBindings; ++index) {
        bindings[index].binding = index;
        bindings[index].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        bindings[index].descriptorCount = 1;
        bindings[index].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    }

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

    // kFramesInFlight sets for shapes, kFramesInFlight for glyphs, and one per image
    // slot and frame so a batch can bind its own texture through the same layout.
    constexpr std::uint32_t kSets = kFramesInFlight * (2 + kImageSlots);
    std::array<VkDescriptorPoolSize, 2> sizes{};
    sizes[0].type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    sizes[0].descriptorCount = kSets;
    sizes[1].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    sizes[1].descriptorCount = kSets * (kBindings - 1);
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
    imageSets_.assign(kFramesInFlight, {});
    for (std::uint32_t slot = 0; slot < kFramesInFlight; ++slot) {
        instanceBuffers_[slot].descriptorSet = sets[slot];
        glyphBuffers_[slot].descriptorSet = sets[kFramesInFlight + slot];
        const std::uint32_t first = kFramesInFlight * 2 + slot * kImageSlots;
        imageSets_[slot].assign(sets.begin() + static_cast<std::ptrdiff_t>(first),
                                sets.begin() + static_cast<std::ptrdiff_t>(first + kImageSlots));
    }

    if (const Result<void> sampler = ensureImageSampler(); !sampler) {
        return sampler;
    }
    // The shape shader references binding 3 in every variant, so each set must carry
    // a valid image even when the material never samples it.
    static const std::vector<std::uint8_t> kWhitePixel{255, 255, 255, 255};
    dummyImage_ = imageTextureFor(Bitmap::fromPixels(Size{1.0f, 1.0f}, kWhitePixel));
    if (!dummyImage_.has_value()) {
        return Error{ErrorCode::Unsupported, "no memory for the dummy image"};
    }

    // Bindings 1 and 2 never change: the arrays live as long as the device.
    std::array<VkDescriptorImageInfo, 3> images{};
    images[0].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    images[0].imageView = coverageAtlas_.view;
    images[0].sampler = atlasSampler_;
    images[1].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    images[1].imageView = colorAtlas_.view;
    images[1].sampler = atlasSampler_;
    images[2].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    images[2].imageView = imageTextures_[*dummyImage_].view;
    images[2].sampler = imageSampler_;

    std::array<VkWriteDescriptorSet, kSets * 3> writes{};
    std::size_t writeCount = 0;
    for (const VkDescriptorSet set : sets) {
        for (std::uint32_t index = 0; index < images.size(); ++index) {
            VkWriteDescriptorSet& write = writes[writeCount++];
            write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            write.dstSet = set;
            write.dstBinding = index + 1;
            write.descriptorCount = 1;
            write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            write.pImageInfo = &images[index];
        }
    }
    api_->vkUpdateDescriptorSets(
        device_, static_cast<std::uint32_t>(writeCount), writes.data(), 0, nullptr);
    return {};
}

} // namespace jewel::render::vulkan
