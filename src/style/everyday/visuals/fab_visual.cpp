#include <jewel/style/control_visual.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <optional>
#include <string_view>

#include "common.hpp"
#include "feedback.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday FAB（设计 10 §4.2）：图标型 44×44、图标 20、圆角 10（Large）、轻阴影；
// `primary`（空）用强调色，`normal` 用表面及边框；hover/pressed 采用 Button 状态层。
constexpr float kSide = 44.0f;
constexpr float kSmallSide = 32.0f;
constexpr float kLargeSide = 56.0f;
constexpr float kExtendedHeight = 44.0f;
constexpr float kExtendedMinWidth = 64.0f;
constexpr float kIconSize = 20.0f;
constexpr float kSmallIcon = 16.0f;
constexpr float kLargeIcon = 24.0f;
constexpr float kHorizontalPadding = 12.0f;
constexpr float kRadius = 10.0f;

bool isExtended(const FabView& view) noexcept {
    return view.size == FabSize::Extended || !view.label.empty();
}

float iconSizeOf(const FabView& view) noexcept {
    if (isExtended(view)) {
        return kIconSize;
    }
    switch (view.size) {
    case FabSize::Small:
        return kSmallIcon;
    case FabSize::Large:
        return kLargeIcon;
    case FabSize::Regular:
    case FabSize::Extended:
        return kIconSize;
    }
    return kIconSize;
}

float sideOf(const FabView& view) noexcept {
    if (isExtended(view)) {
        return kExtendedHeight;
    }
    switch (view.size) {
    case FabSize::Small:
        return kSmallSide;
    case FabSize::Large:
        return kLargeSide;
    case FabSize::Regular:
    case FabSize::Extended:
        return kSide;
    }
    return kSide;
}

class EverydayFabVisual final : public FabVisual {
public:
    explicit EverydayFabVisual(VisualHost& host) : host_(host), feedback_(host) {}

    Size measure(const FabView& view,
                 Size available,
                 std::optional<Size> content) override;
    Rect iconBounds(const FabView& view) const override;
    Shape surface(const FabView& view) const override;
    void stateChanged(const FabView& view) override;
    void pressed(const FabView& view, Point position) override;
    void released(const FabView& view) override;
    Color contentColor(const FabView& view) const override;
    void paint(PaintContext& context, const FabView& view) override;

private:
    bool isNormal(const FabView& view) const noexcept {
        return view.variant == "normal";
    }
    ColorRole containerRole(const FabView& view) const noexcept;
    ColorRole contentRole(const FabView& view) const noexcept;
    detail::FeedbackColors feedbackFor(const FabView& view) const;
    Brush foregroundBrush(const FabView& view) const;

    VisualHost& host_;
    detail::InteractionFeedback feedback_;
};

ColorRole EverydayFabVisual::containerRole(const FabView& view) const noexcept {
    if (isNormal(view)) {
        return view.theme.mode() == ThemeMode::Dark ? ColorRole::SurfaceBright
                                                    : ColorRole::SurfaceContainerLowest;
    }
    return ColorRole::Primary;
}

ColorRole EverydayFabVisual::contentRole(const FabView& view) const noexcept {
    return isNormal(view) ? ColorRole::OnSurface : ColorRole::OnPrimary;
}

detail::FeedbackColors EverydayFabVisual::feedbackFor(const FabView& view) const {
    return isNormal(view) ? detail::neutralFeedback(view.theme)
                          : detail::primarySolidFeedback(view.theme);
}

Brush EverydayFabVisual::foregroundBrush(const FabView& view) const {
    if (!view.enabled) {
        return SolidBrush{detail::disabledText(view.theme)};
    }
    const Brush normal = host_.resolveVisualForeground(view.theme.brush(contentRole(view)));
    if (detail::isHighContrast(view.theme) && view.pressed) {
        const detail::FeedbackColors colors = feedbackFor(view);
        const Color color = detail::stateContentColor(
            view.theme, true, colors, detail::flatOr(normal, view.theme.color(contentRole(view))));
        return SolidBrush{color};
    }
    return normal;
}

