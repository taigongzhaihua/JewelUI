#include <jewel/style/control_visual.hpp>

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/property_target.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/ellipse_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <optional>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 圆环进度（设计 10 §5.3）：默认直径 20、线宽 2；轨道 OutlineVariant 纯色、
// 进度弧采用 Primary/Secondary/Tertiary 多停靠点渐变；不确定旋转周期 1400ms；
// 减少动效时静态弧线。
constexpr float kDiameter = 20.0f;
constexpr float kStroke = 2.0f;
constexpr auto kLoopDuration = std::chrono::milliseconds(1400);
constexpr float kIndeterminateSweep = 100.0f;
constexpr std::int64_t kProgressMs = 240;
constexpr float kPi = std::numbers::pi_v<float>;

Color flatOr(const Brush& brush, Color fallback) {
    if (const std::optional<Color> flat = brush.flatColor(); flat.has_value()) {
        return *flat;
    }
    return fallback;
}

Point pointOnCircle(Point center, float radius, float degrees) {
    const float radians = degrees * kPi / 180.0f;
    return Point{center.x + radius * std::sin(radians), center.y - radius * std::cos(radians)};
}

void drawArc(PaintContext& context,
             Point center,
             float radius,
             float startDegrees,
             float sweepDegrees,
             const Brush& brush,
             Color capColor) {
    if (!(radius > 0.0f) || !(sweepDegrees > 0.0f)) {
        return;
    }
    const Shape ring =
        EllipseShape{Rect{center.x - radius, center.y - radius, radius * 2.0f, radius * 2.0f}};
    StrokeStyle stroke;
    stroke.width = kStroke;
    stroke.cap = LineCap::Round;
    stroke.join = LineJoin::Round;
    stroke.brush = brush;
    float start = std::fmod(startDegrees, 360.0f);
    if (start < 0.0f) {
        start += 360.0f;
    }
    const float sweep = (std::min)(sweepDegrees, 360.0f);
    if (sweep >= 359.99f) {
        context.drawShape(ring, Brush::none(), stroke);
        return;
    }
    const StrokeStyle noStroke{.width = 0.0f};
    for (const float angle : {start, start + sweep}) {
        const Point cap = pointOnCircle(center, radius, angle);
        context.drawShape(
            Shape{EllipseShape{Rect{cap.x - kStroke * 0.5f, cap.y - kStroke * 0.5f, kStroke,
                                    kStroke}}},
            SolidBrush{capColor}, noStroke);
    }
    const float perimeter = 2.0f * kPi * radius;
    stroke.dash.pattern = {perimeter * sweep / 360.0f, perimeter * (1.0f - sweep / 360.0f)};
    stroke.dash.offset = perimeter * start / 360.0f;
    context.drawShape(ring, Brush::none(), stroke);
}

class EverydayProgressRingVisual final : public ProgressRingVisual {
public:
    explicit EverydayProgressRingVisual(VisualHost& host)
        : host_(host), fill_(host.createAnimatedValue(0.0f)),
          phase_(host.createAnimatedValue(0.25f)) {}

    Size measure(const ProgressRingView& view, Size available) override;
    void stateChanged(const ProgressRingView& view) override;
    void paint(PaintContext& context, const ProgressRingView& view) override;

private:
    Color activeColor(const ProgressRingView& view) const;
    Color trackColor(const ProgressRingView& view) const;
    void ensureLoop();
    void stopLoop();

    VisualHost& host_;
    anim::AnimatedValue<float> fill_;
    anim::AnimatedValue<float> phase_;
    anim::AnimationHandle loop_;
    float target_ = 0.0f;
    bool indeterminate_ = false;
};

Size EverydayProgressRingVisual::measure(const ProgressRingView& view, Size available) {
    (void)view;
    float diameter = kDiameter;
    if (std::isfinite(available.width)) {
        diameter = (std::min)(diameter, (std::max)(available.width, 0.0f));
    }
    if (std::isfinite(available.height)) {
        diameter = (std::min)(diameter, (std::max)(available.height, 0.0f));
    }
    return Size{diameter, diameter};
}

Color EverydayProgressRingVisual::trackColor(const ProgressRingView& view) const {
    if (!view.enabled) {
        return detail::disabledBorder(view.theme);
    }
    return view.theme.color(ColorRole::OutlineVariant);
}

Color EverydayProgressRingVisual::activeColor(const ProgressRingView& view) const {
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

void EverydayProgressRingVisual::ensureLoop() {
    if (loop_.isRunning()) {
        return;
    }
    loop_ = host_.animateVisual(
        anim::bind(anim::Tween<float>{anim::Timeline{.duration = kLoopDuration}, 0.0f, 1.0f,
                                      detail::kLoopDrift},
                   phase_.target())
            .forever());
}

void EverydayProgressRingVisual::stopLoop() {
    loop_ = host_.animateVisual(anim::tween(phase_, 0.0f, anim::Duration::zero()));
}

void EverydayProgressRingVisual::stateChanged(const ProgressRingView& view) {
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

void EverydayProgressRingVisual::paint(PaintContext& context, const ProgressRingView& view) {
    const Rect& bounds = view.bounds;
    const float side = (std::min)(bounds.width, bounds.height);
    if (!(side > kStroke)) {
        return;
    }
    if (view.indeterminate && !detail::reducedMotion(view.theme)) {
        ensureLoop();
    }
    const Theme& theme = view.theme;
    const Point center{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
    const float radius = (side - kStroke) * 0.5f;
    const Shape ring =
        EllipseShape{Rect{center.x - radius, center.y - radius, radius * 2.0f, radius * 2.0f}};
    const Color trackTint = trackColor(view);
    StrokeStyle trackStroke;
    trackStroke.width = kStroke;
    trackStroke.brush = SolidBrush{trackTint};
    context.drawShape(ring, Brush::none(), trackStroke);
    float start = 0.0f;
    float sweep = 0.0f;
    if (view.indeterminate) {
        if (detail::reducedMotion(theme)) {
            sweep = kIndeterminateSweep;
        } else {
            float phase = std::fmod(phase_.get(), 1.0f);
            if (phase < 0.0f) {
                phase += 1.0f;
            }
            start = phase * 360.0f;
            sweep = kIndeterminateSweep;
        }
    } else {
        sweep = std::clamp(fill_.get(), 0.0f, 1.0f) * 360.0f;
    }
    const Color active = activeColor(view);
    Brush arcBrush = SolidBrush{active};
    if (view.enabled && !detail::isHighContrast(theme)) {
        if (detail::hasBackgroundOverride(host_)) {
            arcBrush = host_.resolveVisualBackground(Brush::none());
        } else {
            const Color primary = theme.color(ColorRole::Primary);
            const Color secondary = theme.color(ColorRole::Secondary);
            const Color tertiary = theme.color(ColorRole::Tertiary);
            LinearGradientBrush ringGradient;
            ringGradient.start = Point{0.0f, 0.0f};
            ringGradient.end = Point{1.0f, 1.0f};
            ringGradient.stops = {
                GradientStop{0.0f, primary},
                GradientStop{0.45f, detail::mixColor(primary, tertiary, 0.55f)},
                GradientStop{0.78f, detail::mixColor(secondary, tertiary, 0.48f)},
                GradientStop{1.0f, primary}};
            ringGradient.interpolation = GradientInterpolation::Oklab;
            arcBrush = ringGradient;
        }
    }
    drawArc(context, center, radius, start, sweep, arcBrush,
            detail::flatOr(arcBrush, active));
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<ProgressRingVisual> createProgressRingVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayProgressRingVisual>(host);
}

} // namespace jewel::style
