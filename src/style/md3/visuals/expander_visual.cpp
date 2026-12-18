#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/path_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <cmath>

#include "interaction_feedback.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 展开器：56 DIP 标题行、两侧 16 DIP 留白、尾部 24 DIP 箭头；内容区四边 16 DIP。
// 容器是 SurfaceContainerLow + 1 DIP OutlineVariant 描边的 medium 圆角卡片。
constexpr float kHeaderHeight = 56.0f;
constexpr float kHeaderPadding = 16.0f;
constexpr float kChevronSize = 24.0f;
constexpr float kChevronGap = 12.0f;
constexpr float kMinWidth = 120.0f;
constexpr float kContentPadding = 16.0f;
constexpr float kOutlineWidth = 1.0f;
constexpr float kFocusRingOffset = 3.5f;
constexpr float kDisabledContainerAlpha = 0.04f;
constexpr float kDisabledOutlineAlpha = 0.12f;
constexpr float kDisabledContentAlpha = 0.38f;
constexpr float kChevronHalfWidth = 6.0f;
constexpr float kChevronHalfHeight = 3.0f;
constexpr float kChevronStroke = 2.0f;
constexpr float kPi = 3.14159265358979323846f;

Point rotated(Point point, Point centre, float radians) noexcept {
    const float dx = point.x - centre.x;
    const float dy = point.y - centre.y;
    const float cosine = std::cos(radians);
    const float sine = std::sin(radians);
    return Point{centre.x + dx * cosine - dy * sine, centre.y + dx * sine + dy * cosine};
}

PathShape chevronPath(Point centre, float radians) {
    const Point left =
        rotated(Point{centre.x - kChevronHalfWidth, centre.y - kChevronHalfHeight}, centre,
                radians);
    const Point tip = rotated(Point{centre.x, centre.y + kChevronHalfHeight}, centre, radians);
    const Point right =
        rotated(Point{centre.x + kChevronHalfWidth, centre.y - kChevronHalfHeight}, centre,
                radians);
    PathFigure figure;
    figure.startPoint = left;
    figure.segments = {LineSegment{.point = tip}, LineSegment{.point = right}};
    PathShape shape;
    shape.figures = {figure};
    return shape;
}

Rect headerRectOf(const ExpanderView& view) {
    const Rect& bounds = view.bounds;
    const float extent = view.headerExtent > 0.0f ? view.headerExtent : kHeaderHeight;
    const float height = (std::min)(extent, (std::max)(bounds.height, 0.0f));
    if (view.expandsUp) {
        return Rect{bounds.x, bounds.bottom() - height, bounds.width, height};
    }
    return Rect{bounds.x, bounds.y, bounds.width, height};
}

class Md3ExpanderVisual final : public ExpanderVisual {
public:
    explicit Md3ExpanderVisual(VisualHost& host) : host_(host), feedback_(host) {}

    Size measureHeader(const ExpanderView& view, Size available) override;
    Thickness contentPadding(const ExpanderView& view) const override;
    Shape surface(const ExpanderView& view) const override;
    void stateChanged(const ExpanderView& view) override;
    void pressed(const ExpanderView& view, Point position) override;
    void released(const ExpanderView& view) override;
    void paint(PaintContext& context, const ExpanderView& view) override;

private:
    Shape headerShape(const ExpanderView& view, const Rect& header) const;
    TextLayout titleLayout(const ExpanderView& view, float width) const;
    Brush titleBrush(const ExpanderView& view) const;

    VisualHost& host_;
    InteractionFeedback feedback_;
};

Brush Md3ExpanderVisual::titleBrush(const ExpanderView& view) const {
    if (view.enabled) {
        return host_.resolveVisualForeground(view.theme.brush(ColorRole::OnSurface));
    }
    return SolidBrush{
        view.theme.color(ColorRole::OnSurface).withAlpha(kDisabledContentAlpha)};
}

TextLayout Md3ExpanderVisual::titleLayout(const ExpanderView& view, float width) const {
    const TypeStyle& type = view.theme.typography(TypeScale::TitleMedium);
    TextStyle style;
    style.font = host_.resolveVisualFont(type.font);
    style.lineHeight = type.lineHeight;
    style.letterSpacing = type.letterSpacing;
    style.wrapping = TextWrapping::NoWrap;
    style.maxLines = 1;
    style.trimming = TextTrimming::CharacterEllipsis;
    style.foreground = titleBrush(view);
    return TextLayout::create(view.header, style, width, view.dpiScale);
}

Size Md3ExpanderVisual::measureHeader(const ExpanderView& view, Size available) {
    const float titleWidth = view.header.empty() ? 0.0f : titleLayout(view, 0.0f).width();
    const float trailing = titleWidth > 0.0f ? kChevronGap + kChevronSize : kChevronSize;
    const float natural = (std::max)(kMinWidth, 2.0f * kHeaderPadding + titleWidth + trailing);
    const float width = std::isfinite(available.width)
                            ? (std::min)(natural, (std::max)(available.width, 0.0f))
                            : natural;
    return Size{(std::max)(width, 0.0f), kHeaderHeight};
}

