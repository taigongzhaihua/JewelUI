// Off-screen colour targets and their readback. Used by the golden image tests
// today; the compositor reuses the same path for layers and backdrop effects.

#include <cstring>

#include "render/vulkan/vulkan_internal.hpp"

namespace jewel::render::vulkan {

namespace {

constexpr VkImageSubresourceRange kColorRange{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
constexpr VkFormat kOffscreenFormat = VK_FORMAT_R8G8B8A8_SRGB;

} // namespace

class VulkanOffscreenTarget final : public IOffscreenTarget {
public:
    VulkanOffscreenTarget(VulkanDevice& device, const OffscreenImage& image)
        : device_(device), image_(image) {}

    ~VulkanOffscreenTarget() override { destroy(); }

    VulkanOffscreenTarget(const VulkanOffscreenTarget&) = delete;
    VulkanOffscreenTarget& operator=(const VulkanOffscreenTarget&) = delete;

    std::uint32_t width() const override { return image_.extent.width; }

    std::uint32_t height() const override { return image_.extent.height; }

    Result<void> readPixels(std::span<std::uint8_t> destination) override;

    const OffscreenImage& image() const { return image_; }

    // 目标里是否有可用的上一帧内容：只有渲染过才谈得上增量更新。
    bool hasContent() const { return hasContent_; }

    // 记录目标里已经有内容。
    void setHasContent(bool value) { hasContent_ = value; }

private:
    void destroy();

