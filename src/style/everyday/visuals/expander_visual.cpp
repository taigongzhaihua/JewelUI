#include <jewel/style/control_visual.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/path_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>

#include "common.hpp"
#include "feedback.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 展开器（设计 10 §6.2）：标题最小高 36、箭头 14、间距 8；hover/pressed 为
// 中性状态层；展开时箭头从朝下旋转到朝上（180°，120ms）；容器圆角 8、卡片表面 + 弱边框。
constexpr float kHeaderMinHeight = 36.0f;
constexpr float kHorizontalPadding = 12.0f;
constexpr float kChevronSize = 14.0f;
constexpr float kChevronGap = 8.0f;
constexpr float kMinWidth = 120.0f;
constexpr float kContentPadding = 12.0f;
constexpr float kRadius = 8.0f;

Rect headerRectOf(const ExpanderView& view) {
    const Rect& bounds = view.bounds;
    const float extent = view.headerExtent > 0.0f ? view.headerExtent : kHeaderMinHeight;
    const float height = (std::min)(extent, (std::max)(bounds.height, 0.0f));
    if (view.expandsUp) {
        return Rect{bounds.x, bounds.bottom() - height, bounds.width, height};
    }
    return Rect{bounds.x, bounds.y, bounds.width, height};
}

class EverydayExpanderVisual final : public ExpanderVisual {
public:
    explicit EverydayExpanderVisual(VisualHost& host) : host_(host), feedback_(host) {}

    Size measureHeader(const ExpanderView& view, Size available) override;
    Thickness contentPadding(const ExpanderView& view) const override;
    Shape surface(const ExpanderView& view) const override;
    void stateChanged(const ExpanderView& view) override;
    void pressed(const ExpanderView& view, Point position) override;
    void released(const ExpanderView& view) override;
    void paint(PaintContext& context, const ExpanderView& view) override;

private:
    Color titleColor(const ExpanderView& view) const;
    TextLayout titleLayout(const ExpanderView& view, float width) const;

    VisualHost& host_;
    detail::InteractionFeedback feedback_;
};

Color EverydayExpanderVisual::titleColor(const ExpanderView& view) const {
    if (!view.enabled) {
        return detail::disabledText(view.theme);
    }
    return detail::flatOr(host_.resolveVisualForeground(view.theme.brush(ColorRole::OnSurface)),
                          view.theme.color(ColorRole::OnSurface));
}

TextLayout EverydayExpanderVisual::titleLayout(const ExpanderView& view, float width) const {
    TextStyle style = detail::textStyle(host_, view.theme, TypeScale::TitleSmall,
                                        SolidBrush{titleColor(view)});
    style.wrapping = TextWrapping::NoWrap;
    style.maxLines = 1;
    style.trimming = TextTrimming::CharacterEllipsis;
    return TextLayout::create(view.header, style, width, view.dpiScale);
}

Size EverydayExpanderVisual::measureHeader(const ExpanderView& view, Size available) {
    const float titleWidth = view.header.empty() ? 0.0f : titleLayout(view, 0.0f).width();
    const float trailing = kChevronSize + (titleWidth > 0.0f ? kChevronGap : 0.0f);
    const float natural =
        (std::max)(kMinWidth, 2.0f * kHorizontalPadding + titleWidth + trailing);
    const float width = std::isfinite(available.width)
                            ? (std::min)(natural, (std::max)(available.width, 0.0f))
                            : natural;
    return Size{(std::max)(width, 0.0f), kHeaderMinHeight};
}

Thickness EverydayExpanderVisual::contentPadding(const ExpanderView& view) const {
    (void)view;
    return Thickness::all(kContentPadding);
}

Shape EverydayExpanderVisual::surface(const ExpanderView& view) const {
    return detail::roundedRect(host_, view.theme, view.bounds, kRadius);
}

void EverydayExpanderVisual::stateChanged(const ExpanderView& view) {
    feedback_.stateChanged(view.theme, view.enabled, view.hovered, view.pressed, view.focused);
}

void EverydayExpanderVisual::pressed(const ExpanderView& view, Point position) {
    feedback_.pressed(view.theme, position);
}

void EverydayExpanderVisual::released(const ExpanderView& view) {
    feedback_.released(view.theme);
}

