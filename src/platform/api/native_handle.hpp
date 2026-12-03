#pragma once

/// @file
/// @brief 不透明操作系统句柄的统一包装
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

/// @brief 平台抽象层：不透明句柄类型
namespace jewel::platform {

/// @brief 不透明的 OS 句柄（HWND、HINSTANCE、VkSurfaceKHR 等）
///
/// 只有平台与渲染内部知道它指向什么。句柄不表达所有权，销毁由创建它的
/// 模块负责。
struct NativeHandle {
    void* value = nullptr; ///< 底层句柄值，`nullptr` 表示空句柄。

    /// @brief 判断句柄是否非空
    /// @return 句柄非空时为 `true`。
    explicit operator bool() const noexcept { return value != nullptr; }

    friend bool operator==(const NativeHandle&, const NativeHandle&) = default;
};

} // namespace jewel::platform
