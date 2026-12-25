#include <jewel/style/control_visual.hpp>

#include <jewel/animation/interpolation.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>

#include "common.hpp"
#include "feedback.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 开关（设计 10 §4.3）：轨道 36×20、圆角 10；滑块直径 14、内距 3、行程 16；
// 关闭轨道 SurfaceContainerHighest + Outline 细边，开启为 Primary 纯色；滑块开启
// OnPrimary、关闭白色并带轻投影。位置与颜色 260ms 弹簧，命中区域至少 28 DIP 高。
constexpr float kTrackWidth = 36.0f;
constexpr float kTrackHeight = 20.0f;
constexpr float kKnobSize = 14.0f;
constexpr float kKnobGap = 3.0f;
constexpr float kTouchHeight = 28.0f;
constexpr std::int64_t kToggleMs = 260;

class EverydayToggleSwitchVisual final : public ToggleSwitchVisual {
public:
    explicit EverydayToggleSwitchVisual(VisualHost& host)
        : host_(host), feedback_(host), on_(host.createAnimatedValue(0.0f)) {}

    Size measure(const ToggleSwitchView& view, Size available) override;
    Shape surface(const ToggleSwitchView& view) const override;
    void stateChanged(const ToggleSwitchView& view) override;
    void paint(PaintContext& context, const ToggleSwitchView& view) override;

private:
    Rect trackRect(const ToggleSwitchView& view) const noexcept;
    Shape trackShape(const ToggleSwitchView& view, const Rect& track) const;
    Shape knobShape(const ToggleSwitchView& view, const Rect& track, float on) const;
    Color trackColor(const ToggleSwitchView& view, float on) const;
    Color knobColor(const ToggleSwitchView& view, float on) const;

    VisualHost& host_;
    detail::InteractionFeedback feedback_;
    anim::AnimatedValue<float> on_;
    bool checked_ = false;
};

Size EverydayToggleSwitchVisual::measure(const ToggleSwitchView& view, Size available) {
    (void)view;
    (void)available;
    return Size{kTrackWidth, kTouchHeight};
}

Shape EverydayToggleSwitchVisual::surface(const ToggleSwitchView& view) const {
    return rectShape(view.bounds, CornerRadii{});
}

Rect EverydayToggleSwitchVisual::trackRect(const ToggleSwitchView& view) const noexcept {
    const float width = (std::min)(kTrackWidth, (std::max)(view.bounds.width, 0.0f));
    const float height = (std::min)(kTrackHeight, (std::max)(view.bounds.height, 0.0f));
    return Rect{view.bounds.x + (view.bounds.width - width) * 0.5f,
                view.bounds.y + (view.bounds.height - height) * 0.5f, width, height};
}

Shape EverydayToggleSwitchVisual::trackShape(const ToggleSwitchView& view,
                                             const Rect& track) const {
    (void)view;
    const float radius = (std::min)(track.width, track.height) * 0.5f;
    return detail::roundedRect(host_, track, radius);
}

Shape EverydayToggleSwitchVisual::knobShape(const ToggleSwitchView& view,
                                            const Rect& track,
                                            float on) const {
    (void)view;
    const float travel =
        (std::max)(track.width - 2.0f * kKnobGap - kKnobSize, 0.0f);
    const float centerX = track.x + kKnobGap + kKnobSize * 0.5f + travel * on;
    const float centerY = track.y + track.height * 0.5f;
    return rectShape(Rect{centerX - kKnobSize * 0.5f, centerY - kKnobSize * 0.5f, kKnobSize,
                          kKnobSize},
                     host_.resolveVisualCorners(CornerRadii::uniform(kKnobSize * 0.5f)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Color EverydayToggleSwitchVisual::trackColor(const ToggleSwitchView& view, float on) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledBackground(theme);
    }
    const Color off = detail::isHighContrast(theme) ? theme.color(ColorRole::Surface)
                                                    : theme.color(ColorRole::SurfaceContainerHighest);
    return anim::Lerp<Color>{}(off, theme.color(ColorRole::Primary), on);
}

Color EverydayToggleSwitchVisual::knobColor(const ToggleSwitchView& view, float on) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledText(theme);
    }
    const Color off = detail::isHighContrast(theme) ? theme.color(ColorRole::OnSurface)
                                                    : detail::hex(0xFFFFFF);
    return anim::Lerp<Color>{}(off, theme.color(ColorRole::OnPrimary), on);
}

void EverydayToggleSwitchVisual::stateChanged(const ToggleSwitchView& view) {
    feedback_.stateChanged(view.theme, view.enabled, view.hovered, view.pressed, view.focused);
    if (view.checked != checked_) {
        checked_ = view.checked;
        const anim::Duration ms = detail::scaledDuration(view.theme, kToggleMs);
        host_.animateVisual(anim::tween(on_, view.checked ? 1.0f : 0.0f, ms, detail::kSpringSoft));
    }
}

void EverydayToggleSwitchVisual::paint(PaintContext& context, const ToggleSwitchView& view) {
    const Rect track = trackRect(view);
    if (track.width <= 0.0f || track.height <= 0.0f) {
        return;
    }
    const Shape trackSurface = trackShape(view, track);
    const float rawOn = on_.get();
    const float on = std::clamp(rawOn, 0.0f, 1.0f);
    const float knobOn = std::clamp(rawOn, -0.08f, 1.08f);
    context.drawShape(trackSurface, SolidBrush{trackColor(view, on)});
    if (view.enabled) {
        const detail::FeedbackColors colors =
            on >= 0.5f ? detail::primarySolidFeedback(view.theme)
                       : detail::neutralFeedback(view.theme);
        feedback_.paintStateLayers(context, view.theme, trackSurface, colors);
    }
    const float borderAlpha = view.enabled ? (1.0f - on) : 1.0f;
    if (borderAlpha > 0.001f) {
        const Color borderTint = view.enabled ? view.theme.color(ColorRole::Outline)
                                              : detail::disabledBorder(view.theme);
        context.drawBorder(
            trackSurface,
            detail::uniformBorder(borderTint.withAlpha(borderTint.a * borderAlpha)));
    }
    const Shape knob = knobShape(view, track, knobOn);
    if (view.enabled && !detail::isHighContrast(view.theme)) {
        detail::paintSoftShadow(context, host_, view.theme, knob,
                                view.theme.color(ColorRole::Shadow),
                                detail::isDark(view.theme) ? 0.30f : 0.18f, 5.0f,
                                Point{0.0f, 1.0f});
    }
    context.drawShape(knob, SolidBrush{knobColor(view, on)});
    if (view.enabled) {
        feedback_.paintFocus(context, view.theme, trackSurface);
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<ToggleSwitchVisual> createToggleSwitchVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayToggleSwitchVisual>(host);
}

} // namespace jewel::style
