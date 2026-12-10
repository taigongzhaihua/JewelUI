#pragma once

/// @file
/// @brief 系统偏好查询：文本插入符的闪烁间隔与宽度。
///
/// 这两个值来自「控制面板 → 键盘 → 光标闪烁频率」与系统的插入符宽度，属于用户的
/// 无障碍偏好，应用不该写死。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <chrono>

namespace jewel::platform {

/// @brief 系统文本插入符的偏好。
struct CaretPreferences {
    /// 每次"亮/灭"切换的间隔。
    ///
    /// 系统把闪烁速率调成"无"时为 0，表示插入符应当常亮而不闪烁。
    std::chrono::milliseconds blinkInterval{0};
    /// 插入符宽度，设备像素。经典编辑控件用的就是系统的边框宽度。
    float widthPixels = 1.0f;
};

/// @brief 读取当前的系统插入符偏好。
///
/// 每次调用都重新查询，因此用户在系统设置里改完就生效，不需要重启或重挂窗口。
/// @return 当前偏好；读取失败时给出 `{0, 1}` 的安全默认。
CaretPreferences caretPreferences() noexcept;

} // namespace jewel::platform
