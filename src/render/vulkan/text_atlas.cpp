// Glyph pass resources: the atlas texture arrays, the sampler, one host visible
// glyph instance buffer per frame in flight, and the atlas upload path.
//
// Atlas pages arrive in the scene snapshot as versioned CPU bitmaps. A page is
// re-uploaded only when its version changes, and the upload runs as its own
// one-shot submission so no staging memory has to outlive the frame.

#include <algorithm>
#include <cstring>

#include "render/vulkan/vulkan_internal.hpp"

namespace jewel::render::vulkan {

namespace {

constexpr VkImageSubresourceRange kArrayRange{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, kAtlasLayers};

bool isColorFormat(GlyphFormat format) noexcept {
    return format == GlyphFormat::Color;
}

} // namespace

void VulkanDevice::destroyGlyphResources() {
    if (device_ == VK_NULL_HANDLE) {
        return;
    }
    for (InstanceBuffer& slot : glyphBuffers_) {
        if (slot.mapped != nullptr) {
            api_->vkUnmapMemory(device_, slot.memory);
            slot.mapped = nullptr;
        }
        if (slot.buffer != VK_NULL_HANDLE) {
            api_->vkDestroyBuffer(device_, slot.buffer, nullptr);
        }
        if (slot.memory != VK_NULL_HANDLE) {
            api_->vkFreeMemory(device_, slot.memory, nullptr);
        }
        slot = {};
    }

    for (AtlasTexture* texture : {&coverageAtlas_, &colorAtlas_}) {
        if (texture->view != VK_NULL_HANDLE) {
            api_->vkDestroyImageView(device_, texture->view, nullptr);
        }
        if (texture->image != VK_NULL_HANDLE) {
            api_->vkDestroyImage(device_, texture->image, nullptr);
        }
        if (texture->memory != VK_NULL_HANDLE) {
            api_->vkFreeMemory(device_, texture->memory, nullptr);
        }
        *texture = {};
    }
    if (atlasSampler_ != VK_NULL_HANDLE) {
        api_->vkDestroySampler(device_, atlasSampler_, nullptr);
        atlasSampler_ = VK_NULL_HANDLE;
    }
}

Result<void> VulkanDevice::ensureAtlasTextures() {
    if (atlasSampler_ != VK_NULL_HANDLE && coverageAtlas_.image != VK_NULL_HANDLE &&
        colorAtlas_.image != VK_NULL_HANDLE) {
        return {};
    }

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.minLod = 0.0f;
    samplerInfo.maxLod = 0.0f;
    if (const Result<void> created =
            check(api_->vkCreateSampler(device_, &samplerInfo, nullptr, &atlasSampler_),
                  "vkCreateSampler");
        !created) {
        return created;
    }

    const auto createTexture = [&](AtlasTexture& texture, VkFormat format) -> Result<void> {
        texture.format = format;
        texture.layout = VK_IMAGE_LAYOUT_UNDEFINED;
        texture.extent = kAtlasPageSize;

        VkImageCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        info.imageType = VK_IMAGE_TYPE_2D;
        info.format = format;
        info.extent = VkExtent3D{kAtlasPageSize, kAtlasPageSize, 1};
        info.mipLevels = 1;
        info.arrayLayers = kAtlasLayers;
        info.samples = VK_SAMPLE_COUNT_1_BIT;
        info.tiling = VK_IMAGE_TILING_OPTIMAL;
        info.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        if (const Result<void> created = check(
                api_->vkCreateImage(device_, &info, nullptr, &texture.image), "vkCreateImage");
            !created) {
            return created;
        }

        VkMemoryRequirements requirements{};
        api_->vkGetImageMemoryRequirements(device_, texture.image, &requirements);
        const std::optional<std::uint32_t> type =
            findMemoryType(*api_,
                           physicalDevice_,
                           requirements.memoryTypeBits,
                           VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if (!type.has_value()) {
            return Error{ErrorCode::Unsupported, "no device local memory for the atlas"};
        }
        VkMemoryAllocateInfo allocate{};
        allocate.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocate.allocationSize = requirements.size;
        allocate.memoryTypeIndex = *type;
        if (const Result<void> allocated =
                check(api_->vkAllocateMemory(device_, &allocate, nullptr, &texture.memory),
                      "vkAllocateMemory");
            !allocated) {
            return allocated;
        }
        if (const Result<void> bound =
                check(api_->vkBindImageMemory(device_, texture.image, texture.memory, 0),
                      "vkBindImageMemory");
            !bound) {
            return bound;
        }

        VkImageViewCreateInfo viewInfo{};
        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewInfo.image = texture.image;
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
        viewInfo.format = format;
        viewInfo.subresourceRange = kArrayRange;
        if (const Result<void> created =
                check(api_->vkCreateImageView(device_, &viewInfo, nullptr, &texture.view),
                      "vkCreateImageView");
            !created) {
            return created;
        }
        return {};
    };

    if (const Result<void> created = createTexture(coverageAtlas_, VK_FORMAT_R8_UNORM); !created) {
        return created;
    }
    if (const Result<void> created = createTexture(colorAtlas_, VK_FORMAT_R8G8B8A8_UNORM);
        !created) {
        return created;
    }

    // Start both arrays in the read-only layout so the descriptor sets are valid
    // before any glyph is uploaded.
    const Result<VkCommandBuffer> commands = beginUtilityCommands();
    if (!commands) {
        return commands.error();
    }
    const VkCommandBuffer commandBuffer = commands.value();
    for (AtlasTexture* texture : {&coverageAtlas_, &colorAtlas_}) {
        VkImageMemoryBarrier barrier{};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = texture->image;
        barrier.subresourceRange = kArrayRange;
        api_->vkCmdPipelineBarrier(commandBuffer,
                                   VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                                   VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                   0,
                                   0,
                                   nullptr,
                                   0,
                                   nullptr,
                                   1,
                                   &barrier);
        texture->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    return endUtilityCommands(commandBuffer);
}

Result<void> VulkanDevice::uploadGlyphs(std::uint32_t slot, std::span<const GlyphInstance> glyphs) {
    if (slot >= glyphBuffers_.size()) {
        return Error{ErrorCode::InvalidArgument, "glyph slot out of range"};
    }
    const VkDeviceSize needed = std::max<VkDeviceSize>(
        static_cast<VkDeviceSize>(glyphs.size() * sizeof(GlyphInstance)), sizeof(GlyphInstance));

    if (const Result<void> ready = ensureSceneDescriptorSet(); !ready) {
        return ready;
    }
    InstanceBuffer& buffer = glyphBuffers_[slot];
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
        if (const Result<void> created = check(
                api_->vkCreateBuffer(device_, &info, nullptr, &buffer.buffer), "vkCreateBuffer");
            !created) {
            return created;
        }

        VkMemoryRequirements requirements{};
        api_->vkGetBufferMemoryRequirements(device_, buffer.buffer, &requirements);
        const std::optional<std::uint32_t> type = findMemoryType(
            *api_,
            physicalDevice_,
            requirements.memoryTypeBits,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        if (!type.has_value()) {
            api_->vkDestroyBuffer(device_, buffer.buffer, nullptr);
            buffer.buffer = VK_NULL_HANDLE;
            return Error{ErrorCode::Unsupported, "no host visible memory for the glyph buffer"};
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
        if (const Result<void> mapped = check(
                api_->vkMapMemory(device_, buffer.memory, 0, VK_WHOLE_SIZE, 0, &buffer.mapped),
                "vkMapMemory");
            !mapped) {
            return mapped;
        }
        buffer.capacity = needed;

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

    if (!glyphs.empty()) {
        std::memcpy(buffer.mapped, glyphs.data(), glyphs.size() * sizeof(GlyphInstance));
    }
    return {};
}

Result<void> VulkanDevice::uploadAtlasPages(const std::vector<AtlasPageSnapshot>& pages) {
    if (pages.empty()) {
        return {};
    }
    if (const Result<void> ready = ensureSceneDescriptorSet(); !ready) {
        return ready;
    }

    // Collect the pages that actually changed, and assign each one an array layer.
    struct PendingPage {
        AtlasTexture* texture = nullptr;
        std::uint32_t layer = 0;
        const AtlasPageSnapshot* page = nullptr;
    };

    std::vector<PendingPage> pending;
    for (const AtlasPageSnapshot& page : pages) {
        if (page.pixels == nullptr || page.width == 0 || page.height == 0) {
            continue;
        }
        if (page.layer >= kAtlasLayers) {
            continue;
        }
        AtlasTexture& texture = isColorFormat(page.format) ? colorAtlas_ : coverageAtlas_;
        if (page.width > texture.extent || page.height > texture.extent) {
            continue;
        }
        if (const auto known = texture.uploadedVersion.find(page.id);
            known != texture.uploadedVersion.end() && known->second >= page.version) {
            // 页版本只前进：拿旧快照覆盖新像素会让刚光栅化的字形消失一帧。
            continue;
        }
        texture.uploadedVersion[page.id] = page.version;
        pending.push_back(PendingPage{&texture, page.layer, &page});
    }
    if (pending.empty()) {
        return {};
    }

    // One staging buffer holds every page's pixels.
    VkDeviceSize total = 0;
    for (const PendingPage& entry : pending) {
        total += static_cast<VkDeviceSize>(entry.page->pixels->size());
    }
    if (total == 0) {
        return {};
    }

    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = total;
    bufferInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkBuffer staging = VK_NULL_HANDLE;
    if (const Result<void> created =
            check(api_->vkCreateBuffer(device_, &bufferInfo, nullptr, &staging), "vkCreateBuffer");
        !created) {
        return created;
    }
    VkMemoryRequirements requirements{};
    api_->vkGetBufferMemoryRequirements(device_, staging, &requirements);
    const std::optional<std::uint32_t> type =
        findMemoryType(*api_,
                       physicalDevice_,
                       requirements.memoryTypeBits,
                       VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
    const auto release = [&] {
        if (staging != VK_NULL_HANDLE) {
            api_->vkDestroyBuffer(device_, staging, nullptr);
        }
        if (stagingMemory != VK_NULL_HANDLE) {
            api_->vkFreeMemory(device_, stagingMemory, nullptr);
        }
    };
    if (!type.has_value()) {
        release();
        return Error{ErrorCode::Unsupported, "no host visible memory for the atlas staging buffer"};
    }
    VkMemoryAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocate.allocationSize = requirements.size;
    allocate.memoryTypeIndex = *type;
    if (const Result<void> allocated =
            check(api_->vkAllocateMemory(device_, &allocate, nullptr, &stagingMemory),
                  "vkAllocateMemory");
        !allocated) {
        release();
        return allocated;
    }
    if (const Result<void> bound = check(
            api_->vkBindBufferMemory(device_, staging, stagingMemory, 0), "vkBindBufferMemory");
        !bound) {
        release();
        return bound;
    }

    void* mapped = nullptr;
    if (const Result<void> mappedResult =
            check(api_->vkMapMemory(device_, stagingMemory, 0, total, 0, &mapped), "vkMapMemory");
        !mappedResult) {
        release();
        return mappedResult;
    }
    VkDeviceSize offset = 0;
    for (const PendingPage& entry : pending) {
        std::memcpy(static_cast<std::uint8_t*>(mapped) + offset,
                    entry.page->pixels->data(),
                    entry.page->pixels->size());
        offset += static_cast<VkDeviceSize>(entry.page->pixels->size());
    }
    api_->vkUnmapMemory(device_, stagingMemory);

    const Result<VkCommandBuffer> commands = beginUtilityCommands();
    if (!commands) {
        release();
        return commands.error();
    }
    const VkCommandBuffer commandBuffer = commands.value();

    offset = 0;
    for (const PendingPage& entry : pending) {
        AtlasTexture& texture = *entry.texture;
        VkImageMemoryBarrier toTransfer{};
        toTransfer.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        toTransfer.srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
        toTransfer.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        toTransfer.oldLayout = texture.layout;
        toTransfer.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        toTransfer.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toTransfer.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toTransfer.image = texture.image;
        toTransfer.subresourceRange =
            VkImageSubresourceRange{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, entry.layer, 1};
        api_->vkCmdPipelineBarrier(commandBuffer,
                                   VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                   VK_PIPELINE_STAGE_TRANSFER_BIT,
                                   0,
                                   0,
                                   nullptr,
                                   0,
                                   nullptr,
                                   1,
                                   &toTransfer);

        VkBufferImageCopy region{};
        region.bufferOffset = offset;
        region.bufferRowLength = 0;
        region.bufferImageHeight = 0;
        region.imageSubresource =
            VkImageSubresourceLayers{VK_IMAGE_ASPECT_COLOR_BIT, 0, entry.layer, 1};
        region.imageOffset = VkOffset3D{0, 0, 0};
        region.imageExtent = VkExtent3D{entry.page->width, entry.page->height, 1};
        api_->vkCmdCopyBufferToImage(commandBuffer,
                                     staging,
                                     texture.image,
                                     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                     1,
                                     &region);
        offset += static_cast<VkDeviceSize>(entry.page->pixels->size());

        VkImageMemoryBarrier toShader{};
        toShader.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        toShader.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        toShader.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        toShader.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        toShader.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        toShader.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toShader.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toShader.image = texture.image;
        toShader.subresourceRange =
            VkImageSubresourceRange{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, entry.layer, 1};
        api_->vkCmdPipelineBarrier(commandBuffer,
                                   VK_PIPELINE_STAGE_TRANSFER_BIT,
                                   VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                   0,
                                   0,
                                   nullptr,
                                   0,
                                   nullptr,
                                   1,
                                   &toShader);
        texture.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }

    const Result<void> submitted = endUtilityCommands(commandBuffer);
    release();
    return submitted;
}

} // namespace jewel::render::vulkan
