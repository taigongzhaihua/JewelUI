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
constexpr std::size_t kMaxCachedImages = 256;

constexpr VkImageSubresourceRange kSingleColorRange{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

void destroyImageTexture(const VulkanApi& api, VkDevice device, ImageTexture& texture) {
    if (texture.view != VK_NULL_HANDLE) {
        api.vkDestroyImageView(device, texture.view, nullptr);
    }
    if (texture.image != VK_NULL_HANDLE) {
        api.vkDestroyImage(device, texture.image, nullptr);
    }
    if (texture.memory != VK_NULL_HANDLE) {
        api.vkFreeMemory(device, texture.memory, nullptr);
    }
    texture = ImageTexture{};
}

} // namespace

void VulkanDevice::destroyImageResources() {
    if (device_ == VK_NULL_HANDLE) {
        return;
    }
    for (ImageTexture& texture : imageTextures_) {
        destroyImageTexture(*api_, device_, texture);
    }
    imageTextures_.clear();
    if (imageSampler_ != VK_NULL_HANDLE) {
        api_->vkDestroySampler(device_, imageSampler_, nullptr);
        imageSampler_ = VK_NULL_HANDLE;
    }
}

std::optional<std::uint32_t> VulkanDevice::findImageTexture(const Bitmap& bitmap) {
    for (std::uint32_t index = 0; index < imageTextures_.size(); ++index) {
        if (imageTextures_[index].source == bitmap) {
            imageTextures_[index].lastFrame = imageFrame_;
            return index;
        }
    }
    return std::nullopt;
}

std::optional<std::uint32_t> VulkanDevice::createImageTexture(const Bitmap& bitmap) {
    if (bitmap.isEmpty()) {
        return std::nullopt;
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
        destroyImageTexture(*api_, device_, texture);
        return std::nullopt;
    }
    VkMemoryAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocate.allocationSize = requirements.size;
    allocate.memoryTypeIndex = *type;
    if (!check(api_->vkAllocateMemory(device_, &allocate, nullptr, &texture.memory),
               "vkAllocateMemory") ||
        !check(api_->vkBindImageMemory(device_, texture.image, texture.memory, 0),
               "vkBindImageMemory")) {
        destroyImageTexture(*api_, device_, texture);
        return std::nullopt;
    }

    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = texture.image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = info.format;
    viewInfo.subresourceRange = kSingleColorRange;
    if (!check(api_->vkCreateImageView(device_, &viewInfo, nullptr, &texture.view),
               "vkCreateImageView")) {
        destroyImageTexture(*api_, device_, texture);
        return std::nullopt;
    }

    imageTextures_.push_back(std::move(texture));
    return static_cast<std::uint32_t>(imageTextures_.size() - 1);
}

