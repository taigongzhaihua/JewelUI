#include "render/vulkan/vulkan_internal.hpp"

#include <algorithm>
#include <array>

namespace jewel::render::vulkan {

namespace {

const char* formatName(VkFormat format) noexcept {
    switch (format) {
    case VK_FORMAT_B8G8R8A8_SRGB:
        return "B8G8R8A8_SRGB";
    case VK_FORMAT_R8G8B8A8_SRGB:
        return "R8G8B8A8_SRGB";
    case VK_FORMAT_B8G8R8A8_UNORM:
        return "B8G8R8A8_UNORM";
    case VK_FORMAT_R8G8B8A8_UNORM:
        return "R8G8B8A8_UNORM";
    case VK_FORMAT_A2B10G10R10_UNORM_PACK32:
        return "A2B10G10R10_UNORM_PACK32";
    default:
        return "OTHER";
    }
}

std::uint32_t clampImageCount(const VkSurfaceCapabilitiesKHR& capabilities) {
    // One image more than the minimum keeps the CPU from stalling on acquire,
    // capped at three to bound latency and memory.
    std::uint32_t count = capabilities.minImageCount + 1;
    if (capabilities.maxImageCount > 0) {
        count = std::min(count, capabilities.maxImageCount);
    }
    return std::min(count, 3u);
}

} // namespace

VulkanSwapchain::VulkanSwapchain(const VulkanApi& api, VulkanDevice& device,
                                 const SwapchainDesc& desc)
    : api_(api), device_(device), desc_(desc),
      pendingWidth_(desc.width), pendingHeight_(desc.height) {}

VulkanSwapchain::~VulkanSwapchain() {
    destroy();
}

void VulkanSwapchain::requestResize(std::uint32_t width, std::uint32_t height) {
    if (width == 0 || height == 0) {
        // Minimised windows report an empty client area: keep the last images and
        // stop presenting until a valid size returns.
        return;
    }
    pendingWidth_ = width;
    pendingHeight_ = height;
}

Result<void> VulkanSwapchain::create() {
    if (const Result<void> surface = createSurface(); !surface) {
        return surface;
    }
    // The device is created against the first surface, because presentation
    // support can only be tested with one.
    if (const Result<void> device = device_.ensureDevice(surface_); !device) {
        return device;
    }
    return createImages();
}

Result<void> VulkanSwapchain::createSurface() {
    const platform::NativeHandle surface = desc_.window->createSurface(
        platform::NativeHandle{reinterpret_cast<void*>(device_.instance())});
    if (!surface) {
        return Error{ErrorCode::Unsupported, "the platform could not create a Vulkan surface"};
    }
    surface_ = static_cast<VkSurfaceKHR>(surface.value);
    return {};
}

Result<void> VulkanSwapchain::rebuild(bool force) {
    if (swapchain_ == VK_NULL_HANDLE) {
        return createImages();
    }
    if (!force && !isResizePending()) {
        return {};
    }
    if (const Result<void> idle = device_.waitIdle(); !idle) {
        return idle;
    }
    return createImages();
}

Result<void> VulkanSwapchain::createImages() {
    VkSurfaceCapabilitiesKHR capabilities{};
    if (const Result<void> queried = check(
            api_.vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device_.physicalDevice(), surface_,
                                                          &capabilities),
            "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
        !queried) {
        return queried;
    }

    const VkExtent2D extent = [&] {
        if (capabilities.currentExtent.width != UINT32_MAX) {
            return capabilities.currentExtent;
        }
        return VkExtent2D{std::clamp(pendingWidth_, capabilities.minImageExtent.width,
                                    capabilities.maxImageExtent.width),
                          std::clamp(pendingHeight_, capabilities.minImageExtent.height,
                                     capabilities.maxImageExtent.height)};
    }();

    VkSurfaceFormatKHR format{};
    format.format = VK_FORMAT_B8G8R8A8_SRGB;
    format.colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    {
        std::uint32_t count = 0;
        if (const Result<void> queried = check(
                api_.vkGetPhysicalDeviceSurfaceFormatsKHR(device_.physicalDevice(), surface_,
                                                         &count, nullptr),
                "vkGetPhysicalDeviceSurfaceFormatsKHR");
            !queried) {
            return queried;
        }
        std::vector<VkSurfaceFormatKHR> formats(count);
        if (count > 0) {
            if (const Result<void> listed =
                    check(api_.vkGetPhysicalDeviceSurfaceFormatsKHR(device_.physicalDevice(),
                                                                   surface_, &count,
                                                                   formats.data()),
                          "vkGetPhysicalDeviceSurfaceFormatsKHR");
                !listed) {
                return listed;
            }
            formats.resize(count);
        }

        const std::array<VkFormat, 2> preferred{VK_FORMAT_B8G8R8A8_SRGB, VK_FORMAT_R8G8B8A8_SRGB};
        bool found = false;
        for (const VkFormat candidate : preferred) {
            for (const VkSurfaceFormatKHR& available : formats) {
                if (available.format == candidate &&
                    available.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                    format = available;
                    found = true;
                    break;
                }
            }
            if (found) {
                break;
            }
        }
        if (!found) {
            if (formats.empty()) {
                return Error{ErrorCode::Unsupported, "the surface exposes no image format"};
            }
            format = formats.front();
        }
    }

    VkCompositeAlphaFlagBitsKHR composite = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if ((capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) == 0) {
        const std::array<VkCompositeAlphaFlagBitsKHR, 3> fallbacks{
            VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR};
        for (const VkCompositeAlphaFlagBitsKHR candidate : fallbacks) {
            if ((capabilities.supportedCompositeAlpha & candidate) != 0) {
                composite = candidate;
                break;
            }
        }
    }

    const VkSwapchainKHR previous = swapchain_;
    const std::uint32_t imageCount = clampImageCount(capabilities);
    // 背景模糊要拷贝窗口内容，交换链因此需要拷贝源用途（驱动不支持时降级不可用）。
    // TRANSFER_DST 让增量重绘可以把常驻场景纹理整块拷贝进来。
    VkImageUsageFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if ((capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0) {
        usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    }
    transferDst_ = (capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT) != 0;
    if (transferDst_) {
        usage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    }

    std::uint32_t presentModeCount = 0;
    api_.vkGetPhysicalDeviceSurfacePresentModesKHR(device_.physicalDevice(), surface_,
                                                  &presentModeCount, nullptr);
    std::vector<VkPresentModeKHR> presentModes(presentModeCount);
    if (presentModeCount > 0) {
        api_.vkGetPhysicalDeviceSurfacePresentModesKHR(device_.physicalDevice(), surface_,
                                                       &presentModeCount, presentModes.data());
        presentModes.resize(presentModeCount);
    }
    VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
    if (!desc_.vsync) {
        for (const VkPresentModeKHR candidate : presentModes) {
            if (candidate == VK_PRESENT_MODE_MAILBOX_KHR) {
                presentMode = candidate;
                break;
            }
        }
    }

    VkSwapchainCreateInfoKHR info{};
    info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    info.surface = surface_;
    info.minImageCount = imageCount;
    info.imageFormat = format.format;
    info.imageColorSpace = format.colorSpace;
    info.imageExtent = extent;
    info.imageArrayLayers = 1;
    info.imageUsage = usage;
    info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.preTransform = capabilities.currentTransform;
    info.compositeAlpha = composite;
    info.presentMode = presentMode;
    info.clipped = VK_TRUE;
    info.oldSwapchain = previous;

    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    const VkResult created = api_.vkCreateSwapchainKHR(device_.device(), &info, nullptr, &swapchain);
    if (created != VK_SUCCESS) {
        // Keep the previous swapchain usable when the rebuild fails.
        return check(created, "vkCreateSwapchainKHR");
    }
    if (previous != VK_NULL_HANDLE) {
        api_.vkDestroySwapchainKHR(device_.device(), previous, nullptr);
    }
    swapchain_ = swapchain;
    format_ = format.format;
    extent_ = extent;

    for (const VkImageView view : imageViews_) {
        api_.vkDestroyImageView(device_.device(), view, nullptr);
    }
    imageViews_.clear();
    images_.clear();

    std::uint32_t count = 0;
    if (const Result<void> listed =
            check(api_.vkGetSwapchainImagesKHR(device_.device(), swapchain_, &count, nullptr),
                  "vkGetSwapchainImagesKHR");
        !listed) {
        return listed;
    }
    images_.resize(count);
    if (const Result<void> listed =
            check(api_.vkGetSwapchainImagesKHR(device_.device(), swapchain_, &count, images_.data()),
                  "vkGetSwapchainImagesKHR");
        !listed) {
        return listed;
    }
    images_.resize(count);

    imageViews_.resize(images_.size(), VK_NULL_HANDLE);
    for (std::size_t index = 0; index < images_.size(); ++index) {
        VkImageViewCreateInfo view{};
        view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        view.image = images_[index];
        view.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view.format = format_;
        view.components = {VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY,
                           VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY};
        view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        if (const Result<void> createdView = check(
                api_.vkCreateImageView(device_.device(), &view, nullptr, &imageViews_[index]),
                "vkCreateImageView");
            !createdView) {
            return createdView;
        }
    }

    info_.width = extent.width;
    info_.height = extent.height;
    info_.imageCount = static_cast<std::uint32_t>(images_.size());
    info_.vsync = presentMode == VK_PRESENT_MODE_FIFO_KHR;
    info_.format = formatName(format_);
    pendingWidth_ = extent.width;
    pendingHeight_ = extent.height;
    // 重建后常驻场景纹理与新图像不匹配：丢掉它，下一帧整屏重绘。
    destroySceneTarget();
    return {};
}

Result<void> VulkanSwapchain::ensureSceneTarget() {
    if (!transferDst_) {
        return Error{ErrorCode::Unsupported, "the swapchain images cannot be copy targets"};
    }
    SceneTarget& target = sceneTarget_;
    if (target.image.image != VK_NULL_HANDLE && target.image.extent.width == extent_.width &&
        target.image.extent.height == extent_.height && target.image.format == format_) {
        return {};
    }
    destroySceneTarget();
    if (const Result<void> created = device_.createTexture(extent_, format_, target.image);
        !created) {
        return created;
    }
    target.valid = false;
    return {};
}

void VulkanSwapchain::destroySceneTarget() {
    if (sceneTarget_.image.image == VK_NULL_HANDLE) {
        return;
    }
    device_.destroyTexture(sceneTarget_.image);
    sceneTarget_.valid = false;
    sceneTarget_.dpiScale = 0.0f;
}

void VulkanSwapchain::destroy() {
    if (api_.module == nullptr) {
        return;
    }
    destroySceneTarget();
    for (const VkImageView view : imageViews_) {
        if (view != VK_NULL_HANDLE) {
            api_.vkDestroyImageView(device_.device(), view, nullptr);
        }
    }
    imageViews_.clear();
    images_.clear();

    if (swapchain_ != VK_NULL_HANDLE) {
        api_.vkDestroySwapchainKHR(device_.device(), swapchain_, nullptr);
        swapchain_ = VK_NULL_HANDLE;
    }
    if (surface_ != VK_NULL_HANDLE) {
        desc_.window->destroySurface(
            platform::NativeHandle{reinterpret_cast<void*>(surface_)});
        surface_ = VK_NULL_HANDLE;
    }
    info_ = {};
}

} // namespace jewel::render::vulkan
