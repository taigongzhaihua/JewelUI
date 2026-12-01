// One descriptor set per frame in flight. The set layout has a single storage
// buffer binding that holds the frame's instances; image and LUT bindings arrive
// with the texture and gradient heaps.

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
    if (sceneSetLayout_ != VK_NULL_HANDLE) {
        api_->vkDestroyDescriptorSetLayout(device_, sceneSetLayout_, nullptr);
        sceneSetLayout_ = VK_NULL_HANDLE;
    }
}

Result<void> VulkanDevice::ensureSceneDescriptorSet() {
    if (sceneDescriptorPool_ != VK_NULL_HANDLE) {
        return {};
    }

    VkDescriptorSetLayoutBinding binding{};
    binding.binding = 0;
    binding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    binding.descriptorCount = 1;
    binding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = 1;
    layoutInfo.pBindings = &binding;
    if (const Result<void> created =
            check(api_->vkCreateDescriptorSetLayout(device_, &layoutInfo, nullptr, &sceneSetLayout_),
                  "vkCreateDescriptorSetLayout");
        !created) {
        return created;
    }

    VkDescriptorPoolSize size{};
    size.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    size.descriptorCount = kFramesInFlight;

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.maxSets = kFramesInFlight;
    poolInfo.poolSizeCount = 1;
    poolInfo.pPoolSizes = &size;
    if (const Result<void> created =
            check(api_->vkCreateDescriptorPool(device_, &poolInfo, nullptr, &sceneDescriptorPool_),
                  "vkCreateDescriptorPool");
        !created) {
        return created;
    }

    std::array<VkDescriptorSetLayout, kFramesInFlight> layouts{};
    layouts.fill(sceneSetLayout_);
    VkDescriptorSetAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocate.descriptorPool = sceneDescriptorPool_;
    allocate.descriptorSetCount = kFramesInFlight;
    allocate.pSetLayouts = layouts.data();

    std::array<VkDescriptorSet, kFramesInFlight> sets{};
    if (const Result<void> allocated = check(
            api_->vkAllocateDescriptorSets(device_, &allocate, sets.data()), "vkAllocateDescriptorSets");
        !allocated) {
        return allocated;
    }
    for (std::uint32_t slot = 0; slot < kFramesInFlight; ++slot) {
        instanceBuffers_[slot].descriptorSet = sets[slot];
    }
    return {};
}

} // namespace jewel::render::vulkan
