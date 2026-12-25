#include <jewel/style/control_visual.hpp>

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/property_target.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 进度条（设计 10 §5.3）：轨道高 6、圆角 3、活动段 Primary→Tertiary 渐变、
// 轨道 OutlineVariant 纯色；确定进度更新 240ms ease-out-quint；不确定进度用移动短段；
// 减少动效时静态显示。
constexpr float kTrackHeight = 6.0f;
constexpr auto kLoopDuration = std::chrono::milliseconds(1400);
constexpr float kIndeterminateWidth = 0.32f;
constexpr std::int64_t kProgressMs = 240;

Color flatOr(const Brush& brush, Color fallback) {
    if (const std::optional<Color> flat = brush.flatColor(); flat.has_value()) {
        return *flat;
    }
    return fallback;
}

class EverydayProgressBarVisual final : public ProgressBarVisual {
public:
    explicit EverydayProgressBarVisual(VisualHost& host)
        : host_(host), fill_(host.createAnimatedValue(0.0f)),
          phase_(host.createAnimatedValue(0.25f)) {}

    float thickness(const Theme& theme) const override;
    Size measure(const ProgressBarView& view, Size available) override;
    void stateChanged(const ProgressBarView& view) override;
    void paint(PaintContext& context, const ProgressBarView& view) override;

private:
    Color activeColor(const ProgressBarView& view) const;
    Color trackColor(const ProgressBarView& view) const;
    void ensureLoop();
    void stopLoop();

    VisualHost& host_;
    anim::AnimatedValue<float> fill_;
    anim::AnimatedValue<float> phase_;
    anim::AnimationHandle loop_;
    float target_ = 0.0f;
    bool indeterminate_ = false;
};

float EverydayProgressBarVisual::thickness(const Theme& theme) const {
    (void)theme;
    return kTrackHeight;
}

Size EverydayProgressBarVisual::measure(const ProgressBarView& view, Size available) {
    (void)view;
    return Size{std::isfinite(available.width) ? available.width : 0.0f, kTrackHeight};
}

Color EverydayProgressBarVisual::trackColor(const ProgressBarView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledBorder(theme);
    }
    return theme.color(ColorRole::OutlineVariant);
}

Color EverydayProgressBarVisual::activeColor(const ProgressBarView& view) const {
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

void EverydayProgressBarVisual::ensureLoop() {
    if (loop_.isRunning()) {
        return;
    }
    loop_ = host_.animateVisual(
        anim::bind(anim::Tween<float>{anim::Timeline{.duration = kLoopDuration}, 0.0f, 1.0f,
                                      detail::kLoopDrift},
                   phase_.target())
            .forever());
}

void EverydayProgressBarVisual::stopLoop() {
    loop_ = host_.animateVisual(anim::tween(phase_, 0.0f, anim::Duration::zero()));
}

void EverydayProgressBarVisual::stateChanged(const ProgressBarView& view) {
    if (view.indeterminate != indeterminate_) {
        indeterminate_ = view.indeterminate;
        if (view.indeterminate) {
            if (!detail::reducedMotion(view.theme)) {
                ensureLoop();
            }
        } else {
            stopLoop();
        }
    }
    if (view.progress != target_) {
        target_ = view.progress;
        const anim::Duration ms = detail::scaledDuration(view.theme, kProgressMs);
        host_.animateVisual(anim::tween(fill_, target_, ms, detail::kEaseOutQuint));
    }
}

void EverydayProgressBarVisual::paint(PaintContext& context, const ProgressBarView& view) {
    const Rect bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    if (view.indeterminate && !detail::reducedMotion(view.theme)) {
        ensureLoop();
    }
    const float height = (std::min)(kTrackHeight, bounds.height);
    const Rect track{bounds.x, bounds.y + (bounds.height - height) * 0.5f, bounds.width, height};
    const float radius = height * 0.5f;
    const Shape trackShape = detail::roundedRect(host_, track, radius);
    const Theme& theme = view.theme;
    const Color trackTint = trackColor(view);
    context.drawShape(trackShape, SolidBrush{trackTint});
    const Color active = activeColor(view);
    const Brush activeBrush =
        !view.enabled || detail::isHighContrast(theme)
            ? Brush{SolidBrush{active}}
            : (detail::hasBackgroundOverride(host_)
                   ? host_.resolveVisualBackground(Brush::none())
                   : detail::progressGradient(theme));
    const auto paintSpan = [&](float left, float right) {
        left = std::clamp(left, 0.0f, 1.0f);
        right = std::clamp(right, 0.0f, 1.0f);
        const float width = track.width * (right - left);
        if (!(width > 0.0f)) {
            return;
        }
        const Rect span{track.x + track.width * left, track.y, width, track.height};
        const Shape spanShape = detail::roundedRect(host_, span, radius);
        context.drawShape(spanShape, activeBrush);
    };
    if (view.indeterminate) {
        if (detail::reducedMotion(view.theme)) {
            paintSpan(0.32f, 0.64f);
        } else {
            float phase = std::fmod(phase_.get(), 1.0f);
            if (phase < 0.0f) {
                phase += 1.0f;
            }
            const float left = -kIndeterminateWidth + phase * (1.0f + kIndeterminateWidth);
            paintSpan(left, left + kIndeterminateWidth);
        }
    } else {
        paintSpan(0.0f, std::clamp(fill_.get(), 0.0f, 1.0f));
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<ProgressBarVisual> createProgressBarVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayProgressBarVisual>(host);
}

} // namespace jewel::style
