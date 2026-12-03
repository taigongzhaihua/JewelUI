#pragma once

/// @file
/// @brief 文本排版样式 `TextStyle` 与对齐、换行、截断策略。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/text/font.hpp>
#include <jewel/text/text_decoration.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace jewel {

/// @brief 行内文本的水平对齐方式。
enum class TextAlignment : std::uint8_t {
    Start,   ///< 与书写方向的开头对齐。
    Center,  ///< 居中。
    End,     ///< 与书写方向的末尾对齐。
    Justify  ///< 两端对齐，末行按开头对齐。
};

/// @brief 换行策略。
enum class TextWrapping : std::uint8_t {
    /// @brief 只保留显式换行，行可以溢出。
    NoWrap,
    /// @brief 在词边界换行，并在 CJK 字符串或超长单词内部换行。
    Wrap,
    /// @brief 只在词边界换行；超长单词会溢出。
    WrapWholeWords
};

/// @brief 溢出文本的截断方式。
enum class TextTrimming : std::uint8_t {
    None,               ///< 不截断。
    CharacterEllipsis,  ///< 按字符截断并追加省略号。
    WordEllipsis        ///< 按单词截断并追加省略号。
};

/// @brief 把字符串转换为 `TextLayout` 所需的全部排版参数。
///
/// OpenType 特性与可变轴位于 `Font`（`Font::withFeatures`、
/// `Font::withVariations`），因此样式中不再保存第二份。
///
/// 尺寸单位为 DIP。默认值描述 UI 正文：自动换行、左对齐、1.2 倍行高。
struct JEWEL_API TextStyle {
    /// @brief 字族链、字号（DIP）与样式轴。
    Font font = Font::systemUI(14.0f);
    /// @brief 空表示继承主题前景；绘制时解析。
    Brush foreground;
    /// @brief 行高相对字号的倍数；布局不会低于字体自身的 ascent + descent。
    float lineHeight = 1.2f;
    /// @brief 绝对行高，单位 DIP；为正时覆盖 `lineHeight`。
    float fixedLineHeight = 0.0f;
    /// @brief 水平对齐方式。
    TextAlignment alignment = TextAlignment::Start;
    /// @brief 换行策略。
    TextWrapping wrapping = TextWrapping::Wrap;
    /// @brief 溢出截断方式。
    TextTrimming trimming = TextTrimming::None;
    /// @brief 最大行数；0 表示不限。超出的行被丢弃，最后保留的行按 `trimming` 截断。
    std::uint32_t maxLines = 0;
    /// @brief 每个字簇之后的额外前进量，单位 DIP；负值收紧。
    float letterSpacing = 0.0f;
    /// @brief 空格在 `letterSpacing` 之外的额外前进量，单位 DIP。
    float wordSpacing = 0.0f;
    /// @brief 绘制布局时按顺序作用于每一行的装饰线。
    std::vector<TextDecoration> decorations;

    /// @brief 样式的缓存标识。
    ///
    /// 两个相等的键产生相同的布局。
    /// @return 稳定且可比较的键字符串。
    std::string key() const;
};

} // namespace jewel