void EverydayExpanderVisual::paint(PaintContext& context, const ExpanderView& view) {
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Theme& theme = view.theme;
    const Shape container = surface(view);
    if (!view.enabled) {
        const Brush fill = host_.resolveVisualBackground(SolidBrush{detail::disabledBackground(theme)});
        if (!fill.isNone()) {
            context.drawShape(container, fill);
        }
    } else {
        detail::paintSurface(context, host_, theme, container, ColorRole::SurfaceContainerLowest);
    }
    const Color borderColor = detail::isHighContrast(theme) ? theme.color(ColorRole::Outline)
                                                             : theme.color(ColorRole::OutlineVariant);
    BorderStyle border = detail::uniformBorder(borderColor, detail::kStroke);
    if (const BorderStyle resolved = host_.resolveVisualBorder(border); !resolved.isEmpty()) {
        context.drawBorder(container, resolved);
    }
    const Rect header = headerRectOf(view);
    if (header.height > 0.0f) {
        const Shape headerShape = detail::roundedRect(host_, header, kRadius);
        if (view.enabled) {
            feedback_.paintStateLayers(context, theme, headerShape, detail::neutralFeedback(theme));
        }
        const float titleWidth = (std::max)(header.width - 2.0f * kHorizontalPadding - kChevronSize -
                                                kChevronGap,
                                            0.0f);
        if (titleWidth > 0.0f && !view.header.empty()) {
            const TextLayout title = titleLayout(view, titleWidth);
            context.drawText(title,
                             Point{header.x + kHorizontalPadding,
                                   header.y + (header.height - title.height()) * 0.5f},
                             SolidBrush{titleColor(view)});
        }
        const Rect chevronBox{header.right() - kHorizontalPadding - kChevronSize,
                              header.y + (header.height - kChevronSize) * 0.5f, kChevronSize,
                              kChevronSize};
        // 基准箭头朝下：向下展开时收起朝下、展开朝上；向上展开时相反。
        const float progress = std::clamp(view.reveal, 0.0f, 1.0f);
        const float angle =
            3.14159265358979323846f * (view.expandsUp ? 1.0f - progress : progress);
        const float cx = chevronBox.x + chevronBox.width * 0.5f;
        const float cy = chevronBox.y + chevronBox.height * 0.5f;
        const float half = kChevronSize * 0.5f;
        const auto rotate = [cx, cy, angle](float dx, float dy) {
            const float c = std::cos(angle);
            const float s = std::sin(angle);
            return Point{cx + dx * c - dy * s, cy + dx * s + dy * c};
        };
        const PathShape chevron{.figures = {PathFigure{
                                     .startPoint = rotate(-half * 0.5f, -half * 0.25f),
                                     .segments = {LineSegment{rotate(0.0f, half * 0.4f)},
                                                  LineSegment{rotate(half * 0.5f, -half * 0.25f)}},
                                     .isClosed = false,
                                 }}};
        StrokeStyle stroke;
        stroke.width = 1.5f;
        stroke.cap = LineCap::Round;
        stroke.join = LineJoin::Round;
        Color chevronTint = titleColor(view);
        if (view.enabled && !detail::isHighContrast(theme)) {
            chevronTint = detail::mixColor(chevronTint, theme.color(ColorRole::Primary),
                                           std::clamp(progress, 0.0f, 1.0f) * 0.75f);
        }
        stroke.brush = SolidBrush{chevronTint};
        context.drawShape(chevron, Brush::none(), stroke);
        if (view.enabled) {
            feedback_.paintFocus(context, theme, headerShape);
        }
    }
    if (view.hasContent && view.reveal > 0.5f && header.height < bounds.height) {
        const float lineY = header.bottom() - detail::kStroke;
        const Color line = theme.color(ColorRole::OutlineVariant);
        context.drawShape(rectShape(Rect{bounds.x + detail::kStroke, lineY,
                                         (std::max)(bounds.width - 2.0f * detail::kStroke, 0.0f),
                                         detail::kStroke},
                                    CornerRadii{}, CornerSmoothing{}),
                          SolidBrush{line});
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<ExpanderVisual> createExpanderVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayExpanderVisual>(host);
}

} // namespace jewel::style
