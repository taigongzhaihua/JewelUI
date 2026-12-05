#include "render/vulkan/vulkan_internal.hpp"

#include <windows.h>

#include <mutex>

namespace jewel::render::vulkan {

namespace {

VulkanApi g_api;
std::string g_error;
std::once_flag g_loaded;

PFN_vkVoidFunction lookup(PFN_vkGetInstanceProcAddr getProcAddr, VkInstance instance,
                          const char* name) {
    return getProcAddr(instance, name);
}

void loadLoaderApi(std::string& error) {
    g_api.module = ::LoadLibraryW(L"vulkan-1.dll");
    if (g_api.module == nullptr) {
        error = "vulkan-1.dll was not found; install a Vulkan capable display driver";
        return;
    }

    const auto getProcAddr =
        reinterpret_cast<PFN_vkGetInstanceProcAddr>(::GetProcAddress(g_api.module,
                                                                     "vkGetInstanceProcAddr"));
    if (getProcAddr == nullptr) {
        error = "vulkan-1.dll does not export vkGetInstanceProcAddr";
        ::FreeLibrary(g_api.module);
        g_api.module = nullptr;
        return;
    }
    g_api.vkGetInstanceProcAddr = getProcAddr;

    // Only these can be resolved before an instance exists. vkEnumerateInstanceVersion
    // is optional: it is missing on 1.0 loaders.
    g_api.vkCreateInstance =
        reinterpret_cast<PFN_vkCreateInstance>(lookup(getProcAddr, nullptr, "vkCreateInstance"));
    g_api.vkEnumerateInstanceExtensionProperties = reinterpret_cast<PFN_vkEnumerateInstanceExtensionProperties>(
        lookup(getProcAddr, nullptr, "vkEnumerateInstanceExtensionProperties"));
    g_api.vkEnumerateInstanceLayerProperties = reinterpret_cast<PFN_vkEnumerateInstanceLayerProperties>(
        lookup(getProcAddr, nullptr, "vkEnumerateInstanceLayerProperties"));
    g_api.vkEnumerateInstanceVersion = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
        lookup(getProcAddr, nullptr, "vkEnumerateInstanceVersion"));

    if (g_api.vkCreateInstance == nullptr ||
        g_api.vkEnumerateInstanceExtensionProperties == nullptr) {
        error = "vulkan-1.dll is missing the global entry points";
        ::FreeLibrary(g_api.module);
        g_api.module = nullptr;
    }
}

} // namespace

bool VulkanApi::resolve(PFN_vkGetInstanceProcAddr getProcAddr, VkInstance instance) {
    if (getProcAddr == nullptr) {
        return false;
    }

#define JEWEL_VULKAN_RESOLVE(name)                                                                 \
    name = reinterpret_cast<PFN_##name>(getProcAddr(instance, #name));                             \
    if (name == nullptr) {                                                                         \
        /* Global entry points are not dispatched through the instance. */                         \
        name = reinterpret_cast<PFN_##name>(getProcAddr(nullptr, #name));                          \
    }
    JEWEL_VULKAN_FUNCTIONS(JEWEL_VULKAN_RESOLVE)
#undef JEWEL_VULKAN_RESOLVE

    // Without these the backend cannot render; the debug and present helpers are
    // optional and checked at the call site.
    std::string missing;
#define JEWEL_VULKAN_REQUIRE(name)                                                                 \
    if (name == nullptr) {                                                                         \
        missing += missing.empty() ? #name : std::string(", ") + #name;                            \
    }
    JEWEL_VULKAN_REQUIRE(vkCreateInstance)
    JEWEL_VULKAN_REQUIRE(vkDestroyInstance)
    JEWEL_VULKAN_REQUIRE(vkEnumeratePhysicalDevices)
    JEWEL_VULKAN_REQUIRE(vkGetPhysicalDeviceProperties)
    JEWEL_VULKAN_REQUIRE(vkGetPhysicalDeviceFeatures2)
    JEWEL_VULKAN_REQUIRE(vkGetPhysicalDeviceQueueFamilyProperties)
    JEWEL_VULKAN_REQUIRE(vkGetPhysicalDeviceSurfaceSupportKHR)
    JEWEL_VULKAN_REQUIRE(vkGetPhysicalDeviceSurfaceCapabilitiesKHR)
    JEWEL_VULKAN_REQUIRE(vkGetPhysicalDeviceSurfaceFormatsKHR)
    JEWEL_VULKAN_REQUIRE(vkGetPhysicalDeviceSurfacePresentModesKHR)
    JEWEL_VULKAN_REQUIRE(vkCreateDevice)
    JEWEL_VULKAN_REQUIRE(vkDestroyDevice)
    JEWEL_VULKAN_REQUIRE(vkGetDeviceQueue)
    JEWEL_VULKAN_REQUIRE(vkCreateSwapchainKHR)
    JEWEL_VULKAN_REQUIRE(vkDestroySwapchainKHR)
    JEWEL_VULKAN_REQUIRE(vkGetSwapchainImagesKHR)
    JEWEL_VULKAN_REQUIRE(vkAcquireNextImageKHR)
    JEWEL_VULKAN_REQUIRE(vkQueuePresentKHR)
    JEWEL_VULKAN_REQUIRE(vkQueueSubmit)
    JEWEL_VULKAN_REQUIRE(vkCreateCommandPool)
    JEWEL_VULKAN_REQUIRE(vkAllocateCommandBuffers)
    JEWEL_VULKAN_REQUIRE(vkCreateSemaphore)
    JEWEL_VULKAN_REQUIRE(vkCreateFence)
    JEWEL_VULKAN_REQUIRE(vkCreateImageView)
    JEWEL_VULKAN_REQUIRE(vkCreateShaderModule)
    JEWEL_VULKAN_REQUIRE(vkCreateGraphicsPipelines)
    JEWEL_VULKAN_REQUIRE(vkCmdPipelineBarrier)
    JEWEL_VULKAN_REQUIRE(vkCmdBeginRendering)
    JEWEL_VULKAN_REQUIRE(vkCmdEndRendering)
    JEWEL_VULKAN_REQUIRE(vkCmdDraw)
    JEWEL_VULKAN_REQUIRE(vkCreateBuffer)
    JEWEL_VULKAN_REQUIRE(vkDestroyBuffer)
    JEWEL_VULKAN_REQUIRE(vkGetBufferMemoryRequirements)
    JEWEL_VULKAN_REQUIRE(vkAllocateMemory)
    JEWEL_VULKAN_REQUIRE(vkFreeMemory)
    JEWEL_VULKAN_REQUIRE(vkBindBufferMemory)
    JEWEL_VULKAN_REQUIRE(vkMapMemory)
    JEWEL_VULKAN_REQUIRE(vkUnmapMemory)
    JEWEL_VULKAN_REQUIRE(vkCreateDescriptorPool)
    JEWEL_VULKAN_REQUIRE(vkCreateDescriptorSetLayout)
    JEWEL_VULKAN_REQUIRE(vkAllocateDescriptorSets)
    JEWEL_VULKAN_REQUIRE(vkUpdateDescriptorSets)
    JEWEL_VULKAN_REQUIRE(vkCmdBindDescriptorSets)
    JEWEL_VULKAN_REQUIRE(vkCreateImage)
    JEWEL_VULKAN_REQUIRE(vkDestroyImage)
    JEWEL_VULKAN_REQUIRE(vkGetImageMemoryRequirements)
    JEWEL_VULKAN_REQUIRE(vkBindImageMemory)
    JEWEL_VULKAN_REQUIRE(vkCmdCopyImageToBuffer)
    JEWEL_VULKAN_REQUIRE(vkCmdCopyImage)
#undef JEWEL_VULKAN_REQUIRE

    if (!missing.empty()) {
        jewel::log(jewel::LogLevel::Error,
                   "the Vulkan loader is missing entry points: " + missing);
        return false;
    }
    return true;
}

