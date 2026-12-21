#include <jewel/style/control_visual.hpp>

#include <jewel/animation/interpolation.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <optional>

#include "common.hpp"
#include "feedback.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 单选按钮（设计 10 §4.3）：外圆 16、边框 1、内圆 8，标签间距 8，
// 状态底 28×28，命中高度至少 32；选中外线与内圆为 Primary；过渡 120ms。
constexpr float kCircleSize = 16.0f;
constexpr float kDotSize = 8.0f;
constexpr float kHaloSize = 28.0f;
constexpr float kLabelGap = 8.0f;
constexpr float kTouchHeight = 32.0f;
constexpr std::int64_t kSelectMs = 120;

class EverydayRadioButtonVisual final : public RadioButtonVisual {
public:
    explicit EverydayRadioButtonVisual(VisualHost& host)
        : host_(host),
          feedback_(host),
          selected_(host.createAnimatedValue(0.0f)) {}

    TextStyle labelStyle(const RadioButtonView& view) const override;
    float leadingWidth(const RadioButtonView& view) const override;
    Size measure(const RadioButtonView& view, Size available, Size labelSize) override;
    Shape surface(const RadioButtonView& view) const override;
    void stateChanged(const RadioButtonView& view) override;
    void paint(PaintContext& context,
               const RadioButtonView& view,
               const TextLayout& label) override;

private:
    Rect circleRect(const RadioButtonView& view) const noexcept;
    Shape circleShape(const RadioButtonView& view) const;
    Shape haloShape(const RadioButtonView& view) const;
    Color borderColor(const RadioButtonView& view, float selected) const;
    Color labelColor(const RadioButtonView& view) const;

    VisualHost& host_;
    detail::InteractionFeedback feedback_;
    anim::AnimatedValue<float> selected_;
    bool checked_ = false;
};

TextStyle EverydayRadioButtonVisual::labelStyle(const RadioButtonView& view) const {
    return detail::textStyle(host_, view.theme, TypeScale::BodyMedium,
                             SolidBrush{labelColor(view)});
}

float EverydayRadioButtonVisual::leadingWidth(const RadioButtonView& view) const {
    (void)view;
    return (kHaloSize - kCircleSize) * 0.5f + kCircleSize + kLabelGap;
}

Size EverydayRadioButtonVisual::measure(const RadioButtonView& view, Size available,
                                        Size labelSize) {
    (void)view;
    (void)available;
    return Size{leadingWidth(view) + labelSize.width,
                (std::max)(kTouchHeight, labelSize.height)};
}

Shape EverydayRadioButtonVisual::surface(const RadioButtonView& view) const {
    return rectShape(view.bounds, CornerRadii{});
}

Rect EverydayRadioButtonVisual::circleRect(const RadioButtonView& view) const noexcept {
    const float x = (kHaloSize - kCircleSize) * 0.5f;
    return Rect{x, view.bounds.y + (view.bounds.height - kCircleSize) * 0.5f, kCircleSize,
                kCircleSize};
}

Shape EverydayRadioButtonVisual::circleShape(const RadioButtonView& view) const {
    const Rect circle = circleRect(view);
    return detail::roundedRect(host_, circle, kCircleSize * 0.5f);
}

Shape EverydayRadioButtonVisual::haloShape(const RadioButtonView& view) const {
    const float radius = kHaloSize * 0.5f;
    return rectShape(Rect{0.0f, view.bounds.y + (view.bounds.height - kHaloSize) * 0.5f,
                          kHaloSize, kHaloSize},
                     host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Color EverydayRadioButtonVisual::borderColor(const RadioButtonView& view, float selected) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledBorder(theme);
    }
    const Color idle = theme.color(ColorRole::Outline);
    const Color active = theme.color(ColorRole::Primary);
    return anim::Lerp<Color>{}(idle, active, selected);
}

Color EverydayRadioButtonVisual::labelColor(const RadioButtonView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledText(theme);
    }
    return flatOr(host_.resolveVisualForeground(theme.brush(ColorRole::OnSurface)),
                  theme.color(ColorRole::OnSurface));
}

void EverydayRadioButtonVisual::stateChanged(const RadioButtonView& view) {
    feedback_.stateChanged(view.theme, view.enabled, view.hovered, view.pressed, view.focused);
    if (view.checked != checked_) {
        checked_ = view.checked;
        const anim::Duration ms = detail::scaledDuration(view.theme, kSelectMs);
        host_.animateVisual(
            anim::tween(selected_, view.checked ? 1.0f : 0.0f, ms, detail::kEaseInOut));
    }
}

void EverydayRadioButtonVisual::paint(PaintContext& context,
                                      const RadioButtonView& view,
                                      const TextLayout& label) {
    const Shape halo = haloShape(view);
    const Shape circle = circleShape(view);
    if (view.enabled) {
        const detail::FeedbackColors colors = detail::neutralFeedback(view.theme);
        if (detail::isHighContrast(view.theme)) {
            feedback_.paintStateLayers(context, view.theme, circle, colors);
        } else {
            feedback_.paintStateLayers(context, view.theme, halo, colors);
        }
    }
    const float selected = std::clamp(selected_.get(), 0.0f, 1.0f);
    const Color fill = view.enabled
                           ? flatOr(host_.resolveVisualBackground(
                                        view.theme.brush(ColorRole::SurfaceContainerLowest)),
                                    view.theme.color(ColorRole::SurfaceContainerLowest))
                           : detail::disabledBackground(view.theme);
    context.drawShape(circle, SolidBrush{fill});
    const BorderStyle border =
        host_.resolveVisualBorder(detail::uniformBorder(borderColor(view, selected)));
    if (!border.isEmpty()) {
        context.drawBorder(circle, border);
    }
    const float radius = kDotSize * 0.5f * selected;
    if (radius > 0.05f) {
        const Rect circleRect = this->circleRect(view);
        const Point center{circleRect.x + circleRect.width * 0.5f,
                           circleRect.y + circleRect.height * 0.5f};
        const Color dot = view.enabled ? view.theme.color(ColorRole::Primary)
                                       : detail::disabledText(view.theme);
        context.drawShape(
            rectShape(Rect{center.x - radius, center.y - radius, radius * 2.0f, radius * 2.0f},
                      host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                      host_.resolveVisualSmoothing(CornerSmoothing{})),
            SolidBrush{dot});
    }
    if (label.width() > 0.0f) {
        const float labelX = leadingWidth(view);
        const float labelY = view.bounds.y + (view.bounds.height - label.height()) * 0.5f;
        context.drawText(label, Point{labelX, labelY}, SolidBrush{labelColor(view)});
    }
    if (view.enabled) {
        feedback_.paintFocus(context, view.theme, circle);
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<RadioButtonVisual> createRadioButtonVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayRadioButtonVisual>(host);
}

} // namespace jewel::style