Thickness Md3ExpanderVisual::contentPadding(const ExpanderView& view) const {
    (void)view;
    return Thickness::all(kContentPadding);
}

Shape Md3ExpanderVisual::surface(const ExpanderView& view) const {
    const float radius = view.theme.cornerRadius(ShapeScale::Medium);
    return rectShape(view.bounds, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Shape Md3ExpanderVisual::headerShape(const ExpanderView& view, const Rect& header) const {
    const float radius = view.theme.cornerRadius(ShapeScale::Medium);
    CornerRadii corners = CornerRadii::uniform(radius);
    if (view.hasContent && view.reveal > 0.0f) {
        if (view.expandsUp) {
            corners.topLeft = 0.0f;
            corners.topRight = 0.0f;
        } else {
            corners.bottomLeft = 0.0f;
            corners.bottomRight = 0.0f;
        }
    }
    return rectShape(header, host_.resolveVisualCorners(corners),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

void Md3ExpanderVisual::stateChanged(const ExpanderView& view) {
    feedback_.stateChanged(view.theme, view.enabled && view.hovered,
                           view.enabled && view.pressed, view.enabled && view.focused);
}

void Md3ExpanderVisual::pressed(const ExpanderView& view, Point position) {
    (void)view;
    feedback_.pressed(position);
}

void Md3ExpanderVisual::released(const ExpanderView& view) { (void)view; feedback_.released(); }

void Md3ExpanderVisual::paint(PaintContext& context, const ExpanderView& view) {
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Theme& theme = view.theme;
    const Shape container = surface(view);
    const Brush fill =
        view.enabled
            ? host_.resolveVisualBackground(theme.brush(ColorRole::SurfaceContainerLow))
            : SolidBrush{theme.color(ColorRole::OnSurface).withAlpha(kDisabledContainerAlpha)};
    if (!fill.isNone()) {
        context.drawShape(container, fill);
    }

    BorderStyle outline;
    const Color borderColor =
        view.enabled ? theme.color(ColorRole::OutlineVariant)
                     : theme.color(ColorRole::OnSurface).withAlpha(kDisabledOutlineAlpha);
    for (const BorderEdge edge : {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom,
                                  BorderEdge::Left}) {
        outline.edge(edge).width = kOutlineWidth;
        outline.edge(edge).brush = SolidBrush{borderColor};
    }
    if (const BorderStyle border = host_.resolveVisualBorder(outline); !border.isEmpty()) {
        context.drawBorder(container, border);
    }

    const Rect header = headerRectOf(view);
    const Shape headerSurface = headerShape(view, header);
    if (view.enabled) {
        const Color tint = theme.color(ColorRole::OnSurface);
        feedback_.paintStateLayers(context, headerSurface, tint);
        feedback_.paintRipple(context, headerSurface, header, tint);
    }

    if (view.hasContent && view.reveal > 0.0f) {
        const float alpha = std::clamp(view.reveal, 0.0f, 1.0f);
        const float y = view.expandsUp ? header.y - kOutlineWidth : header.bottom();
        if (bounds.width > 2.0f) {
            context.drawShape(
                rectShape(Rect{bounds.x + 1.0f, y, bounds.width - 2.0f, kOutlineWidth}),
                SolidBrush{theme.color(ColorRole::OutlineVariant).withAlpha(alpha)});
        }
    }

    const float titleWidth =
        (std::max)(header.width - 2.0f * kHeaderPadding - kChevronSize - kChevronGap, 0.0f);
    if (!view.header.empty() && titleWidth > 0.0f && header.height > 0.0f) {
        const TextLayout title = titleLayout(view, titleWidth);
        const Rect titleBox{header.x + kHeaderPadding, header.y, titleWidth, header.height};
        const float originY = titleBox.y + (titleBox.height - title.height()) * 0.5f;
        context.pushClip(rectShape(titleBox));
        context.drawText(title, Point{titleBox.x, originY});
        context.popClip();
    }

    if (header.height > 0.0f && header.width > 0.0f) {
        const Point centre{header.right() - kHeaderPadding - kChevronSize * 0.5f,
                           header.y + header.height * 0.5f};
        const float reveal = std::clamp(view.reveal, 0.0f, 1.0f);
        const float angle = view.expandsUp ? kPi * (1.0f - reveal) : kPi * reveal;
        StrokeStyle stroke;
        stroke.width = kChevronStroke;
        stroke.cap = LineCap::Round;
        stroke.join = LineJoin::Round;
        stroke.brush = SolidBrush{
            view.enabled ? theme.color(ColorRole::OnSurfaceVariant)
                         : theme.color(ColorRole::OnSurface).withAlpha(kDisabledContentAlpha)};
        context.drawShape(chevronPath(centre, angle), Brush::none(), stroke);
    }

    if (view.enabled && view.focused) {
        feedback_.paintFocus(context, theme, container, kFocusRingOffset);
    }
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<ExpanderVisual> createExpanderVisual(VisualHost& host) {
    return std::make_unique<md3::Md3ExpanderVisual>(host);
}

} // namespace jewel::style
