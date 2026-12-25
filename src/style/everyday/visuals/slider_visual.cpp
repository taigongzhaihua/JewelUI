#include <jewel/style/control_visual.hpp>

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

// Everyday 滑杆（设计 10 §5.2）：轨道高 4、活动段 Primary、非活动段 Outline；滑块直径
// 14、表面填充、Primary 1 DIP 边框，命中区域至少 28×28；hover 状态底直径 24。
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

class EverydaySliderVisual final : public SliderVisual {
public:
    explicit EverydaySliderVisual(VisualHost& host) : host_(host), feedback_(host) {}

    Size measure(const SliderView& view, Size available) override;
    SliderGeometry geometry(const SliderView& view) const override;
    void stateChanged(const SliderView& view) override;
    void paint(PaintContext& context, const SliderView& view) override;

private:
    Color activeColor(const SliderView& view) const;
    Color inactiveColor(const SliderView& view) const;
    Color knobFill(const SliderView& view) const;
    Color knobBorderColor(const SliderView& view) const;

    VisualHost& host_;
    detail::InteractionFeedback feedback_;
};

Size EverydaySliderVisual::measure(const SliderView& view, Size available) {
    (void)view;
    return Size{std::isfinite(available.width) ? available.width : 0.0f, kTouchHeight};
}

SliderGeometry EverydaySliderVisual::geometry(const SliderView& view) const {
    const float centerY = view.bounds.y + view.bounds.height * 0.5f;
    const float left = view.bounds.x + kEdgeInset;
    const float width = (std::max)(view.bounds.width - 2.0f * kEdgeInset, 0.0f);
    const Rect track{left, centerY - kTrackHeight * 0.5f, width, kTrackHeight};
    const float centerX = left + width * std::clamp(view.progress, 0.0f, 1.0f);
    const Rect thumb{centerX - kKnobSize * 0.5f, centerY - kKnobSize * 0.5f, kKnobSize,
                     kKnobSize};
    return SliderGeometry{track, thumb};
}

Color EverydaySliderVisual::activeColor(const SliderView& view) const {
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

Color EverydaySliderVisual::inactiveColor(const SliderView& view) const {
    const Theme& theme = view.theme;
    return view.enabled ? theme.color(ColorRole::Outline) : detail::disabledBorder(theme);
}

Color EverydaySliderVisual::knobFill(const SliderView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledBackground(theme);
    }
    return flatOr(host_.resolveVisualBackground(theme.brush(ColorRole::SurfaceContainerLowest)),
                  theme.color(ColorRole::SurfaceContainerLowest));
}

Color EverydaySliderVisual::knobBorderColor(const SliderView& view) const {
    return view.enabled ? view.theme.color(ColorRole::Primary)
                        : detail::disabledBorder(view.theme);
}

void EverydaySliderVisual::stateChanged(const SliderView& view) {
    feedback_.stateChanged(view.theme, view.enabled, view.hovered, view.pressed, view.focused);
}

void EverydaySliderVisual::paint(PaintContext& context, const SliderView& view) {
    const SliderGeometry shape = geometry(view);
    if (shape.track.isEmpty()) {
        return;
    }
    const float centerX = shape.thumb.x + shape.thumb.width * 0.5f;
    const float centerY = shape.thumb.y + shape.thumb.height * 0.5f;
    const float trackRadius = kTrackHeight * 0.5f;
    const Theme& theme = view.theme;
    const Color inactive = inactiveColor(view);
    context.drawShape(detail::roundedRect(host_, shape.track, trackRadius),
                      SolidBrush{inactive});
    const float activeWidth = (std::max)(centerX - shape.track.x, 0.0f);
    if (activeWidth > 0.0f) {
        const Shape activeTrack = detail::roundedRect(
            host_, Rect{shape.track.x, shape.track.y, activeWidth, shape.track.height},
            trackRadius);
        context.drawShape(activeTrack, SolidBrush{activeColor(view)});
    }
    if (view.enabled) {
        const float radius = kHaloSize * 0.5f;
        const Shape halo = detail::roundedRect(
            host_, Rect{centerX - radius, centerY - radius, kHaloSize, kHaloSize}, radius);
        feedback_.paintStateLayers(context, view.theme, halo,
                                   detail::primarySubtleFeedback(view.theme));
    }
    const Shape knob = detail::roundedRect(host_, shape.thumb, kKnobSize * 0.5f);
    if (view.enabled) {
        detail::paintSoftShadow(context, host_, theme, knob,
                                theme.color(ColorRole::Shadow),
                                detail::isDark(theme) ? 0.34f : 0.20f, 5.0f,
                                Point{0.0f, 1.5f});
    }
    if (!view.enabled) {
        context.drawShape(knob, SolidBrush{knobFill(view)});
    } else {
        detail::paintSurface(context, host_, theme, knob, ColorRole::SurfaceContainerLowest);
    }
    const Color borderTint = knobBorderColor(view);
    const BorderStyle border =
        host_.resolveVisualBorder(detail::uniformBorder(borderTint, detail::kStroke));
    if (!border.isEmpty()) {
        context.drawBorder(knob, border);
    }
    if (view.enabled) {
        feedback_.paintFocus(context, view.theme, knob);
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<SliderVisual> createSliderVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydaySliderVisual>(host);
}

} // namespace jewel::style
