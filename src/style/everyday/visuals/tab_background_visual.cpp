#include <jewel/style/control_visual.hpp>

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>

#include "common.hpp"
#include "feedback.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 标签页共享指示条（设计 10 §3.4）：底部高 2 DIP、圆角 1、Primary；
// 长度 = 标签宽 - 左右各 10 DIP（最小 8、不超过标签宽）；切换 220ms ease-in-out。
constexpr float kIndicatorHeight = 2.0f;
constexpr float kIndicatorRadius = 1.0f;
constexpr float kIndicatorInset = 10.0f;
constexpr float kIndicatorMinLength = 8.0f;
constexpr std::int64_t kMoveMs = 220;
constexpr std::int64_t kFadeMs = 100;

Rect barFor(const Rect& selected) noexcept {
    if (!(selected.width > 0.0f)) {
        return Rect{};
    }
    const float length =
        (std::min)(selected.width, (std::max)(selected.width - 2.0f * kIndicatorInset,
                                              kIndicatorMinLength));
    return Rect{selected.x + (selected.width - length) * 0.5f, selected.y, length,
                selected.height};
}

class EverydayTabBackgroundVisual final : public TabBackgroundVisual {
public:
    explicit EverydayTabBackgroundVisual(VisualHost& host)
        : host_(host),
          x_(host.createAnimatedValue(0.0f)),
          width_(host.createAnimatedValue(0.0f)),
          alpha_(host.createAnimatedValue(0.0f)) {}

    void stateChanged(const TabBackgroundView& view) override {
        const Theme& theme = view.theme;
        const bool hasTarget =
            view.hasSelection && view.selected.width > 0.0f && view.selected.height > 0.0f;
        if (!hasTarget) {
            if (drawable_ && alpha_.get() > 0.0f) {
                const anim::Duration ms =
                    detail::reducedMotion(theme) || detail::isHighContrast(theme)
                        ? anim::Duration{0}
                        : detail::scaledDuration(theme, kFadeMs);
                host_.animateVisual(anim::tween(alpha_, 0.0f, ms, detail::kEaseOut));
            }
            initialized_ = false;
            return;
        }
        const Rect target = barFor(view.selected);
        if (!initialized_) {
            initialized_ = true;
            drawable_ = true;
            target_ = target;
            x_.set(target.x);
            width_.set(target.width);
            alpha_.set(0.0f);
            const anim::Duration ms = detail::reducedMotion(theme) || detail::isHighContrast(theme)
                                          ? anim::Duration{0}
                                          : detail::scaledDuration(theme, kFadeMs);
            host_.animateVisual(anim::tween(alpha_, 1.0f, ms, detail::kEaseOut));
            return;
        }
        if (target.x == target_.x && target.width == target_.width) {
            return;
        }
        target_ = target;
        if (detail::reducedMotion(theme) || detail::isHighContrast(theme)) {
            x_.set(target.x);
            width_.set(target.width);
            alpha_.set(1.0f);
            return;
        }
        const anim::Duration ms = detail::scaledDuration(theme, kMoveMs);
        host_.animateVisual(anim::tween(x_, target.x, ms, detail::kEaseInOut));
        host_.animateVisual(anim::tween(width_, target.width, ms, detail::kEaseInOut));
    }

    void paint(PaintContext& context, const TabBackgroundView& view) override {
        if (!(view.bounds.width > 0.0f) || !(view.bounds.height > 0.0f)) {
            return;
        }
        context.pushClip(view.bounds);
        if (view.hasSelection && view.selected.width > 0.0f && view.selected.height > 0.0f) {
            const Shape selected =
                detail::roundedRect(host_, view.theme, view.selected, ShapeScale::Small);
            const Color fill = view.theme.color(ColorRole::SurfaceContainerLowest);
            context.drawShape(selected, SolidBrush{fill});
        }
        const float alpha = alpha_.get();
        const float barWidth = width_.get();
        if (drawable_ && alpha > 0.0f && barWidth > 0.0f) {
            const float height = (std::min)(kIndicatorHeight, view.bounds.height);
            const Rect bar{view.bounds.x + x_.get(), view.bounds.y + view.bounds.height - height,
                           barWidth, height};
            const Shape shape =
                rectShape(bar, host_.resolveVisualCorners(CornerRadii::uniform(kIndicatorRadius)),
                          host_.resolveVisualSmoothing(CornerSmoothing{}));
            context.drawShape(shape,
                              SolidBrush{view.theme.color(ColorRole::Primary).withAlpha(alpha)});
        }
        context.popClip();
    }

private:
    VisualHost& host_;
    anim::AnimatedValue<float> x_;
    anim::AnimatedValue<float> width_;
    anim::AnimatedValue<float> alpha_;
    Rect target_;
    bool initialized_ = false;
    bool drawable_ = false;
};

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<TabBackgroundVisual> createTabBackgroundVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayTabBackgroundVisual>(host);
}

} // namespace jewel::style
