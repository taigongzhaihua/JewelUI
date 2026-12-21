#include <array>
#include <cstring>
#include <optional>

#include "render/vulkan/vulkan_internal.hpp"
#include "render/vulkan/vulkan_shaders.hpp"

namespace jewel::render::vulkan {

namespace {

constexpr std::uint32_t kRequiredVulkanMajor = 1;
constexpr std::uint32_t kRequiredVulkanMinor = 3;

const char* const kValidationLayer = "VK_LAYER_KHRONOS_validation";

VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                             VkDebugUtilsMessageTypeFlagsEXT /*types*/,
                                             const VkDebugUtilsMessengerCallbackDataEXT* data,
                                             void* userData) {
    auto* device = static_cast<VulkanDevice*>(userData);
    const std::string message =
        data != nullptr && data->pMessage != nullptr ? data->pMessage : "validation message";

    if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0) {
        if (device != nullptr) {
            device->countValidationError();
        }
        jewel::log(jewel::LogLevel::Error, "[vulkan] " + message);
    } else if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0) {
        jewel::log(jewel::LogLevel::Warning, "[vulkan] " + message);
    } else {
        jewel::log(jewel::LogLevel::Trace, "[vulkan] " + message);
    }
    return VK_FALSE;
}

bool hasExtension(const std::vector<VkExtensionProperties>& available, const char* name) {
    for (const VkExtensionProperties& extension : available) {
        if (std::strcmp(extension.extensionName, name) == 0) {
            return true;
        }
    }
    return false;
}

std::vector<VkExtensionProperties> instanceExtensions(const VulkanApi& api) {
    std::uint32_t count = 0;
    if (api.vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr) != VK_SUCCESS) {
        return {};
    }
    std::vector<VkExtensionProperties> extensions(count);
    if (api.vkEnumerateInstanceExtensionProperties(nullptr, &count, extensions.data()) !=
        VK_SUCCESS) {
        return {};
    }
    extensions.resize(count);
    return extensions;
}

bool hasLayer(const VulkanApi& api, const char* name) {
    std::uint32_t count = 0;
    if (api.vkEnumerateInstanceLayerProperties(&count, nullptr) != VK_SUCCESS || count == 0) {
        return false;
    }
    std::vector<VkLayerProperties> layers(count);
    if (api.vkEnumerateInstanceLayerProperties(&count, layers.data()) != VK_SUCCESS) {
        return false;
    }
    for (std::uint32_t index = 0; index < count; ++index) {
        if (std::strcmp(layers[index].layerName, name) == 0) {
            return true;
        }
    }
    return false;
}

// // 数值越大越好；-1 表示拒绝该设备。
int scoreDevice(const VkPhysicalDeviceProperties& properties,
                const VkPhysicalDeviceMemoryProperties& memory,
                bool preferred) {
    if (VK_API_VERSION_MAJOR(properties.apiVersion) < kRequiredVulkanMajor ||
        (VK_API_VERSION_MAJOR(properties.apiVersion) == kRequiredVulkanMajor &&
         VK_API_VERSION_MINOR(properties.apiVersion) < kRequiredVulkanMinor)) {
        return -1;
    }
    if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU ||
        properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_OTHER) {
        return -1;
    }

    int score = 0;
    if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
        score += 1000;
    }
    if (preferred) {
        score += 500;
    }
    for (std::uint32_t heap = 0; heap < memory.memoryHeapCount; ++heap) {
        if ((memory.memoryHeaps[heap].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0) {
            score += static_cast<int>(memory.memoryHeaps[heap].size / (1024ull * 1024ull * 64ull));
        }
    }
    return score;
}

