#pragma once

/// @file
/// @brief Win32 原生窗口的 Vulkan 表面创建与销毁
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <platform/api/native_handle.hpp>

/// @brief Win32 后端中与 Vulkan 表面相关的内部函数
namespace jewel::platform::win32 {

/// @brief 为窗口创建 `VkSurfaceKHR`
///
/// Vulkan 加载器在首次调用时打开，并在整个进程内保持加载；表面由调用方负责
/// 销毁，窗口必须比表面存活更久。
/// @param[in] hwnd 原生窗口句柄。
/// @param[in] instance 调用方的 `VkInstance`，按不透明指针透传。
/// @return 新表面；加载器缺失或创建失败时为空句柄。
NativeHandle createVulkanSurface(void* hwnd, void* instance);

/// @brief 销毁 `createVulkanSurface()` 返回的表面
/// @param[in] instance 创建该表面时使用的 `VkInstance`。
/// @param[in] surface 待销毁的表面；空句柄时不做任何事。
void destroyVulkanSurface(void* instance, NativeHandle surface);

} // namespace jewel::platform::win32