Size EverydayFabVisual::measure(const FabView& view,
                                Size available,
                                std::optional<Size> content) {
    (void)available;
    if (isExtended(view)) {
        const TextStyle style = detail::textStyle(
            host_, view.theme, TypeScale::LabelLarge, foregroundBrush(view));
        TextStyle noWrap = style;
        noWrap.wrapping = TextWrapping::NoWrap;
        const TextLayout label = TextLayout::create(view.label, noWrap, 0.0f, view.dpiScale);
        const float icon = view.hasIcon ? kIconSize + 8.0f : 0.0f;
        return Size{(std::max)(label.width() + icon + 2.0f * kHorizontalPadding,
                               kExtendedMinWidth),
                    (std::max)(kExtendedHeight, label.height() + 12.0f)};
    }
    const float side = sideOf(view);
    if (content.has_value()) {
        return Size{(std::max)(side, content->width + 12.0f),
                    (std::max)(side, content->height + 12.0f)};
    }
    return Size{side, side};
}

Rect EverydayFabVisual::iconBounds(const FabView& view) const {
    if (!view.hasIcon) {
        return Rect{};
    }
    const float size = iconSizeOf(view);
    if (isExtended(view)) {
        return Rect{view.bounds.x + kHorizontalPadding,
                    view.bounds.y + (view.bounds.height - size) * 0.5f, size, size};
    }
    return Rect{view.bounds.x + (view.bounds.width - size) * 0.5f,
                view.bounds.y + (view.bounds.height - size) * 0.5f, size, size};
}

Shape EverydayFabVisual::surface(const FabView& view) const {
    return detail::roundedRect(host_, view.theme, view.bounds, kRadius);
}

void EverydayFabVisual::stateChanged(const FabView& view) {
    feedback_.stateChanged(view.theme, view.enabled, view.hovered, view.pressed, view.focused);
}

void EverydayFabVisual::pressed(const FabView& view, Point position) {
    feedback_.pressed(view.theme, position);
}

void EverydayFabVisual::released(const FabView& view) {
    feedback_.released(view.theme);
}

Color EverydayFabVisual::contentColor(const FabView& view) const {
    return detail::flatOr(foregroundBrush(view),
                          view.enabled ? view.theme.color(contentRole(view))
                                       : detail::disabledText(view.theme));
}

void EverydayFabVisual::paint(PaintContext& context, const FabView& view) {
    const Shape bounds = surface(view);
    const bool normal = isNormal(view);
    if (view.enabled) {
        detail::paintElevatedShadow(context, host_, view.theme, bounds, ElevationLevel::Level1);
    }
    if (!view.enabled) {
        const Brush disabled = host_.resolveVisualBackground(
            SolidBrush{detail::disabledBackground(view.theme)});
        if (!disabled.isNone()) {
            context.drawShape(bounds, disabled);
        }
    } else if (normal) {
        detail::paintSurface(context, host_, view.theme, bounds, containerRole(view));
    } else {
        detail::paintAccent(context, host_, view.theme, bounds, false);
    }
    const detail::FeedbackColors colors = feedbackFor(view);
    if (view.enabled) {
        feedback_.paintStateLayers(context, view.theme, bounds, colors);
        feedback_.paintRipple(context, view.theme, bounds, view.bounds, colors);
    }
    if (normal) {
        const Color borderColor = detail::isHighContrast(view.theme)
                                      ? view.theme.color(ColorRole::Outline)
                                      : (view.enabled ? view.theme.color(ColorRole::Outline)
                                                      : detail::disabledBorder(view.theme));
        BorderStyle border = detail::uniformBorder(borderColor, detail::kStroke);
        if (const BorderStyle resolved = host_.resolveVisualBorder(border); !resolved.isEmpty()) {
            context.drawBorder(bounds, resolved);
        }
    }
    if (view.enabled) {
        feedback_.paintFocus(context, view.theme, bounds);
    }
    if (isExtended(view) && !view.label.empty()) {
        const Color tint = contentColor(view);
        const Rect icon = iconBounds(view);
        const float textX = view.hasIcon ? icon.right() + 8.0f : view.bounds.x + kHorizontalPadding;
        const float textWidth =
            (std::max)(view.bounds.right() - kHorizontalPadding - textX, 0.0f);
        TextStyle style = detail::textStyle(host_, view.theme, TypeScale::LabelLarge,
                                            SolidBrush{tint});
        style.wrapping = TextWrapping::NoWrap;
        const TextLayout label = TextLayout::create(view.label, style, textWidth, view.dpiScale);
        context.drawText(label,
                         Point{textX, view.bounds.y + (view.bounds.height - label.height()) * 0.5f},
                         SolidBrush{tint});
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<FabVisual> createFabVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayFabVisual>(host);
}

} // namespace jewel::style
