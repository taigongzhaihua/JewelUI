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

// Everyday 按钮（设计 10 §4.1）：高 32、最小宽 64、水平/垂直内距 12/6、圆角 6、
// 边框 1；内容较高时随内容增长。
constexpr float kHorizontalPadding = 12.0f;
constexpr float kVerticalPadding = 6.0f;
constexpr float kMinHeight = 32.0f;
constexpr float kMinWidth = 64.0f;

enum class Variant : int {
    Normal = 0,
    Primary = 1,
    Subtle = 2,
    Outline = 3,
    Danger = 4,
    DangerSubtle = 5,
};

Variant variantOf(const ButtonView& view) noexcept {
    if (view.variant == "primary") {
        return Variant::Primary;
    }
    if (view.variant == "subtle") {
        return Variant::Subtle;
    }
    if (view.variant == "outline") {
        return Variant::Outline;
    }
    if (view.variant == "danger") {
        return Variant::Danger;
    }
    if (view.variant == "danger-subtle") {
        return Variant::DangerSubtle;
    }
    return Variant::Normal;
}

struct ButtonRoles {
    std::optional<ColorRole> container;
    ColorRole content = ColorRole::OnSurface;
    std::optional<ColorRole> border;
};

ButtonRoles rolesOf(const ButtonView& view) {
    if (view.palette.has_value()) {
        return ButtonRoles{view.palette->container, view.palette->content, view.palette->border};
    }
    switch (variantOf(view)) {
    case Variant::Normal:
        return ButtonRoles{ColorRole::SurfaceContainerLowest, ColorRole::OnSurface,
                           ColorRole::Outline};
    case Variant::Primary:
        return ButtonRoles{ColorRole::Primary, ColorRole::OnPrimary, std::nullopt};
    case Variant::Subtle:
        return ButtonRoles{std::nullopt, ColorRole::OnSurface, std::nullopt};
    case Variant::Outline:
        return ButtonRoles{std::nullopt, ColorRole::Primary, ColorRole::Primary};
    case Variant::Danger:
        return ButtonRoles{ColorRole::Error, ColorRole::OnError, std::nullopt};
    case Variant::DangerSubtle:
        return ButtonRoles{std::nullopt, ColorRole::Error, std::nullopt};
    }
    return ButtonRoles{};
}

detail::FeedbackColors feedbackFor(const ButtonView& view) {
    const Theme& theme = view.theme;
    if (view.palette.has_value()) {
        const ButtonRoles roles = rolesOf(view);
        if (roles.container.has_value()) {
            if (*roles.container == ColorRole::Primary) {
                return detail::primarySolidFeedback(theme);
            }
            if (*roles.container == ColorRole::Error) {
                return detail::dangerSolidFeedback(theme);
            }
            if (*roles.container == ColorRole::PrimaryContainer ||
                *roles.container == ColorRole::SecondaryContainer) {
                return detail::selectedFeedback(theme);
            }
        }
        if (roles.border.has_value() && *roles.border == ColorRole::Error) {
            return detail::dangerSubtleFeedback(theme);
        }
        if (roles.border.has_value() && *roles.border == ColorRole::Primary) {
            return detail::primarySubtleFeedback(theme);
        }
        return detail::neutralFeedback(theme);
    }
    switch (variantOf(view)) {
    case Variant::Primary:
        return detail::primarySolidFeedback(theme);
    case Variant::Outline:
        return detail::primarySubtleFeedback(theme);
    case Variant::Danger:
        return detail::dangerSolidFeedback(theme);
    case Variant::DangerSubtle:
        return detail::dangerSubtleFeedback(theme);
    case Variant::Normal:
    case Variant::Subtle:
        break;
    }
    return detail::neutralFeedback(theme);
}

class EverydayButtonVisual final : public ButtonVisual {
public:
    explicit EverydayButtonVisual(VisualHost& host) : host_(host), feedback_(host) {}

    Size measure(const ButtonView& view,
                 Size available,
                 std::optional<Size> content) override;
    Shape surface(const ButtonView& view) const override;
    void stateChanged(const ButtonView& view) override;
    void paint(PaintContext& context, const ButtonView& view) override;
    void pressed(const ButtonView& view, Point position) override;
    void released(const ButtonView& view) override;
    Color contentColor(const ButtonView& view) const override;

private:
    Rect innerBox(const ButtonView& view) const noexcept;
    Brush resolvedBackground(const ButtonView& view) const;
    Brush resolvedForeground(const ButtonView& view) const;
    BorderStyle tokenBorder(const ButtonView& view) const;
    TextLayout labelLayout(const ButtonView& view, float width) const;

    VisualHost& host_;
    detail::InteractionFeedback feedback_;
};

Rect EverydayButtonVisual::innerBox(const ButtonView& view) const noexcept {
    const Rect& padding = view.contentBounds;
    return Rect{padding.x + kHorizontalPadding,
                padding.y + kVerticalPadding,
                (std::max)(padding.width - 2.0f * kHorizontalPadding, 0.0f),
                (std::max)(padding.height - 2.0f * kVerticalPadding, 0.0f)};
}

Shape EverydayButtonVisual::surface(const ButtonView& view) const {
    return detail::roundedRect(host_, view.theme, view.bounds, ShapeScale::Small);
}

