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

#include <jewel/ui/element.hpp>

namespace jewel {

/// @brief 窗口配置。
///
/// 只包含 M0 阶段能够兑现的字段；窗口模式、背景材质、画刷与所有者会随平台能力
/// 在 S0.7+ 加入。
struct WindowOptions {
    std::string title = "JewelUI"; ///< 窗口标题。
    float width = 960.0f; ///< 客户区宽度，单位 DIP。
    float height = 640.0f; ///< 客户区高度，单位 DIP。
    float minWidth = 320.0f; ///< 客户区最小宽度，单位 DIP。
    float minHeight = 240.0f; ///< 客户区最小高度，单位 DIP。
    bool resizable = true; ///< 是否允许用户调整窗口大小。
    bool centered = true; ///< 首次显示时是否在屏幕上居中。
    Element content; ///< 窗口承载的内容元素；空元素表示没有内容。
};

} // namespace jewel
