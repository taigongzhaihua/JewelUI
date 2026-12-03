#pragma once

/// @file
/// @brief 字号梯度中的一步 `TypeStyle`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/text/font.hpp>

namespace jewel::style {

/// @brief 字号梯度中的一步（设计 08 §4.2）。
///
/// 字体携带字族、回退链、字号与字重；布局倍数单独保存，使主题可以重新
/// 调整节奏而无需重新加载字体。
struct TypeStyle {
    /// @brief 平台 UI 字面的正文字体。
    Font font = Font::systemUI(14.0f);
    /// @brief 行高相对字号的倍数。
    float lineHeight = 1.2f;
    /// @brief 每个字簇之后的额外前进量，单位 DIP。
    float letterSpacing = 0.0f;

    /// @brief 比较两个排版样式。
    /// @param[in] other 待比较的样式。
    /// @return 全部字段相等时为 `true`。
    friend bool operator==(const TypeStyle&, const TypeStyle&) = default;
};

} // namespace jewel::style