// 脏区换算到设备像素并夹进目标范围；空集（或完全在目标之外）返回空。
std::optional<VkRect2D> deviceDamageRect(const Rect& bounds, VkExtent2D extent, float dpiScale) {
    if (bounds.isEmpty()) {
        return std::nullopt;
    }
    const float scale = dpiScale > 0.0f ? dpiScale : 1.0f;
    const std::int32_t left = (std::max)(static_cast<std::int32_t>(std::floor(bounds.x * scale)), 0);
    const std::int32_t top = (std::max)(static_cast<std::int32_t>(std::floor(bounds.y * scale)), 0);
    const std::int32_t right =
        (std::min)(static_cast<std::int32_t>(std::ceil(bounds.right() * scale)),
                   static_cast<std::int32_t>(extent.width));
    const std::int32_t bottom =
        (std::min)(static_cast<std::int32_t>(std::ceil(bounds.bottom() * scale)),
                   static_cast<std::int32_t>(extent.height));
    if (right <= left || bottom <= top) {
        return std::nullopt;
    }
    return VkRect2D{VkOffset2D{left, top},
                    VkExtent2D{static_cast<std::uint32_t>(right - left),
                               static_cast<std::uint32_t>(bottom - top)}};
}

// 带模糊的合成组把影响范围扩到条目包围盒之外（模糊支撑），脏区因此算不准；这类帧整屏重绘。
bool hasBlurredLayer(const BuiltScene& scene) {
    for (const LayerSpan& span : scene.layers) {
        if (span.blurRadius > 0.0f || span.backdropBlurRadius > 0.0f) {
            return true;
        }
    }
    return false;
}

double rectArea(const VkRect2D& rect) {
    return static_cast<double>(rect.extent.width) * static_cast<double>(rect.extent.height);
}

} // namespace

VulkanDevice::VulkanDevice() = default;

VulkanDevice::~VulkanDevice() {
    shutdown();
}

Result<void> VulkanDevice::initialize(const DeviceDesc& desc) {
    if (device_ != VK_NULL_HANDLE || instance_ != VK_NULL_HANDLE) {
        return Error{ErrorCode::InvalidArgument, "VulkanDevice::initialize called twice"};
    }

    std::string loadError;
    api_ = loadVulkan(loadError);
    if (api_ == nullptr) {
        return Error{ErrorCode::Unsupported, std::move(loadError)};
    }
    desc_ = desc;
    ownerThread_ = std::this_thread::get_id();

    return createInstance(desc);
}

Result<void> VulkanDevice::createInstance(const DeviceDesc& desc) {
    std::uint32_t instanceVersion = VK_API_VERSION_1_0;
    if (api_->vkEnumerateInstanceVersion != nullptr) {
        if (const VkResult result = api_->vkEnumerateInstanceVersion(&instanceVersion);
            result != VK_SUCCESS) {
            return check(result, "vkEnumerateInstanceVersion");
        }
    }
    if (instanceVersion < VK_API_VERSION_1_3) {
        return Error{ErrorCode::Unsupported,
                     "Vulkan 1.3 is required (dynamic rendering); the loader reports " +
                         std::to_string(VK_API_VERSION_MAJOR(instanceVersion)) + "." +
                         std::to_string(VK_API_VERSION_MINOR(instanceVersion))};
    }

    const std::vector<VkExtensionProperties> available = instanceExtensions(*api_);
    std::vector<const char*> extensions{"VK_KHR_surface", "VK_KHR_win32_surface"};
    for (const char* required : {extensions[0], extensions[1]}) {
        if (!hasExtension(available, required)) {
            return Error{ErrorCode::Unsupported,
                         std::string("the Vulkan loader does not expose ") + required};
        }
    }

    const bool wantValidation = desc.enableValidation &&
                                hasExtension(available, VK_EXT_DEBUG_UTILS_EXTENSION_NAME) &&
                                hasLayer(*api_, kValidationLayer);
    if (desc.enableValidation && !wantValidation) {
        jewel::log(jewel::LogLevel::Warning,
                   "Vulkan validation was requested but the layer or VK_EXT_debug_utils is "
                   "missing; continuing without it");
    }
    if (wantValidation) {
        extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    }

    VkApplicationInfo application{};
    application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    application.pApplicationName = desc.applicationName.c_str();
    application.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
    application.pEngineName = "JewelUI";
    application.engineVersion = VK_MAKE_VERSION(0, 1, 0);
    application.apiVersion = VK_API_VERSION_1_3;

    std::vector<const char*> layers;
    if (wantValidation) {
        layers.push_back(kValidationLayer);
    }

    VkInstanceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &application;
    createInfo.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());
    createInfo.ppEnabledExtensionNames = extensions.data();
    createInfo.enabledLayerCount = static_cast<std::uint32_t>(layers.size());
    createInfo.ppEnabledLayerNames = layers.data();

    if (const Result<void> created =
            check(api_->vkCreateInstance(&createInfo, nullptr, &instance_), "vkCreateInstance");
        !created) {
        instance_ = VK_NULL_HANDLE;
        return created;
    }
    // // 解析只有实例存在后才有的入口点。
    if (!api_->resolve(api_->vkGetInstanceProcAddr, instance_)) {
        return Error{ErrorCode::Unsupported,
                     "the Vulkan loader is missing entry points required by the renderer"};
    }

    if (wantValidation) {
        VkDebugUtilsMessengerCreateInfoEXT messenger{};
        messenger.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
        messenger.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                                    VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        messenger.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                                VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                                VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        messenger.pfnUserCallback = &debugCallback;
        messenger.pUserData = this;
        if (api_->vkCreateDebugUtilsMessengerEXT == nullptr ||
            api_->vkCreateDebugUtilsMessengerEXT(
                instance_, &messenger, nullptr, &debugMessenger_) != VK_SUCCESS) {
            debugMessenger_ = VK_NULL_HANDLE;
            jewel::log(jewel::LogLevel::Warning,
                       "Vulkan validation is enabled but the debug messenger could not be created");
        }
    }
    return {};
}

