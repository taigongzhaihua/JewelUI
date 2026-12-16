#include <jewel/style/control_visual.hpp>

#include <jewel/animation/animated_value.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>

#include "interaction_feedback.hpp"

namespace jewel::style::md3 {
namespace {

constexpr float kHeight = 48.0f;
constexpr float kMinWidth = 90.0f;
constexpr float kHorizontalPadding = 16.0f;
constexpr float kIndicatorHeight = 3.0f;
constexpr float kDisabledAlpha = 0.38f;
constexpr float kCornerRadius = 8.0f;

} // namespace

class Md3TabItemVisual final : public TabItemVisual {
public:
    explicit Md3TabItemVisual(VisualHost& host) : host_(host), feedback_(host) {}

    Size measure(const TabItemView& view, Size available) override;
    void stateChanged(const TabItemView& view) override;
    void pressed(const TabItemView& view, Point position) override;
    void released() override;
    void paint(PaintContext& context, const TabItemView& view) override;

private:
    Shape surfaceShape(const TabItemView& view) const;
    Color labelColor(const TabItemView& view) const;
    TextLayout labelLayout(const TabItemView& view, float width) const;

    VisualHost& host_;
    InteractionFeedback feedback_;
};

Color Md3TabItemVisual::labelColor(const TabItemView& view) const {
    if (!view.enabled) {
        return view.theme.color(ColorRole::OnSurface).withAlpha(kDisabledAlpha);
    }
    return view.theme
        .color(view.selected ? ColorRole::Primary : ColorRole::OnSurfaceVariant);
}

Shape Md3TabItemVisual::surfaceShape(const TabItemView& view) const {
    CornerRadii corners;
    corners.topLeft = kCornerRadius;
    corners.topRight = kCornerRadius;
    return rectShape(view.bounds, host_.resolveVisualCorners(corners),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

TextLayout Md3TabItemVisual::labelLayout(const TabItemView& view, float width) const {
    const TypeStyle& token = view.theme.typography(TypeScale::LabelLarge);
    TextStyle style;
    style.font = host_.resolveVisualFont(token.font);
    style.lineHeight = token.lineHeight;
    style.letterSpacing = token.letterSpacing;
    style.wrapping = TextWrapping::NoWrap;
    return TextLayout::create(view.header, style, width, view.dpiScale);
}

Size Md3TabItemVisual::measure(const TabItemView& view, Size available) {
    const TextLayout natural = labelLayout(view, 0.0f);
    const float desiredWidth =
        (std::max)(natural.width() + 2.0f * kHorizontalPadding, kMinWidth);
    const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
    const float width = bounded > 0.0f ? (std::min)(desiredWidth, bounded) : desiredWidth;
    const float height = (std::max)(kHeight, natural.height() + 16.0f);
    return Size{width, height};
}

void Md3TabItemVisual::stateChanged(const TabItemView& view) {
    feedback_.stateChanged(view.theme, view.hovered, view.pressed, view.focused);
}

void Md3TabItemVisual::pressed(const TabItemView& view, Point position) {
    (void)view;
    feedback_.pressed(position);
}

void Md3TabItemVisual::released() { feedback_.released(); }

void Md3TabItemVisual::paint(PaintContext& context, const TabItemView& view) {
    const Shape surface = surfaceShape(view);
    const Color tint = labelColor(view);
    feedback_.paintStateLayers(context, surface, tint);
    feedback_.paintRipple(context, surface, view.bounds, tint);

    if (view.selected) {
        const float indicatorHeight = (std::min)(kIndicatorHeight, view.bounds.height);
        const Rect indicator{view.bounds.x,
                             view.bounds.y + view.bounds.height - indicatorHeight,
                             view.bounds.width, indicatorHeight};
        context.drawShape(
            rectShape(indicator, host_.resolveVisualCorners(CornerRadii::uniform(1.5f)),
                      host_.resolveVisualSmoothing(CornerSmoothing{})),
            SolidBrush{view.enabled ? view.theme.color(ColorRole::Primary)
                                    : view.theme.color(ColorRole::OnSurface).withAlpha(0.38f)});
    }

    if (!view.header.empty()) {
        const float innerWidth =
            (std::max)(view.bounds.width - 2.0f * kHorizontalPadding, 0.0f);
        const TextLayout label = labelLayout(view, innerWidth);
        const TextLayout natural = labelLayout(view, 0.0f);
        const float inkWidth = (std::min)(natural.width(), innerWidth);
        const Point origin{view.bounds.x + (view.bounds.width - inkWidth) * 0.5f,
                           view.bounds.y +
                               (std::max)((view.bounds.height - label.height()) * 0.5f, 0.0f)};
        context.drawText(label, origin, SolidBrush{tint});
    }

    const Rect focusRect{view.bounds.x + 4.0f, view.bounds.y + 6.0f,
                         (std::max)(view.bounds.width - 8.0f, 0.0f),
                         (std::max)(view.bounds.height - 12.0f, 0.0f)};
    const Shape focusShape =
        rectShape(focusRect, host_.resolveVisualCorners(CornerRadii::uniform(kCornerRadius)),
                  host_.resolveVisualSmoothing(CornerSmoothing{}));
    feedback_.paintFocus(context, view.theme, focusShape, 0.0f);
}

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<TabItemVisual> createTabItemVisual(VisualHost& host) {
    return std::make_unique<md3::Md3TabItemVisual>(host);
}

} // namespace jewel::style
