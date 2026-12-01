// The platform layer owns surface creation so the render backend needs no OS
// headers. Only this translation unit sees the Vulkan declarations; the window
// interface keeps them opaque.

#include "win32_surface.hpp"

#if !defined(WIN32_LEAN_AND_MEAN)
#define WIN32_LEAN_AND_MEAN
#endif
#if !defined(NOMINMAX)
#define NOMINMAX
#endif

#include <windows.h>

#include <vulkan/vulkan.h>
#include <vulkan/vulkan_win32.h>

namespace jewel::platform::win32 {

namespace {

struct SurfaceApi {
    HMODULE module = nullptr;
    PFN_vkGetInstanceProcAddr getInstanceProcAddr = nullptr;
};

const SurfaceApi& surfaceApi() {
    static const SurfaceApi api = [] {
        SurfaceApi loaded;
        loaded.module = ::LoadLibraryW(L"vulkan-1.dll");
        if (loaded.module != nullptr) {
            loaded.getInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(
                ::GetProcAddress(loaded.module, "vkGetInstanceProcAddr"));
        }
        return loaded;
    }();
    return api;
}

} // namespace

NativeHandle createVulkanSurface(void* hwnd, void* instance) {
    const SurfaceApi& api = surfaceApi();
    if (api.getInstanceProcAddr == nullptr || hwnd == nullptr || instance == nullptr) {
        return {};
    }
    const auto create = reinterpret_cast<PFN_vkCreateWin32SurfaceKHR>(
        api.getInstanceProcAddr(static_cast<VkInstance>(instance), "vkCreateWin32SurfaceKHR"));
    if (create == nullptr) {
        return {};
    }

    VkWin32SurfaceCreateInfoKHR info{};
    info.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
    info.hinstance = ::GetModuleHandleW(nullptr);
    info.hwnd = static_cast<HWND>(hwnd);

    VkSurfaceKHR surface = VK_NULL_HANDLE;
    if (create(static_cast<VkInstance>(instance), &info, nullptr, &surface) != VK_SUCCESS) {
        return {};
    }
    return NativeHandle{surface};
}

void destroyVulkanSurface(void* instance, NativeHandle surface) {
    const SurfaceApi& api = surfaceApi();
    if (api.getInstanceProcAddr == nullptr || instance == nullptr || !surface) {
        return;
    }
    const auto destroy = reinterpret_cast<PFN_vkDestroySurfaceKHR>(
        api.getInstanceProcAddr(static_cast<VkInstance>(instance), "vkDestroySurfaceKHR"));
    if (destroy != nullptr) {
        destroy(static_cast<VkInstance>(instance), static_cast<VkSurfaceKHR>(surface.value),
                nullptr);
    }
}

} // namespace jewel::platform::win32