Result<void> VulkanDevice::ensureDevice(VkSurfaceKHR surface) {
    if (device_ != VK_NULL_HANDLE) {
        VkBool32 supported = VK_FALSE;
        if (const Result<void> queried =
                check(api_->vkGetPhysicalDeviceSurfaceSupportKHR(
                          physicalDevice_, queueFamily_, surface, &supported),
                      "vkGetPhysicalDeviceSurfaceSupportKHR");
            !queried) {
            return queried;
        }
        if (supported == VK_FALSE) {
            return Error{ErrorCode::Unsupported,
                         "M0 supports windows whose surface the graphics queue can present to"};
        }
        return {};
    }
    return pickPhysicalDevice(surface);
}

Result<void> VulkanDevice::pickPhysicalDevice(VkSurfaceKHR surface) {
    std::uint32_t count = 0;
    if (const Result<void> enumerated =
            check(api_->vkEnumeratePhysicalDevices(instance_, &count, nullptr),
                  "vkEnumeratePhysicalDevices");
        !enumerated) {
        return enumerated;
    }
    if (count == 0) {
        return Error{ErrorCode::Unsupported, "no Vulkan physical device is available"};
    }
    std::vector<VkPhysicalDevice> candidates(count);
    if (const Result<void> enumerated =
            check(api_->vkEnumeratePhysicalDevices(instance_, &count, candidates.data()),
                  "vkEnumeratePhysicalDevices");
        !enumerated) {
        return enumerated;
    }

    int bestScore = -1;
    std::uint32_t bestFamily = 0;
    for (const VkPhysicalDevice candidate : candidates) {
        VkPhysicalDeviceProperties properties{};
        api_->vkGetPhysicalDeviceProperties(candidate, &properties);
        VkPhysicalDeviceMemoryProperties memory{};
        api_->vkGetPhysicalDeviceMemoryProperties(candidate, &memory);

        const bool preferred =
            !desc_.preferredDevice.empty() &&
            std::string(properties.deviceName).find(desc_.preferredDevice) != std::string::npos;
        const int score = scoreDevice(properties, memory, preferred);
        if (score < 0) {
            continue;
        }

        std::uint32_t familyCount = 0;
        api_->vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, nullptr);
        std::vector<VkQueueFamilyProperties> families(familyCount);
        api_->vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, families.data());

        std::optional<std::uint32_t> graphicsFamily;
        for (std::uint32_t index = 0; index < familyCount; ++index) {
            if ((families[index].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0) {
                continue;
            }
            VkBool32 present = VK_FALSE;
            if (api_->vkGetPhysicalDeviceSurfaceSupportKHR(candidate, index, surface, &present) !=
                VK_SUCCESS) {
                continue;
            }
            if (present == VK_TRUE) {
                graphicsFamily = index;
                break;
            }
        }
        if (!graphicsFamily.has_value()) {
            continue;
        }
        if (score > bestScore) {
            bestScore = score;
            physicalDevice_ = candidate;
            bestFamily = *graphicsFamily;
            info_.name = properties.deviceName;
            info_.apiVersion = properties.apiVersion;
            info_.driverVersion = properties.driverVersion;
            info_.vendorId = properties.vendorID;
            info_.deviceId = properties.deviceID;
            info_.discrete = properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
        }
    }

    if (physicalDevice_ == VK_NULL_HANDLE) {
        return Error{ErrorCode::Unsupported,
                     "no Vulkan device supports graphics and presentation for this window"};
    }
    queueFamily_ = bestFamily;
    return createLogicalDevice();
}

