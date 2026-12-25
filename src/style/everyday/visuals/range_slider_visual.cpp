#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

#include "common.hpp"
#include "feedback.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 范围滑杆（设计 10 §5.2）：与单值滑杆同一组度量；两滑块间为活动段；
// 焦点或拖动滑块在上层。
constexpr float kTrackHeight = 4.0f;
constexpr float kKnobSize = 14.0f;
constexpr float kHaloSize = 24.0f;
constexpr float kTouchHeight = 32.0f;
constexpr float kEdgeInset = 14.0f;

Color flatOr(const Brush& brush, Color fallback) {
    if (const std::optional<Color> flat = brush.flatColor(); flat.has_value()) {
        return *flat;
    }
    return fallback;
}

class EverydayRangeSliderVisual final : public RangeSliderVisual {
public:
    explicit EverydayRangeSliderVisual(VisualHost& host)
        : host_(host), lowFeedback_(host), highFeedback_(host) {}

    Size measure(const RangeSliderView& view, Size available) override;
    RangeSliderGeometry geometry(const RangeSliderView& view) const override;
    void stateChanged(const RangeSliderView& view) override;
    void paint(PaintContext& context, const RangeSliderView& view) override;

private:
    Color activeColor(const RangeSliderView& view) const;
    Color inactiveColor(const RangeSliderView& view) const;
    Color knobFill(const RangeSliderView& view) const;
    Color knobBorderColor(const RangeSliderView& view) const;

    VisualHost& host_;
    detail::InteractionFeedback lowFeedback_;
    detail::InteractionFeedback highFeedback_;
};

Size EverydayRangeSliderVisual::measure(const RangeSliderView& view, Size available) {
    (void)view;
    return Size{std::isfinite(available.width) ? available.width : 0.0f, kTouchHeight};
}

RangeSliderGeometry EverydayRangeSliderVisual::geometry(const RangeSliderView& view) const {
    const float centerY = view.bounds.y + view.bounds.height * 0.5f;
    const float left = view.bounds.x + kEdgeInset;
    const float width = (std::max)(view.bounds.width - 2.0f * kEdgeInset, 0.0f);
    const Rect track{left, centerY - kTrackHeight * 0.5f, width, kTrackHeight};
    const float lowRatio = std::clamp(view.lowProgress, 0.0f, 1.0f);
    const float highRatio = std::clamp(view.highProgress, 0.0f, 1.0f);
    const float lowCenter = left + width * lowRatio;
    const float highCenter = left + width * highRatio;
    const float half = kKnobSize * 0.5f;
    return RangeSliderGeometry{
        track,
        Rect{lowCenter - half, centerY - half, kKnobSize, kKnobSize},
        Rect{highCenter - half, centerY - half, kKnobSize, kKnobSize},
    };
}

Color EverydayRangeSliderVisual::activeColor(const RangeSliderView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledText(theme);
    }
    const Brush overridden = host_.resolveVisualBackground(Brush::none());
    if (!overridden.isNone()) {
        return flatOr(overridden, theme.color(ColorRole::Primary));
    }
    return flatOr(theme.brush(ColorRole::Primary), theme.color(ColorRole::Primary));
}

Color EverydayRangeSliderVisual::inactiveColor(const RangeSliderView& view) const {
    const Theme& theme = view.theme;
    return view.enabled ? theme.color(ColorRole::Outline) : detail::disabledBorder(theme);
}

Color EverydayRangeSliderVisual::knobFill(const RangeSliderView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledBackground(theme);
    }
    return flatOr(host_.resolveVisualBackground(theme.brush(ColorRole::SurfaceContainerLowest)),
                  theme.color(ColorRole::SurfaceContainerLowest));
}

Color EverydayRangeSliderVisual::knobBorderColor(const RangeSliderView& view) const {
    return view.enabled ? view.theme.color(ColorRole::Primary)
                        : detail::disabledBorder(view.theme);
}

