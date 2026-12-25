#include <jewel/style/control_visual.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 下拉选择框（设计 10 §5.1）：与 TextBox 同一外壳（最小高 32、内距 10/6、
// 圆角 6、边框 1、焦点边框 2 画在内部）；箭头区约宽 28；`outline`（默认）与 `subtle`。
constexpr float kHorizontalPadding = 10.0f;
constexpr float kVerticalPadding = 6.0f;
constexpr float kMinHeight = 32.0f;
constexpr float kMinWidth = 120.0f;
constexpr float kArrowSlot = 28.0f;
constexpr float kArrowSize = 12.0f;
constexpr std::int64_t kColorMs = 160;
constexpr std::int64_t kOpenMs = 180;

enum class Variant : int {
    Outline = 0,
    Subtle = 1,
};

Variant variantOf(const ComboBoxView& view) noexcept {
    return view.variant == "subtle" ? Variant::Subtle : Variant::Outline;
}

class EverydayComboBoxVisual final : public ComboBoxVisual {
public:
    explicit EverydayComboBoxVisual(VisualHost& host)
        : host_(host),
          hover_(host.createAnimatedValue(0.0f)),
          focus_(host.createAnimatedValue(0.0f)),
          open_(host.createAnimatedValue(0.0f)) {}

    Size measure(const ComboBoxView& view, Size available) override;
    Shape surface(const ComboBoxView& view) const override;
    void stateChanged(const ComboBoxView& view) override;
    void paint(PaintContext& context, const ComboBoxView& view) override;

private:
    Rect textBox(const ComboBoxView& view) const noexcept;
    Color textColor(const ComboBoxView& view) const;
    Color arrowColor(const ComboBoxView& view) const;
    TextLayout labelLayout(const ComboBoxView& view, float width) const;

    VisualHost& host_;
    anim::AnimatedValue<float> hover_;
    anim::AnimatedValue<float> focus_;
    anim::AnimatedValue<float> open_;
    bool hovered_ = false;
    bool focused_ = false;
    bool openState_ = false;
};

Rect EverydayComboBoxVisual::textBox(const ComboBoxView& view) const noexcept {
    const Rect& bounds = view.bounds;
    return Rect{bounds.x + kHorizontalPadding,
                bounds.y + kVerticalPadding,
                (std::max)(bounds.width - 2.0f * kHorizontalPadding - kArrowSlot, 0.0f),
                (std::max)(bounds.height - 2.0f * kVerticalPadding, 0.0f)};
}

Color EverydayComboBoxVisual::textColor(const ComboBoxView& view) const {
    if (!view.enabled) {
        return detail::disabledText(view.theme);
    }
    const ColorRole role =
        view.placeholder ? ColorRole::OnSurfaceVariant : ColorRole::OnSurface;
    return detail::flatOr(host_.resolveVisualForeground(view.theme.brush(role)),
                          view.theme.color(role));
}

Color EverydayComboBoxVisual::arrowColor(const ComboBoxView& view) const {
    if (!view.enabled) {
        return detail::disabledText(view.theme);
    }
    return view.theme.color(ColorRole::OnSurfaceVariant);
}

TextLayout EverydayComboBoxVisual::labelLayout(const ComboBoxView& view, float width) const {
    TextStyle style = detail::textStyle(host_, view.theme, TypeScale::BodyLarge,
                                        SolidBrush{textColor(view)});
    style.wrapping = TextWrapping::NoWrap;
    return TextLayout::create(view.text, style, width, view.dpiScale);
}

Size EverydayComboBoxVisual::measure(const ComboBoxView& view, Size available) {
    const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
    const float fieldWidth = bounded > 0.0f ? bounded : 0.0f;
    const float textWidth =
        (std::max)(fieldWidth - 2.0f * kHorizontalPadding - kArrowSlot, 0.0f);
    const TextLayout label = labelLayout(view, textWidth);
    const float natural = label.width() + 2.0f * kHorizontalPadding + kArrowSlot;
    const float width = (std::max)((std::max)(natural, kMinWidth), fieldWidth);
    const float height = (std::max)(label.height() + 2.0f * kVerticalPadding, kMinHeight);
    return Size{width, height};
}

Shape EverydayComboBoxVisual::surface(const ComboBoxView& view) const {
    return detail::roundedRect(host_, view.theme, view.bounds, ShapeScale::Small);
}

