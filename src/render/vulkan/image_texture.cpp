// Image pass resources: one GPU texture per CPU bitmap plus the descriptor sets the
// shape batches bind, one set per frame in flight and image slot.
//
// Bitmaps arrive as part of the flattened scene and are cached by identity, so a
// static image is uploaded once instead of once per frame. The upload runs as its
// own one-shot submission, exactly like the glyph atlas, so no staging memory has to
// outlive the frame.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

#include "render/vulkan/vulkan_internal.hpp"

namespace jewel::render::vulkan {

namespace {

// Uploaded textures keep their pixels for identity comparison; the cache stays far
// above the per-frame slot count so scrolling galleries do not re-upload.
constexpr std::size_t kMaxCachedImages = 64;

constexpr VkImageSubresourceRange kSingleColorRange{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

} // namespace

void VulkanDevice::destroyImageResources() {
    if (device_ == VK_NULL_HANDLE) {
        return;
    }
    for (ImageTexture& texture : imageTextures_) {
        if (texture.view != VK_NULL_HANDLE) {
            api_->vkDestroyImageView(device_, texture.view, nullptr);
        }
        if (texture.image != VK_NULL_HANDLE) {
            api_->vkDestroyImage(device_, texture.image, nullptr);
        }
        if (texture.memory != VK_NULL_HANDLE) {
            api_->vkFreeMemory(device_, texture.memory, nullptr);
        }
    }
    imageTextures_.clear();
    if (imageSampler_ != VK_NULL_HANDLE) {
        api_->vkDestroySampler(device_, imageSampler_, nullptr);
        imageSampler_ = VK_NULL_HANDLE;
    }
}

std::optional<std::uint32_t> VulkanDevice::imageTextureFor(const Bitmap& bitmap) {
    if (bitmap.isEmpty()) {
        return std::nullopt;
    }
    for (std::uint32_t index = 0; index < imageTextures_.size(); ++index) {
        if (imageTextures_[index].source == bitmap) {
            imageTextures_[index].lastFrame = imageFrame_;
            return index;
        }
    }

    const Size pixels = bitmap.pixelSize();
    const std::uint32_t width = static_cast<std::uint32_t>(std::lround(pixels.width));
    const std::uint32_t height = static_cast<std::uint32_t>(std::lround(pixels.height));
    const std::uint64_t bytes = static_cast<std::uint64_t>(width) * height * 4u;
    if (width == 0 || height == 0 || bitmap.pixels().size() < bytes) {
        return std::nullopt;
    }

    ImageTexture texture;
    texture.width = width;
    texture.height = height;
    texture.source = bitmap;
    texture.lastFrame = imageFrame_;

    VkImageCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    info.imageType = VK_IMAGE_TYPE_2D;
    // sRGB so the sampler hands the shader linear values: every other color in the
    // instance stream is already linear.
    info.format = VK_FORMAT_R8G8B8A8_SRGB;
    info.extent = VkExtent3D{width, height, 1};
    info.mipLevels = 1;
    info.arrayLayers = 1;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (!check(api_->vkCreateImage(device_, &info, nullptr, &texture.image), "vkCreateImage")) {
        return std::nullopt;
    }

    VkMemoryRequirements requirements{};
    api_->vkGetImageMemoryRequirements(device_, texture.image, &requirements);
    const std::optional<std::uint32_t> type = findMemoryType(
        *api_, physicalDevice_, requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (!type.has_value()) {
        api_->vkDestroyImage(device_, texture.image, nullptr);
        return std::nullopt;
    }
    VkMemoryAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocate.allocationSize = requirements.size;
    allocate.memoryTypeIndex = *type;
    VkImageView view = VK_NULL_HANDLE;
    const auto release = [this, &texture, &view] {
        if (view != VK_NULL_HANDLE) {
            api_->vkDestroyImageView(device_, view, nullptr);
        }
        if (texture.memory != VK_NULL_HANDLE) {
            api_->vkFreeMemory(device_, texture.memory, nullptr);
        }
        if (texture.image != VK_NULL_HANDLE) {
            api_->vkDestroyImage(device_, texture.image, nullptr);
        }
    };
    if (!check(api_->vkAllocateMemory(device_, &allocate, nullptr, &texture.memory),
               "vkAllocateMemory") ||
        !check(api_->vkBindImageMemory(device_, texture.image, texture.memory, 0),
               "vkBindImageMemory")) {
        release();
        return std::nullopt;
    }

    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = texture.image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = info.format;
    viewInfo.subresourceRange = kSingleColorRange;
    if (!check(api_->vkCreateImageView(device_, &viewInfo, nullptr, &view), "vkCreateImageView")) {
        release();
        return std::nullopt;
    }

    // Stage the pixels in host visible memory and copy them inside one one-shot
    // submission, so the staging buffer can be released as soon as it returns.
    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = static_cast<VkDeviceSize>(bytes);
    bufferInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkBuffer staging = VK_NULL_HANDLE;
    VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
    const auto dropStaging = [this, &staging, &stagingMemory] {
        if (staging != VK_NULL_HANDLE) {
            api_->vkDestroyBuffer(device_, staging, nullptr);
        }
        if (stagingMemory != VK_NULL_HANDLE) {
            api_->vkFreeMemory(device_, stagingMemory, nullptr);
        }
    };
    if (!check(api_->vkCreateBuffer(device_, &bufferInfo, nullptr, &staging), "vkCreateBuffer")) {
        release();
        return std::nullopt;
    }
    VkMemoryRequirements stagingRequirements{};
    api_->vkGetBufferMemoryRequirements(device_, staging, &stagingRequirements);
    const std::optional<std::uint32_t> stagingType =
        findMemoryType(*api_,
                       physicalDevice_,
                       stagingRequirements.memoryTypeBits,
                       VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if (!stagingType.has_value()) {
        dropStaging();
        release();
        return std::nullopt;
    }
    VkMemoryAllocateInfo stagingAllocate{};
    stagingAllocate.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    stagingAllocate.allocationSize = stagingRequirements.size;
    stagingAllocate.memoryTypeIndex = *stagingType;
    void* mapped = nullptr;
    if (!check(api_->vkAllocateMemory(device_, &stagingAllocate, nullptr, &stagingMemory),
               "vkAllocateMemory") ||
        !check(api_->vkBindBufferMemory(device_, staging, stagingMemory, 0), "vkBindBufferMemory") ||
        !check(api_->vkMapMemory(device_, stagingMemory, 0, VK_WHOLE_SIZE, 0, &mapped),
               "vkMapMemory")) {
        dropStaging();
        release();
        return std::nullopt;
    }
    std::memcpy(mapped, bitmap.pixels().data(), static_cast<std::size_t>(bytes));
    api_->vkUnmapMemory(device_, stagingMemory);

    const Result<VkCommandBuffer> commands = beginUtilityCommands();
    if (!commands) {
        dropStaging();
        release();
        return std::nullopt;
    }
    const VkCommandBuffer commandBuffer = commands.value();

    VkImageMemoryBarrier toTransfer{};
    toTransfer.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    toTransfer.srcAccessMask = 0;
    toTransfer.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    toTransfer.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    toTransfer.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    toTransfer.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toTransfer.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toTransfer.image = texture.image;
    toTransfer.subresourceRange = kSingleColorRange;
    api_->vkCmdPipelineBarrier(commandBuffer,
                               VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                               VK_PIPELINE_STAGE_TRANSFER_BIT,
                               0,
                               0,
                               nullptr,
                               0,
                               nullptr,
                               1,
                               &toTransfer);

    VkBufferImageCopy region{};
    region.imageSubresource = VkImageSubresourceLayers{VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.imageExtent = VkExtent3D{width, height, 1};
    api_->vkCmdCopyBufferToImage(
        commandBuffer, staging, texture.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

    VkImageMemoryBarrier toShader = toTransfer;
    toShader.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    toShader.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    toShader.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    toShader.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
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

    const Result<void> submitted = endUtilityCommands(commandBuffer);
    dropStaging();
    if (!submitted) {
        release();
        return std::nullopt;
    }
    texture.view = view;
    imageTextures_.push_back(std::move(texture));
    return static_cast<std::uint32_t>(imageTextures_.size() - 1);
}

Result<void> VulkanDevice::ensureImageSampler() {
    if (imageSampler_ != VK_NULL_HANDLE) {
        return {};
    }
    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    // Tiling is done in the shader, so the sampler only has to clamp.
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.minLod = 0.0f;
    samplerInfo.maxLod = 0.0f;
    return check(api_->vkCreateSampler(device_, &samplerInfo, nullptr, &imageSampler_),
                 "vkCreateSampler");
}

VkImageView VulkanDevice::uploadedImageView(const Bitmap& bitmap) const {
    if (bitmap.isEmpty()) {
        return VK_NULL_HANDLE;
    }
    for (const ImageTexture& texture : imageTextures_) {
        if (texture.source == bitmap) {
            return texture.view;
        }
    }
    return VK_NULL_HANDLE;
}

Result<void> VulkanDevice::uploadImages(std::uint32_t slot, const std::vector<Bitmap>& images) {    ++imageFrame_;
    if (images.empty()) {
        return {};
    }
    if (const Result<void> ready = ensureSceneDescriptorSet(); !ready) {
        return ready;
    }
    if (slot >= imageSets_.size() || instanceBuffers_[slot].buffer == VK_NULL_HANDLE) {
        return Error{ErrorCode::InvalidHandle, "no instance buffer for this frame"};
    }
    if (const Result<void> sampler = ensureImageSampler(); !sampler) {
        return sampler;
    }

    const std::uint32_t slots =
        std::min(static_cast<std::uint32_t>(images.size()), static_cast<std::uint32_t>(kImageSlots));
    VkDescriptorBufferInfo bufferInfo{};
    bufferInfo.buffer = instanceBuffers_[slot].buffer;
    bufferInfo.offset = 0;
    bufferInfo.range = VK_WHOLE_SIZE;
    for (std::uint32_t index = 0; index < slots; ++index) {
        const std::optional<std::uint32_t> texture = imageTextureFor(images[index]);
        if (!texture.has_value()) {
            continue;
        }
        VkDescriptorImageInfo imageInfo{};
        imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        imageInfo.imageView = imageTextures_[*texture].view;
        imageInfo.sampler = imageSampler_;

        std::array<VkWriteDescriptorSet, 2> writes{};
        writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[0].dstSet = imageSets_[slot][index];
        writes[0].dstBinding = 0;
        writes[0].descriptorCount = 1;
        writes[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        writes[0].pBufferInfo = &bufferInfo;
        writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[1].dstSet = imageSets_[slot][index];
        writes[1].dstBinding = 3;
        writes[1].descriptorCount = 1;
        writes[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        writes[1].pImageInfo = &imageInfo;
        api_->vkUpdateDescriptorSets(device_, static_cast<std::uint32_t>(writes.size()),
                                     writes.data(), 0, nullptr);
    }

    // Reclaim the least recently used textures once the cache grows past its budget.
    if (imageTextures_.size() > kMaxCachedImages) {
        std::vector<ImageTexture> survivors;
        survivors.reserve(imageTextures_.size());
        for (ImageTexture& texture : imageTextures_) {
            if (survivors.size() < kMaxCachedImages &&
                texture.lastFrame + kMaxCachedImages < imageFrame_) {
                // A frame in flight may still sample it, so wait before freeing.
                if (const Result<void> idle = waitIdle(); !idle) {
                    survivors.push_back(std::move(texture));
                    continue;
                }
                if (texture.view != VK_NULL_HANDLE) {
                    api_->vkDestroyImageView(device_, texture.view, nullptr);
                }
                if (texture.image != VK_NULL_HANDLE) {
                    api_->vkDestroyImage(device_, texture.image, nullptr);
                }
                if (texture.memory != VK_NULL_HANDLE) {
                    api_->vkFreeMemory(device_, texture.memory, nullptr);
                }
                continue;
            }
            survivors.push_back(std::move(texture));
        }
        imageTextures_ = std::move(survivors);
    }
    return {};
}

} // namespace jewel::render::vulkan