void EverydayRangeSliderVisual::stateChanged(const RangeSliderView& view) {
    const bool lowActive = view.activeThumb == RangeSliderView::kLowThumb;
    const bool highActive = view.activeThumb == RangeSliderView::kHighThumb;
    lowFeedback_.stateChanged(view.theme, view.enabled,
                              view.hoveredThumb == RangeSliderView::kLowThumb,
                              view.pressedThumb == RangeSliderView::kLowThumb,
                              view.focused && lowActive);
    highFeedback_.stateChanged(view.theme, view.enabled,
                               view.hoveredThumb == RangeSliderView::kHighThumb,
                               view.pressedThumb == RangeSliderView::kHighThumb,
                               view.focused && highActive);
}

void EverydayRangeSliderVisual::paint(PaintContext& context, const RangeSliderView& view) {
    const RangeSliderGeometry shape = geometry(view);
    if (shape.track.isEmpty()) {
        return;
    }
    const float lowX = shape.lowThumb.x + shape.lowThumb.width * 0.5f;
    const float highX = shape.highThumb.x + shape.highThumb.width * 0.5f;
    const float centerY = shape.lowThumb.y + shape.lowThumb.height * 0.5f;
    const float trackRadius = kTrackHeight * 0.5f;
    const Theme& theme = view.theme;
    const Color inactive = inactiveColor(view);
    context.drawShape(detail::roundedRect(host_, shape.track, trackRadius),
                      SolidBrush{inactive});
    const float activeWidth = (std::max)(highX - lowX, 0.0f);
    if (activeWidth > 0.0f) {
        const Shape activeTrack = detail::roundedRect(
            host_, Rect{lowX, shape.track.y, activeWidth, shape.track.height}, trackRadius);
        context.drawShape(activeTrack, SolidBrush{activeColor(view)});
    }
    const Shape lowHalo =
        detail::roundedRect(host_,
                            Rect{lowX - kHaloSize * 0.5f, centerY - kHaloSize * 0.5f,
                                 kHaloSize, kHaloSize},
                            kHaloSize * 0.5f);
    const Shape highHalo =
        detail::roundedRect(host_,
                            Rect{highX - kHaloSize * 0.5f, centerY - kHaloSize * 0.5f,
                                 kHaloSize, kHaloSize},
                            kHaloSize * 0.5f);
    if (view.enabled) {
        const detail::FeedbackColors colors = detail::primarySubtleFeedback(view.theme);
        lowFeedback_.paintStateLayers(context, view.theme, lowHalo, colors);
        if (std::abs(lowX - highX) >= 0.001f) {
            highFeedback_.paintStateLayers(context, view.theme, highHalo, colors);
        }
    }
    const Shape lowKnob = detail::roundedRect(host_, shape.lowThumb, kKnobSize * 0.5f);
    const Shape highKnob = detail::roundedRect(host_, shape.highThumb, kKnobSize * 0.5f);
    if (view.enabled) {
        const float alpha = detail::isDark(theme) ? 0.34f : 0.20f;
        detail::paintSoftShadow(context, host_, theme, lowKnob,
                                theme.color(ColorRole::Shadow), alpha, 5.0f, Point{0.0f, 1.5f});
        detail::paintSoftShadow(context, host_, theme, highKnob,
                                theme.color(ColorRole::Shadow), alpha, 5.0f, Point{0.0f, 1.5f});
    }
    const auto paintKnob = [&](const Shape& knob) {
        if (!view.enabled) {
            context.drawShape(knob, SolidBrush{knobFill(view)});
            return;
        }
        detail::paintSurface(context, host_, theme, knob, ColorRole::SurfaceContainerLowest);
    };
    paintKnob(lowKnob);
    paintKnob(highKnob);
    const Color borderTint = knobBorderColor(view);
    const BorderStyle border =
        host_.resolveVisualBorder(detail::uniformBorder(borderTint, detail::kStroke));
    if (!border.isEmpty()) {
        context.drawBorder(lowKnob, border);
        context.drawBorder(highKnob, border);
    }
    if (view.enabled) {
        const bool highActive = view.activeThumb == RangeSliderView::kHighThumb;
        if (highActive) {
            highFeedback_.paintFocus(context, view.theme, highKnob);
        } else {
            lowFeedback_.paintFocus(context, view.theme, lowKnob);
        }
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<RangeSliderVisual> createRangeSliderVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayRangeSliderVisual>(host);
}

} // namespace jewel::style