void EverydayComboBoxVisual::stateChanged(const ComboBoxView& view) {
    if (view.hovered != hovered_) {
        hovered_ = view.hovered;
        const std::int64_t ms = view.hovered ? 140 : 180;
        host_.animateVisual(anim::tween(hover_, view.hovered ? 1.0f : 0.0f,
                                        detail::scaledDuration(view.theme, ms),
                                        view.hovered ? detail::kEaseOut
                                                     : detail::kEaseInOutSine));
    }
    if (view.focused != focused_) {
        focused_ = view.focused;
        host_.animateVisual(anim::tween(focus_, view.focused ? 1.0f : 0.0f,
                                        detail::scaledDuration(view.theme, kColorMs),
                                        view.focused ? detail::kEaseOutBack
                                                     : detail::kEaseInOutSine));
    }
    if (view.open != openState_) {
        openState_ = view.open;
        const std::int64_t ms = view.open ? kOpenMs : 110;
        host_.animateVisual(anim::tween(open_, view.open ? 1.0f : 0.0f,
                                        detail::scaledDuration(view.theme, ms),
                                        view.open ? detail::kEaseOutQuint : detail::kEaseIn));
    }
}

void EverydayComboBoxVisual::paint(PaintContext& context, const ComboBoxView& view) {
    const Theme& theme = view.theme;
    const Shape background = surface(view);
    const ColorRole fillRole =
        variantOf(view) == Variant::Subtle ? ColorRole::SurfaceContainerLow
                                           : ColorRole::SurfaceContainerLowest;
    const float focus = std::clamp(focus_.get(), 0.0f, 1.0f);
    if (!view.enabled) {
        const Brush disabled =
            host_.resolveVisualBackground(SolidBrush{detail::disabledBackground(theme)});
        if (!disabled.isNone()) {
            context.drawShape(background, disabled);
        }
    } else {
        const Brush container = host_.resolveVisualBackground(theme.brush(fillRole));
        if (!container.isNone()) {
            context.drawShape(background, container);
        }
    }
    if (view.enabled) {
        const float hover = std::clamp(hover_.get(), 0.0f, 1.0f);
        if (hover > 0.0f && focus < 1.0f) {
            const float alpha =
                (detail::isDark(theme) ? detail::kHoverAlphaDark : detail::kHoverAlphaLight) *
                hover * (1.0f - focus);
            context.drawShape(background,
                              SolidBrush{theme.color(ColorRole::OnSurfaceVariant).withAlpha(alpha)});
        }
    }
    const Color borderColor =
        !view.enabled ? detail::disabledBorder(theme)
                      : (view.hovered ? theme.color(ColorRole::OnSurfaceVariant)
                                      : theme.color(ColorRole::Outline));
    BorderStyle rest = detail::uniformBorder(borderColor, detail::kStroke);
    if (const BorderStyle resolved = host_.resolveVisualBorder(rest); !resolved.isEmpty()) {
        context.drawBorder(background, resolved);
    }
    if (view.enabled && focus > 0.0f) {
        BorderStyle focused = detail::uniformBorder(
            theme.color(ColorRole::Primary).withAlpha(focus), detail::kFocusWidth);
        if (const BorderStyle resolved = host_.resolveVisualBorder(focused); !resolved.isEmpty()) {
            context.drawBorder(background, resolved);
        }
    }

    const Rect content = textBox(view);
    if (!content.isEmpty()) {
        const TextLayout label = labelLayout(view, content.width);
        const float originY = content.y + (content.height - label.height()) * 0.5f;
        context.pushClip(rectShape(content));
        context.drawText(label, Point{content.x, originY});
        context.popClip();
    }

    // 箭头：展开时旋转 180°。用折线箭头表达，旋转角按 open_ 进度计算。
    const float arrowX = view.bounds.right() - kHorizontalPadding - kArrowSize * 0.5f;
    const float arrowY = view.bounds.y + view.bounds.height * 0.5f;
    const float angle = std::clamp(open_.get(), 0.0f, 1.0f) * 3.14159265358979323846f;
    const float half = kArrowSize * 0.5f * 0.5f;
    const auto rotate = [arrowX, arrowY, angle](float dx, float dy) {
        const float c = std::cos(angle);
        const float s = std::sin(angle);
        return Point{arrowX + dx * c - dy * s, arrowY + dx * s + dy * c};
    };
    const PathShape arrow{.figures = {PathFigure{
                              .startPoint = rotate(-half, -half * 0.4f),
                              .segments = {LineSegment{rotate(0.0f, half * 0.6f)},
                                           LineSegment{rotate(half, -half * 0.4f)}},
                              .isClosed = false,
                          }}};
    StrokeStyle stroke;
    stroke.width = 1.5f;
    stroke.cap = LineCap::Round;
    stroke.join = LineJoin::Round;
    Color arrowTint = arrowColor(view);
    if (view.enabled && !detail::isHighContrast(theme)) {
        const float active = std::max(std::clamp(open_.get(), 0.0f, 1.0f), focus * 0.65f);
        arrowTint = detail::mixColor(arrowTint, theme.color(ColorRole::Primary), active);
    }
    stroke.brush = SolidBrush{arrowTint};
    context.drawShape(arrow, Brush::none(), stroke);
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<ComboBoxVisual> createComboBoxVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayComboBoxVisual>(host);
}

} // namespace jewel::style
