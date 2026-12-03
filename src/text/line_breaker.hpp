#pragma once

/// @file
/// @brief 断行规则的内部接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// 断行是对已整形簇的纯函数，不需要字体即可测试
// （见 tests/unit/text/layout_tests.cpp）。

#include <jewel/text/text_style.hpp>

#include <cstdint>
#include <span>
#include <vector>

/// @brief 文本模块内部实现。
namespace jewel::detail {

/// @brief 断行器看到的一个已整形簇。
///
/// 字节偏移是半开区间，与 UTF-8 输入一致。
struct BreakCluster {
    std::uint32_t beginByte = 0; ///< 起始字节偏移，包含。
    std::uint32_t endByte = 0; ///< 结束字节偏移，不包含。
    float advance = 0.0f; ///< 步进，单位 DIP，含字距与词间距。
    char32_t firstCodepoint = 0; ///< 簇的首个码位。
    char32_t lastCodepoint = 0; ///< 簇的末个码位。
    bool isSpace = false; ///< 可悬挂在软换行行尾的空白。
    bool isMandatoryBreak = false; ///< 强制换行（Lf、Cr、CrLf、U+2028、U+2029）。
};

/// @brief 一行文本：半开的簇区间。
struct BreakLine {
    std::uint32_t firstCluster = 0; ///< 首个簇的下标，包含。
    std::uint32_t lastCluster = 0; ///< 末个簇的下标，不包含。
    float advance = 0.0f; ///< 不计悬挂空白的步进，单位 DIP。
};

/// @brief 判断 UAX #14 是否允许在两个码位之间断行。
///
/// 不考虑换行模式；强制换行由簇的 `isMandatoryBreak` 表达，不由这里报告。
/// @param[in] before 断点前的码位。
/// @param[in] after 断点后的码位。
/// @return 允许断行时为 `true`。
bool isBreakOpportunity(char32_t before, char32_t after) noexcept;

/// @brief 判断码位是否为可在软换行处丢弃的空白。
///
/// 包括空格、制表符、em/en 空格与表意空格；不换行空格返回 `false`。
/// @param[in] codepoint 待查询的码位。
/// @return 可丢弃时为 `true`。
bool isBreakableSpace(char32_t codepoint) noexcept;

/// @brief 判断码位是否为行终止符。
///
/// 行终止符为 Lf、Cr、U+2028 与 U+2029。
/// @param[in] codepoint 待查询的码位。
/// @return 是行终止符时为 `true`。
bool isLineTerminator(char32_t codepoint) noexcept;

/// @brief 贪心填充行。
///
/// `maxWidth <= 0` 时每个强制换行各成一行。`Wrap` 在行内最后一个断行机会
/// 处断开，单个单词放不下时退回按字符断开；`WrapWholeWords` 只在断行机会处
/// 断开，长单词会溢出。
///
/// @param[in] clusters 待切分的簇，按视觉顺序排列。
/// @param[in] maxWidth 行宽上限，单位 DIP；非正表示不按宽度断行。
/// @param[in] wrapping 换行方式。
/// @return 切分出的行；`clusters` 为空时返回空结果。
std::vector<BreakLine>
breakLines(std::span<const BreakCluster> clusters, float maxWidth, TextWrapping wrapping);

/// @brief 簇区间去掉行尾空白后的步进。
/// @param[in] clusters 待测量的簇区间。
/// @return 步进，单位 DIP；区间为空时返回 0。
float advanceWithoutTrailingSpaces(std::span<const BreakCluster> clusters) noexcept;

} // namespace jewel::detail