Result<void> VulkanDevice::createLogicalDevice() {
    if (api_->vkGetPhysicalDeviceFeatures2 == nullptr) {
        return Error{ErrorCode::Unsupported,
                     "the Vulkan loader does not expose vkGetPhysicalDeviceFeatures2"};
    }

    VkPhysicalDeviceVulkan13Features features13{};
    features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    features13.dynamicRendering = VK_TRUE;
    features13.synchronization2 = VK_TRUE;

    VkPhysicalDeviceFeatures2 features{};
    features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    features.pNext = &features13;
    api_->vkGetPhysicalDeviceFeatures2(physicalDevice_, &features);
    if (features13.dynamicRendering != VK_TRUE) {
        return Error{ErrorCode::Unsupported, "the device does not support dynamic rendering"};
    }

    const float priority = 1.0f;
    VkDeviceQueueCreateInfo queueInfo{};
    queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueInfo.queueFamilyIndex = queueFamily_;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &priority;

    const std::array<const char*, 1> extensions{VK_KHR_SWAPCHAIN_EXTENSION_NAME};

    VkDeviceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    createInfo.pNext = &features13;
    createInfo.queueCreateInfoCount = 1;
    createInfo.pQueueCreateInfos = &queueInfo;
    createInfo.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());
    createInfo.ppEnabledExtensionNames = extensions.data();

    if (const Result<void> created =
            check(api_->vkCreateDevice(physicalDevice_, &createInfo, nullptr, &device_),
                  "vkCreateDevice");
        !created) {
        device_ = VK_NULL_HANDLE;
        return created;
    }

    api_->vkGetDeviceQueue(device_, queueFamily_, 0, &queue_);

    const Result<void> frames = createFrameSlots();
    if (!frames) {
        return frames;
    }
    return {};
}

Result<std::unique_ptr<ISwapchain>> VulkanDevice::createSwapchain(const SwapchainDesc& desc) {
    checkOwnerThread("createSwapchain");
    if (api_ == nullptr || instance_ == VK_NULL_HANDLE) {
        return Error{ErrorCode::InvalidHandle, "createSwapchain called before initialize()"};
    }
    if (desc.window == nullptr) {
        return Error{ErrorCode::InvalidArgument, "createSwapchain requires a window"};
    }
    if (desc.width == 0 || desc.height == 0) {
        return Error{ErrorCode::InvalidArgument, "createSwapchain requires a non-empty size"};
    }

    auto swapchain = std::make_unique<VulkanSwapchain>(*api_, *this, desc);
    // // 必须先有表面才能选择物理设备。
    if (const Result<void> created = swapchain->create(); !created) {
        return created.error();
    }
    return std::unique_ptr<ISwapchain>(std::move(swapchain));
}

Result<void> VulkanDevice::encodeFrame(ISwapchain& target, const SceneSnapshot& scene) {
    const Result<void> result = encodeFrameImpl(target, scene);
    if (!result && result.error().code == ErrorCode::DeviceLost) {
        deviceLost_ = true;
    }
    return result;
}

