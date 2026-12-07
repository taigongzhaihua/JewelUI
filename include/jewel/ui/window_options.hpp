#pragma once

/// @file
/// @brief 窗口配置 `WindowOptions`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <string>

#include <jewel/graphics/color.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/window_mode.hpp>

#include <optional>

namespace jewel {

/// @brief 窗口配置。
///
/// 外观项（模式、圆角、系统背景材质、边框颜色）只在系统支持时生效：
/// `Window::capabilities()` 报告当前系统能兑现哪些。
struct WindowOptions {
    std::string title = "JewelUI"; ///< 窗口标题。
    float width = 960.0f; ///< 客户区宽度，单位 DIP。
    float height = 640.0f; ///< 客户区高度，单位 DIP。
    float minWidth = 320.0f; ///< 客户区最小宽度，单位 DIP。
    float minHeight = 240.0f; ///< 客户区最小高度，单位 DIP。
    bool resizable = true; ///< 是否允许用户调整窗口大小。
    bool centered = true; ///< 首次显示时是否在屏幕上居中。
    WindowMode mode = WindowMode::Normal; ///< 边框与装饰样式。
    WindowCornerPreference corner = WindowCornerPreference::Default; ///< 圆角偏好。
    WindowBackdrop backdrop = WindowBackdrop::None; ///< 系统背景材质。
    bool darkTitleBar = false; ///< 系统标题栏是否用深色。
    /// @brief 系统边框颜色
    ///
    /// 为空表示跟随系统；只有 `Window::capabilities().borderColor` 为真时生效。
    std::optional<Color> borderColor;
    Element content; ///< 窗口承载的内容元素；空元素表示没有内容。
};

} // namespace jewel