Brush EverydayButtonVisual::resolvedBackground(const ButtonView& view) const {
    const ButtonRoles roles = rolesOf(view);
    if (!roles.container.has_value()) {
        return host_.resolveVisualBackground(Brush::none());
    }
    if (!view.enabled) {
        return host_.resolveVisualBackground(
            SolidBrush{detail::disabledBackground(view.theme)});
    }
    return host_.resolveVisualBackground(view.theme.brush(*roles.container));
}

Brush EverydayButtonVisual::resolvedForeground(const ButtonView& view) const {
    if (!view.enabled) {
        return SolidBrush{detail::disabledText(view.theme)};
    }
    const ButtonRoles roles = rolesOf(view);
    const Brush normal = host_.resolveVisualForeground(view.theme.brush(roles.content));
    if (detail::isHighContrast(view.theme) && view.pressed) {
        const detail::FeedbackColors colors = feedbackFor(view);
        const Color color = detail::stateContentColor(view.theme, true, colors,
                                                      detail::flatOr(normal, view.theme.color(roles.content)));
        return SolidBrush{color};
    }
    return normal;
}

BorderStyle EverydayButtonVisual::tokenBorder(const ButtonView& view) const {
    const ButtonRoles roles = rolesOf(view);
    if (!view.enabled) {
        if (!roles.border.has_value() && !roles.container.has_value()) {
            return BorderStyle{};
        }
        if (!roles.border.has_value() && variantOf(view) == Variant::Subtle) {
            return BorderStyle{};
        }
        return detail::uniformBorder(detail::disabledBorder(view.theme));
    }
    if (!roles.border.has_value()) {
        return BorderStyle{};
    }
    return detail::uniformBorder(view.theme.color(*roles.border));
}

TextLayout EverydayButtonVisual::labelLayout(const ButtonView& view, float width) const {
    TextStyle style =
        detail::textStyle(host_, view.theme, TypeScale::LabelLarge, resolvedForeground(view));
    style.wrapping = TextWrapping::NoWrap;
    return TextLayout::create(view.text, style, width, view.dpiScale);
}

Size EverydayButtonVisual::measure(const ButtonView& view,
                                   Size available,
                                   std::optional<Size> content) {
    Size desired;
    if (content.has_value()) {
        desired = *content;
    } else {
        const TextLayout natural = labelLayout(view, 0.0f);
        const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
        const float inset = 2.0f * kHorizontalPadding;
        const float room = bounded > 0.0f ? (std::max)(bounded - inset, 0.0f) : natural.width();
        const float labelWidth = (std::min)(natural.width(), room);
        desired = Size{labelWidth + inset,
                       (std::max)(natural.height() + 2.0f * kVerticalPadding, kMinHeight)};
    }
    return Size{(std::max)(desired.width, kMinWidth), (std::max)(desired.height, kMinHeight)};
}

void EverydayButtonVisual::stateChanged(const ButtonView& view) {
    feedback_.stateChanged(view.theme, view.enabled, view.hovered, view.pressed, view.focused);
}

void EverydayButtonVisual::pressed(const ButtonView& view, Point position) {
    (void)view;
    feedback_.pressed(view.theme, position);
}

void EverydayButtonVisual::released(const ButtonView& view) {
    feedback_.released(view.theme);
}

Color EverydayButtonVisual::contentColor(const ButtonView& view) const {
    const Brush foreground = resolvedForeground(view);
    const ButtonRoles roles = rolesOf(view);
    const Color fallback =
        view.enabled ? view.theme.color(roles.content) : detail::disabledText(view.theme);
    return detail::flatOr(foreground, fallback);
}

void EverydayButtonVisual::paint(PaintContext& context, const ButtonView& view) {
    const Shape bounds = surface(view);
    const ShadowStyle explicitShadow = host_.resolveVisualShadow(ShadowStyle{});
    if (!explicitShadow.isEmpty()) {
        context.drawShadow(bounds, explicitShadow);
    }
    const Brush container = resolvedBackground(view);
    if (!container.isNone()) {
        context.drawShape(bounds, container);
    }
    const detail::FeedbackColors colors = feedbackFor(view);
    if (view.enabled) {
        feedback_.paintStateLayers(context, view.theme, bounds, colors);
        feedback_.paintRipple(context, view.theme, bounds, view.bounds, colors);
    }
    const BorderStyle border = host_.resolveVisualBorder(tokenBorder(view));
    if (!border.isEmpty()) {
        context.drawBorder(bounds, border);
    }
    if (view.enabled) {
        feedback_.paintFocus(context, view.theme, bounds);
    }
    if (!view.text.empty()) {
        const Rect inner = innerBox(view);
        const TextLayout label = labelLayout(view, inner.width);
        const float inkWidth = (std::min)(labelLayout(view, 0.0f).width(), inner.width);
        const Point origin{inner.x + (inner.width - inkWidth) * 0.5f,
                           inner.y + (std::max)((inner.height - label.height()) * 0.5f, 0.0f)};
        context.drawText(label, origin, resolvedForeground(view));
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<ButtonVisual> createButtonVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayButtonVisual>(host);
}

} // namespace jewel::style