    VulkanDevice& device_;
    OffscreenImage image_;
    bool hasContent_ = false;
};

void VulkanOffscreenTarget::destroy() {
    if (image_.view == VK_NULL_HANDLE && image_.image == VK_NULL_HANDLE) {
        return;
    }
    const VulkanApi& api = device_.api();
    if (device_.device() != VK_NULL_HANDLE) {
        if (image_.view != VK_NULL_HANDLE) {
            api.vkDestroyImageView(device_.device(), image_.view, nullptr);
        }
        if (image_.image != VK_NULL_HANDLE) {
            api.vkDestroyImage(device_.device(), image_.image, nullptr);
        }
        if (image_.memory != VK_NULL_HANDLE) {
            api.vkFreeMemory(device_.device(), image_.memory, nullptr);
        }
    }
    image_ = {};
}

Result<void> VulkanOffscreenTarget::readPixels(std::span<std::uint8_t> destination) {
    const VkDeviceSize bytes = static_cast<VkDeviceSize>(image_.extent.width) *
                               static_cast<VkDeviceSize>(image_.extent.height) * 4u;
    if (destination.size() < bytes) {
        return Error{ErrorCode::InvalidArgument, "the destination is smaller than the target"};
    }

    const VulkanApi& api = device_.api();
    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = bytes;
    bufferInfo.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkBuffer buffer = VK_NULL_HANDLE;
    if (const Result<void> created = check(
            api.vkCreateBuffer(device_.device(), &bufferInfo, nullptr, &buffer), "vkCreateBuffer");
        !created) {
        return created;
    }

    VkMemoryRequirements requirements{};
    api.vkGetBufferMemoryRequirements(device_.device(), buffer, &requirements);
    const std::optional<std::uint32_t> type =
        findMemoryType(api,
                       device_.physicalDevice(),
                       requirements.memoryTypeBits,
                       VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if (!type.has_value()) {
        api.vkDestroyBuffer(device_.device(), buffer, nullptr);
        return Error{ErrorCode::Unsupported, "no host visible memory type for the readback buffer"};
    }

    VkMemoryAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocate.allocationSize = requirements.size;
    allocate.memoryTypeIndex = *type;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    if (const Result<void> allocated =
            check(api.vkAllocateMemory(device_.device(), &allocate, nullptr, &memory),
                  "vkAllocateMemory");
        !allocated) {
        api.vkDestroyBuffer(device_.device(), buffer, nullptr);
        return allocated;
    }
    const auto release = [&api, this, buffer, memory] {
        api.vkDestroyBuffer(device_.device(), buffer, nullptr);
        api.vkFreeMemory(device_.device(), memory, nullptr);
    };
    if (const Result<void> bound = check(
            api.vkBindBufferMemory(device_.device(), buffer, memory, 0), "vkBindBufferMemory");
        !bound) {
        release();
        return bound;
    }

    Result<VkCommandBuffer> commands = device_.beginUtilityCommands();
    if (!commands) {
        release();
        return commands.error();
    }
    const VkCommandBuffer commandBuffer = commands.value();

    VkBufferImageCopy copy{};
    copy.bufferOffset = 0;
    copy.bufferRowLength = 0;
    copy.bufferImageHeight = 0;
    copy.imageSubresource = VkImageSubresourceLayers{VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copy.imageOffset = VkOffset3D{0, 0, 0};
    copy.imageExtent = VkExtent3D{image_.extent.width, image_.extent.height, 1};
    api.vkCmdCopyImageToBuffer(
        commandBuffer, image_.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer, 1, &copy);

    VkBufferMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.buffer = buffer;
    barrier.offset = 0;
    barrier.size = VK_WHOLE_SIZE;
    api.vkCmdPipelineBarrier(commandBuffer,
                             VK_PIPELINE_STAGE_TRANSFER_BIT,
                             VK_PIPELINE_STAGE_HOST_BIT,
                             0,
                             0,
                             nullptr,
                             1,
                             &barrier,
                             0,
                             nullptr);

    if (const Result<void> submitted = device_.endUtilityCommands(commandBuffer); !submitted) {
        release();
        return submitted;
    }

    void* mapped = nullptr;
    if (const Result<void> mappedResult =
            check(api.vkMapMemory(device_.device(), memory, 0, bytes, 0, &mapped), "vkMapMemory");
        !mappedResult) {
        release();
        return mappedResult;
    }
    std::memcpy(destination.data(), mapped, static_cast<std::size_t>(bytes));
    api.vkUnmapMemory(device_.device(), memory);
    release();
    return {};
}

Result<std::unique_ptr<IOffscreenTarget>>
VulkanDevice::createOffscreenTarget(const OffscreenDesc& desc) {
    checkOwnerThread("createOffscreenTarget");
    if (device_ == VK_NULL_HANDLE) {
        return Error{ErrorCode::InvalidHandle,
                     "createOffscreenTarget requires a surface to have selected a device"};
    }
    if (desc.width == 0 || desc.height == 0) {
        return Error{ErrorCode::InvalidArgument, "an off-screen target needs a size"};
    }

    OffscreenImage image;
    image.extent = VkExtent2D{desc.width, desc.height};
    image.format = kOffscreenFormat;

    VkImageCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = image.format;
    info.extent = VkExtent3D{desc.width, desc.height, 1};
    info.mipLevels = 1;
    info.arrayLayers = 1;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (const Result<void> created =
            check(api_->vkCreateImage(device_, &info, nullptr, &image.image), "vkCreateImage");
        !created) {
        return created.error();
    }

    VkMemoryRequirements requirements{};
    api_->vkGetImageMemoryRequirements(device_, image.image, &requirements);
    const std::optional<std::uint32_t> type = findMemoryType(
        *api_, physicalDevice_, requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (!type.has_value()) {
        api_->vkDestroyImage(device_, image.image, nullptr);
        return Error{ErrorCode::Unsupported, "no device local memory type for the colour target"};
    }
    VkMemoryAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocate.allocationSize = requirements.size;
    allocate.memoryTypeIndex = *type;
    if (const Result<void> allocated = check(
            api_->vkAllocateMemory(device_, &allocate, nullptr, &image.memory), "vkAllocateMemory");
        !allocated) {
        api_->vkDestroyImage(device_, image.image, nullptr);
        return allocated.error();
    }
    if (const Result<void> bound = check(
            api_->vkBindImageMemory(device_, image.image, image.memory, 0), "vkBindImageMemory");
        !bound) {
        api_->vkDestroyImage(device_, image.image, nullptr);
        api_->vkFreeMemory(device_, image.memory, nullptr);
        return bound.error();
    }

    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = image.image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = image.format;
    viewInfo.subresourceRange = kColorRange;
    if (const Result<void> created = check(
            api_->vkCreateImageView(device_, &viewInfo, nullptr, &image.view), "vkCreateImageView");
        !created) {
        api_->vkDestroyImage(device_, image.image, nullptr);
        api_->vkFreeMemory(device_, image.memory, nullptr);
        return created.error();
    }

    return std::unique_ptr<IOffscreenTarget>(new VulkanOffscreenTarget(*this, image));
}

Result<void> VulkanDevice::encodeOffscreen(IOffscreenTarget& target, const SceneSnapshot& scene) {
    checkOwnerThread("encodeOffscreen");
    if (deviceLost_) {
        return Error{ErrorCode::DeviceLost, "the Vulkan device was lost"};
    }
    if (device_ == VK_NULL_HANDLE) {
        return Error{ErrorCode::InvalidHandle, "encodeOffscreen requires an initialized device"};
    }
    auto* offscreen = dynamic_cast<VulkanOffscreenTarget*>(&target);
    if (offscreen == nullptr) {
        return Error{ErrorCode::InvalidArgument, "the target belongs to another backend"};
    }

    if (const Result<void> pipeline = ensurePipeline(offscreen->image().format); !pipeline) {
        return pipeline;
    }
    // Off-screen work is synchronous, so no frame may still be in flight while the
    // instance slot is rewritten.
    if (const Result<void> idle = waitIdle(); !idle) {
        return idle;
    }

    const BuiltScene built = buildScene(scene);
    const std::uint32_t slot = frameIndex_;
    if (const Result<void> uploaded = uploadInstances(slot, built.instances); !uploaded) {
        return uploaded;
    }
    if (const Result<void> glyphs = uploadGlyphs(slot, built.glyphInstances); !glyphs) {
        return glyphs;
    }
    if (const Result<void> atlas = uploadAtlasPages(scene.atlasPages); !atlas) {
        return atlas;
    }
    // 图像描述符集同时引用实例缓冲，因此必须在 `uploadInstances()` 之后写入。
    if (const Result<void> images = uploadImages(slot, built.images); !images) {
        return images;
    }

    Result<VkCommandBuffer> commands = beginUtilityCommands();
    if (!commands) {
        return commands.error();
    }
    const VkCommandBuffer commandBuffer = commands.value();

    const OffscreenImage& image = offscreen->image();
    const PassPlan plan = planPass(scene, built, image.extent,
                                   VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, offscreen->hasContent());
    if (plan.draw) {
        const std::span<const VkRect2D> passes{plan.rects.data(), plan.count};
        const Result<void> batches = recordScene(commandBuffer, built, slot, image.format,
                                                image.extent, image.image, image.view,
                                                scene.dpiScale, scene.clearColor, plan.limit,
                                                passes);
        if (!batches) {
            return batches;
        }
        endColorTarget(*api_, commandBuffer, image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        offscreen->setHasContent(true);
    }

    if (const Result<void> submitted = endUtilityCommands(commandBuffer); !submitted) {
        return submitted;
    }
    frameIndex_ = (frameIndex_ + 1) % kFramesInFlight;
    return {};
}

} // namespace jewel::render::vulkan
