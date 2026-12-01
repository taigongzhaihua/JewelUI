#pragma once

#include <platform/api/native_handle.hpp>

namespace jewel::platform::win32 {

/// Creates a VkSurfaceKHR for `hwnd`. The Vulkan loader is opened on first use
/// and stays loaded for the process; an empty handle means the call failed.
/// `instance` is the caller's VkInstance, passed through opaquely.
NativeHandle createVulkanSurface(void* hwnd, void* instance);

/// Destroys a surface returned by createVulkanSurface().
void destroyVulkanSurface(void* instance, NativeHandle surface);

} // namespace jewel::platform::win32
