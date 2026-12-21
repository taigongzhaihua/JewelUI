#pragma once

/// @file
/// @brief Jewel Everyday 视觉实现的共用几何、颜色与绘制辅助。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/animation/easing.hpp>
#include <jewel/animation/timeline.hpp>
#include <jewel/core/geometry.hpp>
#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/path_shape.hpp>
#include <jewel/graphics/shadow_style.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/text/text_layout.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <optional>

#include <style/everyday/everyday_tokens.hpp>

namespace jewel::style::everyday::detail {

/// @brief 是否为高对比度基线方案。
/// @param[in] theme 当前主题。
/// @return 对比度级别为 `High` 时为 `true`。
inline bool isHighContrast(const Theme& theme) noexcept {
    return theme.contrast() == style::ContrastLevel::High;
}

/// @brief 是否为深色模式。
/// @param[in] theme 当前主题。
/// @return 主题模式为 `Dark` 时为 `true`。
inline bool isDark(const Theme& theme) noexcept {
    return theme.mode() == ThemeMode::Dark;
}

/// @brief 是否要求减少动态效果。
/// @param[in] theme 当前主题。
/// @return 动效缩放为 0 时为 `true`。
inline bool reducedMotion(const Theme& theme) noexcept {
    return !(theme.motionScale() > 0.0f);
}

/// @brief 把文档给出的毫秒时长按主题动效缩放换算成动画时长。
/// @param[in] theme 当前主题。
/// @param[in] milliseconds 原始时长，单位毫秒。
/// @return 缩放后的时长；减少动效时为 0。
inline anim::Duration scaledDuration(const Theme& theme, std::int64_t milliseconds) noexcept {
    const double scaled = static_cast<double>(milliseconds) * theme.motionScale();
    return std::chrono::duration_cast<anim::Duration>(
        std::chrono::milliseconds{static_cast<std::int64_t>(std::llround(scaled))});
}

/// @brief 禁用态文字色（设计 10 §2.3）。
/// @param[in] theme 当前主题。
/// @return 浅色 `#929C9F`、深色 `#778580`、HC `#A6A6A6`。
inline Color disabledText(const Theme& theme) noexcept {
    if (isHighContrast(theme)) {
        return hex(0xA6A6A6);
    }
    return hex(isDark(theme) ? 0x778580 : 0x929C9F);
}

/// @brief 禁用态背景色（设计 10 §2.3）。
/// @param[in] theme 当前主题。
/// @return `SurfaceContainerLow`。
inline Color disabledBackground(const Theme& theme) noexcept {
    return theme.color(ColorRole::SurfaceContainerLow);
}

/// @brief 禁用态边界色（设计 10 §2.3）。
/// @param[in] theme 当前主题。
/// @return 标准方案为 `OutlineVariant`，HC 为 `#A6A6A6`。
inline Color disabledBorder(const Theme& theme) noexcept {
    if (isHighContrast(theme)) {
        return hex(0xA6A6A6);
    }
    return theme.color(ColorRole::OutlineVariant);
}

/// @brief 把显式画刷退化成纯色；无法退化的画刷使用兜底色。
/// @param[in] brush 画刷。
/// @param[in] fallback 兜底颜色。
/// @return 纯色。
inline Color flatOr(const Brush& brush, Color fallback) {
    if (const std::optional<Color> flat = brush.flatColor(); flat.has_value()) {
        return *flat;
    }
    return fallback;
}

/// @brief 构造圆角矩形形状；圆角经宿主合并显式覆盖。
/// @param[in] host 视觉宿主。
/// @param[in] bounds 矩形。
/// @param[in] radius 圆角半径，单位 DIP。
/// @return 矩形形状。
inline Shape roundedRect(VisualHost& host, const Rect& bounds, float radius) {
    return rectShape(bounds, host.resolveVisualCorners(CornerRadii::uniform((std::max)(radius, 0.0f))),
                     host.resolveVisualSmoothing(CornerSmoothing{}));
}

/// @brief 构造按形状梯度取圆角的矩形形状。
/// @param[in] host 视觉宿主。
/// @param[in] theme 当前主题。
/// @param[in] bounds 矩形。
/// @param[in] scale 圆角梯度。
/// @return 矩形形状。
inline Shape roundedRect(VisualHost& host,
                         const Theme& theme,
                         const Rect& bounds,
                         ShapeScale scale) {
    return roundedRect(host, bounds, theme.cornerRadius(scale));
}

/// @brief 构造指定半径的圆角矩形（忽略主题形状梯度）。
/// @param[in] host 视觉宿主。
/// @param[in] theme 当前主题；保留参数以统一调用形式。
/// @param[in] bounds 矩形。
/// @param[in] radius 圆角半径，单位 DIP。
/// @return 矩形形状。
inline Shape roundedRect(VisualHost& host,
                         const Theme& theme,
                         const Rect& bounds,
                         float radius) {
    (void)theme;
    return roundedRect(host, bounds, radius);
}

/// @brief 构造文字样式骨架：字体、行高、字距与前景。
/// @param[in] host 视觉宿主。
/// @param[in] theme 当前主题。
/// @param[in] scale 字号梯度。
/// @param[in] foreground 文字画刷。
/// @return 排版样式；折行等属性由调用方按需补充。
inline TextStyle textStyle(VisualHost& host,
                           const Theme& theme,
                           TypeScale scale,
                           const Brush& foreground) {
    const TypeStyle& token = theme.typography(scale);
    TextStyle style;
    style.font = host.resolveVisualFont(token.font);
    style.lineHeight = token.lineHeight;
    style.letterSpacing = token.letterSpacing;
    style.foreground = foreground;
    return style;
}

/// @brief 四边等宽、单色、圆角沿用形状自身的边框。
/// @param[in] color 边框颜色。
/// @param[in] width 线宽，单位 DIP。
/// @return 边框样式。
inline BorderStyle uniformBorder(Color color, float width = kStroke) {
    BorderStyle border;
    for (const BorderEdge edge :
         {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom, BorderEdge::Left}) {
        border.edge(edge).width = width;
        border.edge(edge).brush = SolidBrush{color};
    }
    return border;
}

/// @brief 交互反馈的颜色组：状态层、水波纹与高对比度替代画法。
struct FeedbackColors {
    Color hover;         ///< 标准方案 hover 状态层的基色。
    Color press;         ///< 标准方案 pressed 状态层的基色。
    Color ripple;        ///< 水波纹基色（内容色）。
    bool solid = false;  ///< 是否为强调/危险实色表面（状态层 alpha 更高）。
    Color hcBorder{};    ///< HC 下 hover 的实线边框色；alpha 为 0 时用 `Primary`。
    Color hcPressFill{}; ///< HC 下 pressed 的实色填充；alpha 为 0 时用 `press` 实色。
    Color hcPressText{}; ///< HC 下 pressed 的建议内容色；alpha 为 0 时保持内容色。
};

/// @brief 中性表面（透明/普通容器）的反馈颜色。
/// @param[in] theme 当前主题。
/// @return 反馈颜色组。
inline FeedbackColors neutralFeedback(const Theme& theme) {
    return FeedbackColors{theme.color(ColorRole::OnSurface),
                          theme.color(ColorRole::OnSurface),
                          theme.color(ColorRole::OnSurface),
                          false,
                          theme.color(ColorRole::Primary),
                          theme.color(ColorRole::OnSurface),
                          theme.color(ColorRole::Surface)};
}

/// @brief 主色实色表面（Primary 容器）的反馈颜色。
/// @param[in] theme 当前主题。
/// @return 反馈颜色组；hover/水波纹使用内容色 `OnPrimary`，pressed 叠加黑色 0.12。
inline FeedbackColors primarySolidFeedback(const Theme& theme) {
    return FeedbackColors{theme.color(ColorRole::OnPrimary),
                          theme.color(ColorRole::Shadow),
                          theme.color(ColorRole::OnPrimary),
                          true,
                          theme.color(ColorRole::OnSurface),
                          theme.color(ColorRole::OnSurface),
                          theme.color(ColorRole::Surface)};
}

/// @brief 错误实色表面（Error 容器）的反馈颜色。
/// @param[in] theme 当前主题。
/// @return 反馈颜色组；hover/pressed 都用 `OnError`。
inline FeedbackColors dangerSolidFeedback(const Theme& theme) {
    return FeedbackColors{theme.color(ColorRole::OnError),
                          theme.color(ColorRole::OnError),
                          theme.color(ColorRole::OnError),
                          true,
                          theme.color(ColorRole::OnSurface),
                          theme.color(ColorRole::OnSurface),
                          theme.color(ColorRole::Surface)};
}

/// @brief 主色低强调（描边、文字、subtle）表面的反馈颜色。
/// @param[in] theme 当前主题。
/// @return 反馈颜色组。
inline FeedbackColors primarySubtleFeedback(const Theme& theme) {
    return FeedbackColors{theme.color(ColorRole::Primary),
                          theme.color(ColorRole::Primary),
                          theme.color(ColorRole::Primary),
                          false,
                          theme.color(ColorRole::Primary),
                          theme.color(ColorRole::OnSurface),
                          theme.color(ColorRole::Surface)};
}

/// @brief 错误色低强调（danger-subtle）表面的反馈颜色。
/// @param[in] theme 当前主题。
/// @return 反馈颜色组。
inline FeedbackColors dangerSubtleFeedback(const Theme& theme) {
    return FeedbackColors{theme.color(ColorRole::Error),
                          theme.color(ColorRole::Error),
                          theme.color(ColorRole::Error),
                          false,
                          theme.color(ColorRole::Error),
                          theme.color(ColorRole::Error),
                          theme.color(ColorRole::OnError)};
}

/// @brief 选中容器（PrimaryContainer）的反馈颜色。
/// @param[in] theme 当前主题。
/// @return 反馈颜色组；状态层为中性 OnSurface，水波纹为 OnPrimaryContainer。
inline FeedbackColors selectedFeedback(const Theme& theme) {
    return FeedbackColors{theme.color(ColorRole::OnSurface),
                          theme.color(ColorRole::OnSurface),
                          theme.color(ColorRole::OnPrimaryContainer),
                          false,
                          theme.color(ColorRole::OnSurface),
                          theme.color(ColorRole::OnSurface),
                          theme.color(ColorRole::Surface)};
}

/// @brief 高对比度按下时内容是否应切到反相色。
/// @param[in] theme 当前主题。
/// @param[in] pressed 是否处于 pressed 状态。
/// @param[in] colors 反馈颜色组。
/// @param[in] normal 标准内容色。
/// @return 实际内容色。
inline Color stateContentColor(const Theme& theme,
                               bool pressed,
                               const FeedbackColors& colors,
                               Color normal) noexcept {
    if (isHighContrast(theme) && pressed && colors.hcPressText.a > 0.0f) {
        return colors.hcPressText;
    }
    return normal;
}

/// @brief 按高度层级取阴影，深色方案提高 alpha，HC 关闭阴影（设计 10 §2.4）。
/// @param[in] theme 当前主题。
/// @param[in] level 高度层级。
/// @return 阴影样式；HC 为空样式。
inline ShadowStyle elevatedShadow(const Theme& theme, ElevationLevel level) {
    if (isHighContrast(theme)) {
        return ShadowStyle{};
    }
    ShadowStyle shadow = theme.elevation(level).toShadow();
    if (isDark(theme) && shadow.color.a > 0.0f) {
        shadow.color.a = (std::min)(shadow.color.a * 1.4f, 0.35f);
    }
    return shadow;
}

/// @brief 浮层阴影向四周扩散的最大距离，用于视觉留白。
/// @param[in] theme 当前主题。
/// @param[in] level 高度层级。
/// @return 留白，单位 DIP。
inline float shadowBleed(const Theme& theme, ElevationLevel level) {
    // 留白与阴影开关无关：HC 关闭阴影后仍保留同一圈留白，布局与命中才不随主题跳变。
    const ShadowStyle shadow = theme.elevation(level).toShadow();
    return (std::max)(shadow.blurRadius, 0.0f) + std::abs(shadow.offset.y);
}

/// @brief 16 DIP 参考盒子里的对勾路径。
/// @param[in] origin 盒子左上角。
/// @param[in] size 盒子边长，单位 DIP。
/// @return 未闭合的对勾路径。
inline PathShape checkMarkPath(Point origin, float size) {
    const float scale = size / 16.0f;
    const auto at = [origin, scale](float x, float y) {
        return Point{origin.x + x * scale, origin.y + y * scale};
    };
    return PathShape{.figures = {PathFigure{
                         .startPoint = at(2.5f, 8.5f),
                         .segments = {LineSegment{at(6.5f, 12.5f)},
                                      LineSegment{at(13.5f, 4.5f)}},
                         .isClosed = false,
                     }}};
}

/// @brief 箭头的朝向。
enum class ChevronDirection : std::uint8_t {
    Down,  ///< 向下。
    Up,    ///< 向上。
    Right, ///< 向右。
    Left   ///< 向左。
};

/// @brief 一个 12 DIP 参考盒里的折线箭头路径。
/// @param[in] center 箭头中心。
/// @param[in] size 箭头盒边长，单位 DIP。
/// @param[in] direction 朝向。
/// @return 未闭合路径，交给 `PaintContext::drawShape()` 描边。
inline PathShape chevronPath(Point center, float size, ChevronDirection direction) {
    const float half = size * 0.5f;
    Point a{};
    Point b{};
    Point c{};
    switch (direction) {
    case ChevronDirection::Down:
        a = Point{center.x - half, center.y - half * 0.5f};
        b = Point{center.x, center.y + half * 0.5f};
        c = Point{center.x + half, center.y - half * 0.5f};
        break;
    case ChevronDirection::Up:
        a = Point{center.x - half, center.y + half * 0.5f};
        b = Point{center.x, center.y - half * 0.5f};
        c = Point{center.x + half, center.y + half * 0.5f};
        break;
    case ChevronDirection::Right:
        a = Point{center.x - half * 0.5f, center.y - half};
        b = Point{center.x + half * 0.5f, center.y};
        c = Point{center.x - half * 0.5f, center.y + half};
        break;
    case ChevronDirection::Left:
        a = Point{center.x + half * 0.5f, center.y - half};
        b = Point{center.x - half * 0.5f, center.y};
        c = Point{center.x + half * 0.5f, center.y + half};
        break;
    }
    return PathShape{.figures = {PathFigure{
                         .startPoint = a,
                         .segments = {LineSegment{b}, LineSegment{c}},
                         .isClosed = false,
                     }}};
}

/// @brief 在 `box` 内居中绘制一个折线箭头。
/// @param[in,out] context 绘制上下文。
/// @param[in] box 箭头所在区域。
/// @param[in] size 箭头盒边长，单位 DIP。
/// @param[in] direction 朝向。
/// @param[in] color 描边颜色。
/// @param[in] width 线宽，单位 DIP。
inline void drawChevron(PaintContext& context,
                        const Rect& box,
                        float size,
                        ChevronDirection direction,
                        Color color,
                        float width = 1.5f) {
    StrokeStyle stroke;
    stroke.width = width;
    stroke.cap = LineCap::Round;
    stroke.join = LineJoin::Round;
    stroke.brush = SolidBrush{color};
    context.drawShape(
        chevronPath(Point{box.x + box.width * 0.5f, box.y + box.height * 0.5f}, size, direction),
        Brush::none(), stroke);
}

/// @brief 构造浮层阴影：按层级取阴影并压到容器下面。
/// @param[in,out] context 绘制上下文。
/// @param[in] host 视觉宿主。
/// @param[in] theme 当前主题。
/// @param[in] surface 容器轮廓。
/// @param[in] level 高度层级。
inline void paintElevatedShadow(PaintContext& context,
                                VisualHost& host,
                                const Theme& theme,
                                const Shape& surface,
                                ElevationLevel level) {
    const ShadowStyle shadow = host.resolveVisualShadow(elevatedShadow(theme, level));
    if (!shadow.isEmpty()) {
        context.drawShadow(surface, shadow);
    }
}

} // namespace jewel::style::everyday::detail

namespace jewel::style::everyday {

using detail::flatOr;

} // namespace jewel::style::everyday