Result<void> VulkanDevice::encodeFrameImpl(ISwapchain& target, const SceneSnapshot& scene) {
    checkOwnerThread("encodeFrame");
    if (deviceLost_) {
        return Error{ErrorCode::DeviceLost, "the Vulkan device was lost"};
    }
    if (device_ == VK_NULL_HANDLE) {
        return Error{ErrorCode::InvalidHandle, "encodeFrame requires an initialized device"};
    }

    auto* swapchain = dynamic_cast<VulkanSwapchain*>(&target);
    if (swapchain == nullptr) {
        return Error{ErrorCode::InvalidArgument, "the swapchain belongs to another backend"};
    }
    if (swapchain->isResizePending()) {
        if (const Result<void> rebuilt = swapchain->rebuild(); !rebuilt) {
            return rebuilt;
        }
    }

    if (const Result<void> pipeline = ensurePipeline(swapchain->format()); !pipeline) {
        return pipeline;
    }
    warmScenePipelines(swapchain->format());

    VulkanFrame& frame = frames_[frameIndex_];
    if (const Result<void> waited =
            check(api_->vkWaitForFences(device_, 1, &frame.inFlight, VK_TRUE, UINT64_MAX),
                  "vkWaitForFences");
        !waited) {
        return waited;
    }

    std::uint32_t imageIndex = 0;
    const VkResult acquired = api_->vkAcquireNextImageKHR(device_,
                                                          swapchain->handle(),
                                                          UINT64_MAX,
                                                          frame.imageAvailable,
                                                          VK_NULL_HANDLE,
                                                          &imageIndex);
    if (acquired == VK_ERROR_OUT_OF_DATE_KHR) {
        return swapchain->rebuild(true);
    }
    // // VK_SUBOPTIMAL_KHR 仍返回可用图像；重建在呈现之后进行。
    if (acquired != VK_SUCCESS && acquired != VK_SUBOPTIMAL_KHR) {
        return check(acquired, "vkAcquireNextImageKHR");
    }

    if (const Result<void> reset =
            check(api_->vkResetFences(device_, 1, &frame.inFlight), "vkResetFences");
        !reset) {
        return reset;
    }
    if (const Result<void> resetPool =
            check(api_->vkResetCommandPool(device_, frame.commandPool, 0), "vkResetCommandPool");
        !resetPool) {
        return resetPool;
    }

    VkCommandBufferBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (const Result<void> begun =
            check(api_->vkBeginCommandBuffer(frame.commandBuffer, &begin), "vkBeginCommandBuffer");
        !begun) {
        return begun;
    }

    // // 本帧飞行槽的实例缓冲在录制绘制前重写；三个槽让 CPU 领先 GPU。
    // // 大场景走块级复用：没变过的子树跳过压平，只把实例整块搬过来。
    flattenCache_.build(scene, built_);
    const BuiltScene& built = built_;
    if (const Result<void> uploaded = uploadInstances(frameIndex_, built.instances); !uploaded) {
        return uploaded;
    }
    if (const Result<void> glyphs = uploadGlyphs(frameIndex_, built.glyphInstances); !glyphs) {
        return glyphs;
    }
    // // 图集页面在录制帧命令缓冲之前上传：上传作为独立等待提交运行，使暂存内存
    // // 不进入帧生命周期。
    if (const Result<void> atlas = uploadAtlasPages(scene.atlasPages); !atlas) {
        return atlas;
    }
    // 图像描述符集同时引用实例缓冲，因此必须在 `uploadInstances()` 之后写入。
    if (const Result<void> images = uploadImages(frameIndex_, built.images); !images) {
        return images;
    }

    const VkExtent2D extent = swapchain->extent();
    const float dpiScale = scene.dpiScale > 0.0f ? scene.dpiScale : 1.0f;
    // 增量重绘：场景先画进常驻纹理（只更新脏区），再整块拷贝到交换链图像。交换链
    // 图像的内容不保证跨帧保留，所以常驻纹理才是"上一帧"的唯一出处。
    bool copied = false;
    if (swapchain->canCopyIntoImages()) {
        if (const Result<void> prepared = swapchain->ensureSceneTarget(); !prepared) {
            return prepared;
        }
        VulkanSwapchain::SceneTarget& resident = swapchain->sceneTarget();
        const bool hasContent = resident.valid && resident.dpiScale == dpiScale;
        const PassPlan plan =
            planPass(scene, built, extent, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, hasContent);
        if (plan.draw) {
            const std::span<const VkRect2D> passes{plan.rects.data(), plan.count};
            if (const Result<void> batches = recordScene(frame.commandBuffer, built, frameIndex_,
                                                         swapchain->format(), extent,
                                                         resident.image.image,
                                                         resident.image.view, dpiScale,
                                                         scene.clearColor, plan.limit, passes);
                !batches) {
                return batches;
            }
            endColorTarget(*api_, frame.commandBuffer, resident.image.image,
                           VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        }
        resident.valid = true;
        resident.dpiScale = dpiScale;
        copyColorTarget(*api_, frame.commandBuffer, resident.image.image,
                        swapchain->images()[imageIndex], extent);
        copied = true;
    }
    if (!copied) {
        // 交换链图像不能作为拷贝目标（或常驻纹理不可用）：退回整帧直绘。
        lastPass_.partial = false;
        lastPass_.damage = Rect{0.0f, 0.0f, scene.viewport.width, scene.viewport.height};
        if (const Result<void> batches = recordScene(frame.commandBuffer,
                                                     built,
                                                     frameIndex_,
                                                     swapchain->format(),
                                                     extent,
                                                     swapchain->images()[imageIndex],
                                                     swapchain->imageViews()[imageIndex],
                                                     scene.dpiScale,
                                                     scene.clearColor);
            !batches) {
            return batches;
        }
        endColorTarget(*api_,
                       frame.commandBuffer,
                       swapchain->images()[imageIndex],
                       VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    }

    if (const Result<void> ended =
            check(api_->vkEndCommandBuffer(frame.commandBuffer), "vkEndCommandBuffer");
        !ended) {
        return ended;
    }

    // 常驻纹理路径首次访问交换链图像的是拷贝，而不是颜色附件写入。
    const VkPipelineStageFlags waitStage = swapchain->canCopyIntoImages()
                                               ? VK_PIPELINE_STAGE_TRANSFER_BIT
                                               : VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &frame.imageAvailable;
    submit.pWaitDstStageMask = &waitStage;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &frame.commandBuffer;
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &frame.renderFinished;
    if (const Result<void> submitted =
            check(api_->vkQueueSubmit(queue_, 1, &submit, frame.inFlight), "vkQueueSubmit");
        !submitted) {
        return submitted;
    }

    VkPresentInfoKHR present{};
    present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &frame.renderFinished;
    present.swapchainCount = 1;
    const VkSwapchainKHR handle = swapchain->handle();
    present.pSwapchains = &handle;
    present.pImageIndices = &imageIndex;

    const VkResult presented = api_->vkQueuePresentKHR(queue_, &present);
    if (presented == VK_ERROR_OUT_OF_DATE_KHR || presented == VK_SUBOPTIMAL_KHR) {
        return swapchain->rebuild(true);
    }
    if (const Result<void> checked = check(presented, "vkQueuePresentKHR"); !checked) {
        return checked;
    }

    frameIndex_ = (frameIndex_ + 1) % kFramesInFlight;
    return {};
}

VulkanDevice::PassPlan VulkanDevice::planPass(const SceneSnapshot& scene, const BuiltScene& built,
                                              VkExtent2D extent, VkImageLayout currentLayout,
                                              bool hasContent) {
    PassPlan plan;
    plan.limit.rect = VkRect2D{VkOffset2D{0, 0}, extent};
    // 没有上一帧内容、整屏作废、或存在模糊合成组时只能整屏重绘。
    if (!hasContent || scene.damage.entireTarget || hasBlurredLayer(built)) {
        lastPass_.partial = false;
        lastPass_.passes = 1;
        lastPass_.damage = Rect{0.0f, 0.0f, scene.viewport.width, scene.viewport.height};
        return plan;
    }
    const std::optional<VkRect2D> dirty =
        deviceDamageRect(scene.damage.bounds, extent, scene.dpiScale);
    if (!dirty.has_value()) {
        // 脏区为空：目标里的内容就是最新的。
        plan.draw = false;
        lastPass_.partial = true;
        lastPass_.passes = 0;
        lastPass_.damage = Rect{};
        return plan;
    }
    plan.limit.rect = *dirty;
    plan.limit.partial = true;
    plan.limit.currentLayout = currentLayout;

    // 脏区分散时按矩形分趟绘制：用它们的并集会把两块之间没变的区域一起重画。
    // 条目重叠或太碎（超过趟数上限）时，一趟并集反而更省。
    double paintedArea = 0.0;
    std::size_t count = 0;
    bool overflow = false;
    for (const Rect& rect : scene.damage.rects) {
        const std::optional<VkRect2D> converted =
            deviceDamageRect(rect, extent, scene.dpiScale);
        if (!converted.has_value()) {
            continue;
        }
        paintedArea += rectArea(*converted);
        if (count < kMaxDamagePasses) {
            plan.rects[count++] = *converted;
        } else {
            overflow = true;
        }
    }
    if (count < 2 || overflow || rectArea(*dirty) <= 2.0 * paintedArea) {
        count = 0;
    }
    plan.count = count;
    lastPass_.partial = true;
    lastPass_.passes = static_cast<std::uint32_t>(count == 0 ? 1 : count);
    lastPass_.damage = scene.damage.bounds;
    return plan;
}

Result<void> VulkanDevice::waitIdle() {
    if (device_ == VK_NULL_HANDLE) {
        return {};
    }
    checkOwnerThread("waitIdle");
    const Result<void> result = check(api_->vkDeviceWaitIdle(device_), "vkDeviceWaitIdle");
    if (!result && result.error().code == ErrorCode::DeviceLost) {
        deviceLost_ = true;
    }
    return result;
}

Result<void> VulkanDevice::noteDeviceLost() {
    if (!deviceLost_) {
        deviceLost_ = true;
        jewel::log(jewel::LogLevel::Critical,
                   "the Vulkan device was lost; the renderer needs to be recreated");
    }
    return Error{ErrorCode::DeviceLost, "the Vulkan device was lost"};
}

void VulkanDevice::shutdown() {
    // 合成资源持有设备内存，必须在设备销毁之前释放。
    if (device_ != VK_NULL_HANDLE) {
        destroyComposeResources();
    }
    if (api_ == nullptr) {
        return;
    }
    if (device_ != VK_NULL_HANDLE) {
        api_->vkDeviceWaitIdle(device_);
        destroyPipeline();
        destroyScenePipelines();
        destroyGlyphResources();
        destroyImageResources();
        destroySceneDescriptors();
        destroyInstanceBuffers();
        if (utilityPool_ != VK_NULL_HANDLE) {
            api_->vkDestroyCommandPool(device_, utilityPool_, nullptr);
            utilityPool_ = VK_NULL_HANDLE;
        }
        if (utilityFence_ != VK_NULL_HANDLE) {
            api_->vkDestroyFence(device_, utilityFence_, nullptr);
            utilityFence_ = VK_NULL_HANDLE;
        }
        for (VulkanFrame& frame : frames_) {
            if (frame.commandPool != VK_NULL_HANDLE) {
                api_->vkDestroyCommandPool(device_, frame.commandPool, nullptr);
            }
            if (frame.imageAvailable != VK_NULL_HANDLE) {
                api_->vkDestroySemaphore(device_, frame.imageAvailable, nullptr);
            }
            if (frame.renderFinished != VK_NULL_HANDLE) {
                api_->vkDestroySemaphore(device_, frame.renderFinished, nullptr);
            }
            if (frame.inFlight != VK_NULL_HANDLE) {
                api_->vkDestroyFence(device_, frame.inFlight, nullptr);
            }
            frame = {};
        }
        api_->vkDestroyDevice(device_, nullptr);
        device_ = VK_NULL_HANDLE;
        queue_ = VK_NULL_HANDLE;
        physicalDevice_ = VK_NULL_HANDLE;
    }
    if (debugMessenger_ != VK_NULL_HANDLE && api_->vkDestroyDebugUtilsMessengerEXT != nullptr) {
        api_->vkDestroyDebugUtilsMessengerEXT(instance_, debugMessenger_, nullptr);
        debugMessenger_ = VK_NULL_HANDLE;
    }
    if (instance_ != VK_NULL_HANDLE) {
        api_->vkDestroyInstance(instance_, nullptr);
        instance_ = VK_NULL_HANDLE;
    }
    deviceLost_ = false;
    frameIndex_ = 0;
}

void VulkanDevice::checkOwnerThread(std::string_view what) const {
    if (ownerThread_ != std::this_thread::get_id()) {
        throw jewel::LogicError("VulkanDevice::" + std::string(what) +
                                " must run on the render thread that called initialize()");
    }
}

namespace {

VkShaderModule createShaderModule(const VulkanApi& api,
                                  VkDevice device,
                                  const std::uint8_t* code,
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

} // namespace

Result<void> VulkanDevice::ensurePipeline(VkFormat format) {
    if (pipeline_ != VK_NULL_HANDLE && pipelineFormat_ == format) {
        return {};
    }
    destroyPipeline();

    const VkShaderModule vertexShader = createShaderModule(*api_, device_, ClearVS, ClearVSSize);
    const VkShaderModule pixelShader = createShaderModule(*api_, device_, ClearPS, ClearPSSize);
    if (vertexShader == VK_NULL_HANDLE || pixelShader == VK_NULL_HANDLE) {
        if (vertexShader != VK_NULL_HANDLE) {
            api_->vkDestroyShaderModule(device_, vertexShader, nullptr);
        }
        if (pixelShader != VK_NULL_HANDLE) {
            api_->vkDestroyShaderModule(device_, pixelShader, nullptr);
        }
        return Error{ErrorCode::Internal, "the clear shaders could not be created"};
    }

    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    pushRange.offset = 0;
    pushRange.size = sizeof(ClearColor);

    VkPipelineLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layoutInfo.pushConstantRangeCount = 1;
    layoutInfo.pPushConstantRanges = &pushRange;
    Result<void> result =
        check(api_->vkCreatePipelineLayout(device_, &layoutInfo, nullptr, &pipelineLayout_),
              "vkCreatePipelineLayout");

    if (result) {
        std::array<VkPipelineShaderStageCreateInfo, 2> stages{};
        stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = vertexShader;
        stages[0].pName = "ClearVS";
        stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = pixelShader;
        stages[1].pName = "ClearPS";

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
        blendAttachment.blendEnable = VK_FALSE;
        blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                         VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

        VkPipelineColorBlendStateCreateInfo blend{};
        blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        blend.attachmentCount = 1;
        blend.pAttachments = &blendAttachment;

        const std::array<VkDynamicState, 2> dynamicStates{VK_DYNAMIC_STATE_VIEWPORT,
                                                          VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynamic{};
        dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamic.dynamicStateCount = static_cast<std::uint32_t>(dynamicStates.size());
        dynamic.pDynamicStates = dynamicStates.data();

        VkPipelineRenderingCreateInfo rendering{};
        rendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
        rendering.colorAttachmentCount = 1;
        rendering.pColorAttachmentFormats = &format;

        VkGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pipelineInfo.pNext = &rendering;
        pipelineInfo.stageCount = static_cast<std::uint32_t>(stages.size());
        pipelineInfo.pStages = stages.data();
        pipelineInfo.pVertexInputState = &vertexInput;
        pipelineInfo.pInputAssemblyState = &assembly;
        pipelineInfo.pViewportState = &viewport;
        pipelineInfo.pRasterizationState = &raster;
        pipelineInfo.pMultisampleState = &multisample;
        pipelineInfo.pColorBlendState = &blend;
        pipelineInfo.pDynamicState = &dynamic;
        pipelineInfo.layout = pipelineLayout_;
        pipelineInfo.renderPass = VK_NULL_HANDLE;

        result = check(api_->vkCreateGraphicsPipelines(
                           device_, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline_),
                       "vkCreateGraphicsPipelines");
        if (result) {
            pipelineFormat_ = format;
        }
    }

    api_->vkDestroyShaderModule(device_, vertexShader, nullptr);
    api_->vkDestroyShaderModule(device_, pixelShader, nullptr);

    if (!result) {
        destroyPipeline();
    }
    return result;
}

void VulkanDevice::destroyPipeline() {
    if (pipeline_ != VK_NULL_HANDLE) {
        api_->vkDestroyPipeline(device_, pipeline_, nullptr);
        pipeline_ = VK_NULL_HANDLE;
    }
    if (pipelineLayout_ != VK_NULL_HANDLE) {
        api_->vkDestroyPipelineLayout(device_, pipelineLayout_, nullptr);
        pipelineLayout_ = VK_NULL_HANDLE;
    }
    pipelineFormat_ = VK_FORMAT_UNDEFINED;
}

} // namespace jewel::render::vulkan

namespace jewel::render {

std::unique_ptr<IRenderDevice> createRenderDevice() {
    return std::make_unique<vulkan::VulkanDevice>();
}

} // namespace jewel::render
