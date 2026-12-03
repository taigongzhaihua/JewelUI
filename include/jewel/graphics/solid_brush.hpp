#pragma once

/// @file
/// @brief 纯色画刷 `SolidBrush`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/color.hpp>

namespace jewel {

/// @brief 单一纯色，也是 `Color` 变成绘制内容的唯一入口。
///
/// 每个画刷结构都必须定义 `operator==`：`std::variant` 用它比较各个分支，
/// 缺少时编译器会默默选择 `operator Brush()`，导致比较无限递归。
struct SolidBrush {
    Color color; ///< 填充颜色。

    /// @brief 转换为通用画刷。
    /// @return 持有本颜色的画刷。
    operator Brush() const;

    /// @brief 比较两个纯色画刷。
    /// @param[in] other 待比较的画刷。
    /// @return 颜色相等时为 `true`。
    friend bool operator==(const SolidBrush&, const SolidBrush&) = default;
};

} // namespace jewel
