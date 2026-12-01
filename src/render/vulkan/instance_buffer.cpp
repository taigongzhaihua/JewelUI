// Per-frame instance storage: one host visible, persistently mapped buffer per
// frame in flight, so uploading a scene never allocates and never waits.

#include "render/vulkan/vulkan_internal.hpp"

#include <algorithm>
#include <cstring>

namespace jewel::render::vulkan {

void VulkanDevice::destroyInstanceBuffers() {
    if (device_ == VK_NULL_HANDLE) {
        return;
    }
    for (InstanceBuffer& slot : instanceBuffers_) {
        if (slot.mapped != nullptr) {
            api_->vkUnmapMemory(device_, slot.memory);
            slot.mapped = nullptr;
        }
        if (slot.buffer != VK_NULL_HANDLE) {
            api_->vkDestroyBuffer(device_, slot.buffer, nullptr);
            slot.buffer = VK_NULL_HANDLE;
        }
        if (slot.memory != VK_NULL_HANDLE) {
            api_->vkFreeMemory(device_, slot.memory, nullptr);
            slot.memory = VK_NULL_HANDLE;
        }
        slot.capacity = 0;
        slot.descriptorSet = VK_NULL_HANDLE;
    }
}

Result<void> VulkanDevice::uploadInstances(std::uint32_t slot,
                                           std::span<const InstanceData> instances) {
    if (slot >= instanceBuffers_.size()) {
        return Error{ErrorCode::InvalidArgument, "instance slot out of range"};
    }
    const VkDeviceSize needed =
        std::max<VkDeviceSize>(static_cast<VkDeviceSize>(instances.size() * sizeof(InstanceData)),
                               sizeof(InstanceData));

    if (const Result<void> ready = ensureSceneDescriptorSet(); !ready) {
        return ready;
    }
    InstanceBuffer& buffer = instanceBuffers_[slot];
    if (buffer.buffer == VK_NULL_HANDLE || buffer.capacity < needed) {
        if (buffer.mapped != nullptr) {
            api_->vkUnmapMemory(device_, buffer.memory);
            buffer.mapped = nullptr;
        }
        if (buffer.buffer != VK_NULL_HANDLE) {
            api_->vkDestroyBuffer(device_, buffer.buffer, nullptr);
            buffer.buffer = VK_NULL_HANDLE;
        }
        if (buffer.memory != VK_NULL_HANDLE) {
            api_->vkFreeMemory(device_, buffer.memory, nullptr);
            buffer.memory = VK_NULL_HANDLE;
        }
        buffer.capacity = 0;

        VkBufferCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        info.size = needed;
        info.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        if (const Result<void> created =
                check(api_->vkCreateBuffer(device_, &info, nullptr, &buffer.buffer), "vkCreateBuffer");
            !created) {
            return created;
        }

        VkMemoryRequirements requirements{};
        api_->vkGetBufferMemoryRequirements(device_, buffer.buffer, &requirements);
        const std::optional<std::uint32_t> type =
            findMemoryType(*api_, physicalDevice_, requirements.memoryTypeBits,
                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                               VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        if (!type.has_value()) {
            api_->vkDestroyBuffer(device_, buffer.buffer, nullptr);
            buffer.buffer = VK_NULL_HANDLE;
            return Error{ErrorCode::Unsupported,
                         "no host visible memory type for the instance buffer"};
        }

        VkMemoryAllocateInfo allocate{};
        allocate.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocate.allocationSize = requirements.size;
        allocate.memoryTypeIndex = *type;
        if (const Result<void> allocated =
                check(api_->vkAllocateMemory(device_, &allocate, nullptr, &buffer.memory),
                      "vkAllocateMemory");
            !allocated) {
            api_->vkDestroyBuffer(device_, buffer.buffer, nullptr);
            buffer.buffer = VK_NULL_HANDLE;
            return allocated;
        }
        if (const Result<void> bound =
                check(api_->vkBindBufferMemory(device_, buffer.buffer, buffer.memory, 0),
                      "vkBindBufferMemory");
            !bound) {
            return bound;
        }
        if (const Result<void> mapped =
                check(api_->vkMapMemory(device_, buffer.memory, 0, VK_WHOLE_SIZE, 0, &buffer.mapped),
                      "vkMapMemory");
            !mapped) {
            return mapped;
        }
        buffer.capacity = needed;

        // The descriptor points at the new buffer; the range is reset to the whole
        // allocation, and each upload only rewrites the first N bytes.
        VkDescriptorBufferInfo bufferInfo{};
        bufferInfo.buffer = buffer.buffer;
        bufferInfo.offset = 0;
        bufferInfo.range = VK_WHOLE_SIZE;
        VkWriteDescriptorSet write{};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = buffer.descriptorSet;
        write.dstBinding = 0;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        write.pBufferInfo = &bufferInfo;
        api_->vkUpdateDescriptorSets(device_, 1, &write, 0, nullptr);
    }

    if (!instances.empty()) {
        std::memcpy(buffer.mapped, instances.data(), instances.size() * sizeof(InstanceData));
    }
    return {};
}

} // namespace jewel::render::vulkan