Result<void> VulkanDevice::uploadImageTextures(const std::vector<std::uint32_t>& indices) {
    if (indices.empty()) {
        return {};
    }
    constexpr VkDeviceSize kStagingAlign = 256;
    std::vector<VkDeviceSize> offsets(indices.size(), 0);
    VkDeviceSize totalBytes = 0;
    for (std::size_t position = 0; position < indices.size(); ++position) {
        if (indices[position] >= imageTextures_.size()) {
            return Error{ErrorCode::InvalidHandle, "image texture index out of range"};
        }
        const ImageTexture& texture = imageTextures_[indices[position]];
        const VkDeviceSize bytes =
            static_cast<VkDeviceSize>(texture.width) * texture.height * 4u;
        totalBytes = (totalBytes + kStagingAlign - 1) / kStagingAlign * kStagingAlign;
        offsets[position] = totalBytes;
        totalBytes += bytes;
    }
    if (totalBytes == 0) {
        return {};
    }

    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = totalBytes;
    bufferInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkBuffer staging = VK_NULL_HANDLE;
    VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
    const auto dropStaging = [this, &staging, &stagingMemory] {
        if (staging != VK_NULL_HANDLE) {
            api_->vkDestroyBuffer(device_, staging, nullptr);
            staging = VK_NULL_HANDLE;
        }
        if (stagingMemory != VK_NULL_HANDLE) {
            api_->vkFreeMemory(device_, stagingMemory, nullptr);
            stagingMemory = VK_NULL_HANDLE;
        }
    };
    if (!check(api_->vkCreateBuffer(device_, &bufferInfo, nullptr, &staging), "vkCreateBuffer")) {
        return Error{ErrorCode::OutOfMemory, "vkCreateBuffer failed"};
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
        return Error{ErrorCode::OutOfMemory, "no host visible memory for image staging"};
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
        return Error{ErrorCode::OutOfMemory, "failed to map image staging buffer"};
    }
    auto* base = static_cast<std::uint8_t*>(mapped);
    for (std::size_t position = 0; position < indices.size(); ++position) {
        const ImageTexture& texture = imageTextures_[indices[position]];
        const std::size_t bytes =
            static_cast<std::size_t>(texture.width) * texture.height * 4u;
        std::memcpy(base + offsets[position], texture.source.pixels().data(), bytes);
    }
    api_->vkUnmapMemory(device_, stagingMemory);

    const Result<VkCommandBuffer> commands = beginUtilityCommands();
    if (!commands) {
        dropStaging();
        return commands.error();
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
    toTransfer.subresourceRange = kSingleColorRange;
    VkImageMemoryBarrier toShader = toTransfer;
    toShader.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    toShader.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    toShader.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    toShader.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    for (std::size_t position = 0; position < indices.size(); ++position) {
        const ImageTexture& texture = imageTextures_[indices[position]];
        toTransfer.image = texture.image;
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
        region.bufferOffset = offsets[position];
        region.imageSubresource =
            VkImageSubresourceLayers{VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        region.imageExtent = VkExtent3D{texture.width, texture.height, 1};
        api_->vkCmdCopyBufferToImage(commandBuffer,
                                     staging,
                                     texture.image,
                                     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                     1,
                                     &region);
        toShader.image = texture.image;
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
    }
    const Result<void> submitted = endUtilityCommands(commandBuffer);
    dropStaging();
    return submitted;
}

std::optional<std::uint32_t> VulkanDevice::imageTextureFor(const Bitmap& bitmap) {
    if (const std::optional<std::uint32_t> hit = findImageTexture(bitmap); hit.has_value()) {
        return hit;
    }
    const std::optional<std::uint32_t> created = createImageTexture(bitmap);
    if (!created.has_value()) {
        return std::nullopt;
    }
    if (const Result<void> uploaded = uploadImageTextures({*created}); !uploaded) {
        destroyImageTexture(*api_, device_, imageTextures_.back());
        imageTextures_.pop_back();
        return std::nullopt;
    }
    return created;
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

Result<void> VulkanDevice::uploadImages(std::uint32_t slot, const std::vector<Bitmap>& images) {
    ++imageFrame_;
    if (images.empty()) {
        return {};
    }
    if (const Result<void> ready = ensureSceneDescriptorSet(); !ready) {
        return ready;
    }
    if (slot >= instanceBuffers_.size() || instanceBuffers_[slot].descriptorSet == VK_NULL_HANDLE ||
        instanceBuffers_[slot].buffer == VK_NULL_HANDLE) {
        return Error{ErrorCode::InvalidHandle, "no instance buffer for this frame"};
    }

    // 整个图像数组一次写完：槽位是推送常量，批次不再为换图重新绑定任何状态。
    std::vector<VkDescriptorImageInfo> infos(kImageSlots);
    for (VkDescriptorImageInfo& info : infos) {
        info.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        info.imageView = imageTextures_[*dummyImage_].view;
    }
    const std::uint32_t slots =
        std::min(static_cast<std::uint32_t>(images.size()), static_cast<std::uint32_t>(kImageSlots));
    const std::size_t firstNew = imageTextures_.size();
    std::vector<std::uint32_t> pendingUploads;
    pendingUploads.reserve(slots);
    for (std::uint32_t index = 0; index < slots; ++index) {
        std::optional<std::uint32_t> texture = findImageTexture(images[index]);
        if (!texture.has_value()) {
            texture = createImageTexture(images[index]);
            if (texture.has_value()) {
                pendingUploads.push_back(*texture);
            }
        }
        if (texture.has_value()) {
            infos[index].imageView = imageTextures_[*texture].view;
        }
    }
    if (!pendingUploads.empty()) {
        const Result<void> uploaded = uploadImageTextures(pendingUploads);
        if (!uploaded) {
            for (std::size_t index = firstNew; index < imageTextures_.size(); ++index) {
                destroyImageTexture(*api_, device_, imageTextures_[index]);
            }
            imageTextures_.resize(firstNew);
            return uploaded;
        }
    }
    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = instanceBuffers_[slot].descriptorSet;
    write.dstBinding = 3;
    write.descriptorCount = kImageSlots;
    write.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    write.pImageInfo = infos.data();
    api_->vkUpdateDescriptorSets(device_, 1, &write, 0, nullptr);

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
                destroyImageTexture(*api_, device_, texture);
                continue;
            }
            survivors.push_back(std::move(texture));
        }
        imageTextures_ = std::move(survivors);
    }
    return {};
}

} // namespace jewel::render::vulkan
