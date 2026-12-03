#pragma once

/// @file
/// @brief 垂直度量与装饰线定位的内部接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// 与布局分开，便于单独推敲与测试其中的算术。

#include <jewel/text/text_decoration.hpp>
#include <jewel/text/text_style.hpp>

#include <memory>
#include <vector>

/// @brief 文本模块内部实现。
namespace jewel::detail {

/// @brief 已打开的字体面；定义在 `font_face.hpp`。
class FontFace;

/// @brief 一块布局共用的垂直度量。
///
/// 取所有字体面的最大上升与下降，因此带深度降部的 CJK 回退字体不会改变只有
/// 拉丁文本的行高，所有行保持相同的基线间距。
struct LineMetrics {
    float ascent = 0.0f;     ///< 基线以上的高度，单位 DIP。
    float descent = 0.0f;    ///< 基线以下的高度，正数，单位 DIP。
    float lineHeight = 0.0f; ///< 相邻基线的距离，单位 DIP。
    float baseline = 0.0f;   ///< 行顶到基线，单位 DIP，等于上升加半个行距。
};

/// @brief 解析布局共用的垂直度量。
///
/// 没有可用字体面时退回按字号计算的常量。
/// @param[in] faces 布局用到的全部字体面，允许包含空指针。
/// @param[in] style 文本样式，提供字号与行高倍数。
/// @param[in] dpiScale DPI 缩放；非正时按 1 处理。
/// @return 整块文本统一的垂直度量，单位 DIP。
LineMetrics lineMetrics(const std::vector<std::shared_ptr<FontFace>>& faces,
                        const TextStyle& style,
                        float dpiScale) noexcept;

/// @brief 一条相对所在行的装饰线，单位 DIP。
struct DecorationRule {
    float y = 0.0f; ///< 装饰线上沿在布局空间中的位置，单位 DIP。
    float thickness = 0.0f; ///< 装饰线高度；不会薄于一个设备像素。
};

/// @brief 把装饰线放到指定行上。
///
/// 字体缺少装饰线度量时按字号比例估算；`lineTop` 与 `baseline` 必须来自同一次
/// `lineMetrics()` 计算，否则装饰线与文本会错位。
/// @param[in] decoration 装饰线定义，提供线型与可选偏移。
/// @param[in] face 提供装饰线度量的字体面。
/// @param[in] pixelSize 字号，单位设备像素。
/// @param[in] dpiScale DPI 缩放；非正时按 1 处理。
/// @param[in] lineTop 行顶在布局空间中的 y 坐标，单位 DIP。
/// @param[in] baseline 基线在布局空间中的 y 坐标，单位 DIP。
/// @return 装饰线的位置与厚度，单位 DIP。
DecorationRule decorationRule(const TextDecoration& decoration,
                              const FontFace& face,
                              float pixelSize,
                              float dpiScale,
                              float lineTop,
                              float baseline) noexcept;

} // namespace jewel::detail
