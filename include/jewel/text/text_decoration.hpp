#pragma once

/// @file
/// @brief 文本装饰线 `TextDecoration`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/dash_style.hpp>

#include <cstdint>

namespace jewel {

/// @brief 装饰线相对于文本的位置。
enum class TextDecorationLine : std::uint8_t {
    Underline,     ///< 下划线，位于基线下方。
    Overline,      ///< 上划线，位于行顶下方。
    Strikethrough  ///< 删除线，位于基线附近。
};

/// @brief 随一行文本绘制的装饰线。
///
/// 装饰线不影响行框：它们按字体度量绘制，也不参与命中测试。
struct JEWEL_API TextDecoration {
    TextDecorationLine line = TextDecorationLine::Underline; ///< 装饰线位置。
    /// @brief 画刷；空表示使用文本前景画刷。
    Brush brush;
    /// @brief 线宽，单位 DIP；0 表示读取字体的下划线厚度。
    float thickness = 0.0f;
    /// @brief 相对参考边缘的偏移，单位 DIP；0 表示读取字体度量。
    ///
    /// 正值把线推离参考边缘：下划线从基线向下，删除线从基线向上，上划线
    /// 从行顶向下。
    float offset = 0.0f;
    /// @brief 沿装饰线的虚线样式；空表示实线。
    DashStyle dash;
    /// @brief 跳过字形下伸部分而不是直接穿过；尚未实现，当前始终绘制连续直线。
    bool skipInk = false;

    /// @brief 比较两条装饰线的全部参数。
    /// @param[in] lhs 左值。
    /// @param[in] rhs 右值。
    /// @return 全部参数相等时为 `true`。
    friend bool operator==(const TextDecoration& lhs, const TextDecoration& rhs) noexcept {
        return lhs.line == rhs.line && lhs.brush == rhs.brush && lhs.thickness == rhs.thickness &&
               lhs.offset == rhs.offset && lhs.dash == rhs.dash && lhs.skipInk == rhs.skipInk;
    }

    /// @brief 比较两条装饰线是否不同。
    /// @param[in] lhs 左值。
    /// @param[in] rhs 右值。
    /// @return 任一参数不同时为 `true`。
    friend bool operator!=(const TextDecoration& lhs, const TextDecoration& rhs) noexcept {
        return !(lhs == rhs);
    }
};

} // namespace jewel