VulkanApi* loadVulkan(std::string& error) {
    std::call_once(g_loaded, [] { loadLoaderApi(g_error); });
    if (g_api.module == nullptr) {
        error = g_error;
        return nullptr;
    }
    return &g_api;
}
const char* resultName(VkResult result) noexcept {
    switch (result) {
#define JEWEL_VK_RESULT(name)                                                                      \
    case name:                                                                                     \
        return #name;
        JEWEL_VK_RESULT(VK_SUCCESS)
        JEWEL_VK_RESULT(VK_NOT_READY)
        JEWEL_VK_RESULT(VK_TIMEOUT)
        JEWEL_VK_RESULT(VK_EVENT_SET)
        JEWEL_VK_RESULT(VK_EVENT_RESET)
        JEWEL_VK_RESULT(VK_INCOMPLETE)
        JEWEL_VK_RESULT(VK_ERROR_OUT_OF_HOST_MEMORY)
        JEWEL_VK_RESULT(VK_ERROR_OUT_OF_DEVICE_MEMORY)
        JEWEL_VK_RESULT(VK_ERROR_INITIALIZATION_FAILED)
        JEWEL_VK_RESULT(VK_ERROR_DEVICE_LOST)
        JEWEL_VK_RESULT(VK_ERROR_MEMORY_MAP_FAILED)
        JEWEL_VK_RESULT(VK_ERROR_LAYER_NOT_PRESENT)
        JEWEL_VK_RESULT(VK_ERROR_EXTENSION_NOT_PRESENT)
        JEWEL_VK_RESULT(VK_ERROR_FEATURE_NOT_PRESENT)
        JEWEL_VK_RESULT(VK_ERROR_INCOMPATIBLE_DRIVER)
        JEWEL_VK_RESULT(VK_ERROR_TOO_MANY_OBJECTS)
        JEWEL_VK_RESULT(VK_ERROR_FORMAT_NOT_SUPPORTED)
        JEWEL_VK_RESULT(VK_ERROR_FRAGMENTED_POOL)
        JEWEL_VK_RESULT(VK_ERROR_SURFACE_LOST_KHR)
        JEWEL_VK_RESULT(VK_ERROR_NATIVE_WINDOW_IN_USE_KHR)
        JEWEL_VK_RESULT(VK_SUBOPTIMAL_KHR)
        JEWEL_VK_RESULT(VK_ERROR_OUT_OF_DATE_KHR)
        JEWEL_VK_RESULT(VK_ERROR_VALIDATION_FAILED_EXT)
#undef JEWEL_VK_RESULT
    default:
        return "VK_RESULT_UNKNOWN";
    }
}

Result<void> check(VkResult result, std::string_view what) {
    if (result == VK_SUCCESS) {
        return {};
    }
    const std::string message =
        std::string(what) + " failed with " + resultName(result) + " (" +
        std::to_string(static_cast<int>(result)) + ")";
    const bool lost = result == VK_ERROR_DEVICE_LOST;
    jewel::log(lost ? jewel::LogLevel::Critical : jewel::LogLevel::Error, message);
    return Error{lost ? ErrorCode::DeviceLost : ErrorCode::Internal, message};
}

} // namespace jewel::render::vulkan
