#include <jewel/style/control_visual.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>

#include "common.hpp"
#include "feedback.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 滚动条（设计 10 §6.4）：预留宽度固定；轨道透明；视觉滑块常态宽 6、
// 悬停宽 8、最短 24、圆角为短边一半；默认 OnSurfaceVariant 0.45/0.70，拖动用 Primary。
constexpr float kReservedWidth = 12.0f;
constexpr float kThumbWidthRest = 6.0f;
constexpr float kThumbWidthHover = 8.0f;
constexpr float kMinThumbLength = 24.0f;
constexpr float kThumbAlphaRest = 0.45f;
constexpr float kThumbAlphaHover = 0.70f;
constexpr std::int64_t kHoverMs = 160;

class EverydayScrollBarVisual final : public ScrollBarVisual {
public:
    explicit EverydayScrollBarVisual(VisualHost& host)
        : host_(host), hover_(host.createAnimatedValue(0.0f)) {}

    float thickness(const Theme& theme) const override;
    ScrollBarGeometry geometry(const ScrollBarView& view) const override;
    void stateChanged(const ScrollBarView& view) override;
    void paint(PaintContext& context, const ScrollBarView& view) override;

private:
    Color thumbColor(const ScrollBarView& view) const;

    VisualHost& host_;
    anim::AnimatedValue<float> hover_;
    bool hovered_ = false;
    bool pressed_ = false;
};

float EverydayScrollBarVisual::thickness(const Theme& theme) const {
    (void)theme;
    return kReservedWidth;
}

Color EverydayScrollBarVisual::thumbColor(const ScrollBarView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::isHighContrast(theme) ? detail::disabledText(theme)
                                             : theme.color(ColorRole::OnSurfaceVariant)
                                                   .withAlpha(0.28f);
    }
    if (view.pressed) {
        return detail::isHighContrast(theme) ? theme.color(ColorRole::Primary)
                                             : theme.color(ColorRole::Primary);
    }
    if (detail::isHighContrast(theme)) {
        return theme.color(ColorRole::Primary);
    }
    const float t = std::clamp(hover_.get(), 0.0f, 1.0f);
    const float alpha = kThumbAlphaRest + (kThumbAlphaHover - kThumbAlphaRest) * t;
    return theme.color(ColorRole::OnSurfaceVariant).withAlpha(alpha);
}

ScrollBarGeometry EverydayScrollBarVisual::geometry(const ScrollBarView& view) const {
    ScrollBarGeometry bar;
    const Rect bounds = view.bounds;
    if (bounds.isEmpty()) {
        return bar;
    }
    bar.track = bounds;
    const bool vertical = view.vertical;
    const float trackLength = vertical ? bounds.height : bounds.width;
    const float span = (std::max)(view.maximum - view.minimum, 0.0f);
    const float content = view.viewportSize + span;
    const float visibleRatio =
        content > 0.0f ? std::clamp(view.viewportSize / content, 0.0f, 1.0f) : 1.0f;
    const float thumbLength =
        (std::min)((std::max)(trackLength * visibleRatio, kMinThumbLength), trackLength);
    const float travel = trackLength - thumbLength;
    const float valueRatio = span > 0.0f
                                 ? std::clamp((view.value - view.minimum) / span, 0.0f, 1.0f)
                                 : 0.0f;
    // 命中矩形保持整条预留宽度，视觉滑块在 paint() 里居中收窄。
    bar.thumb = vertical
                    ? Rect{bounds.x, bounds.y + travel * valueRatio, bounds.width, thumbLength}
                    : Rect{bounds.x + travel * valueRatio, bounds.y, thumbLength, bounds.height};
    return bar;
}

void EverydayScrollBarVisual::stateChanged(const ScrollBarView& view) {
    if (view.hovered != hovered_ || view.pressed != pressed_) {
        hovered_ = view.hovered;
        pressed_ = view.pressed;
        if (!view.enabled || detail::reducedMotion(view.theme)) {
            hover_.set(view.hovered || view.pressed ? 1.0f : 0.0f);
            return;
        }
        const float target = view.hovered || view.pressed ? 1.0f : 0.0f;
        const anim::Duration ms = detail::scaledDuration(view.theme, kHoverMs);
        host_.animateVisual(anim::tween(hover_, target, ms,
                                        target > 0.5f ? detail::kEaseOutQuint
                                                      : detail::kEaseInOutSine));
    }
}

void EverydayScrollBarVisual::paint(PaintContext& context, const ScrollBarView& view) {
    const ScrollBarGeometry bar = geometry(view);
    if (bar.thumb.isEmpty()) {
        return;
    }
    const float hover = std::clamp(hover_.get(), 0.0f, 1.0f);
    Brush paint = view.thumbBrush;
    if (paint.isNone()) {
        paint = SolidBrush{thumbColor(view)};
    }
    if (paint.isNone()) {
        return;
    }
    const bool vertical = view.vertical;
    const float visualWidth =
        kThumbWidthRest + (kThumbWidthHover - kThumbWidthRest) * (view.pressed ? 1.0f : hover);
    Rect thumb = bar.thumb;
    if (vertical) {
        thumb.x = bar.thumb.x + (bar.thumb.width - visualWidth) * 0.5f;
        thumb.width = (std::min)(visualWidth, bar.thumb.width);
    } else {
        thumb.y = bar.thumb.y + (bar.thumb.height - visualWidth) * 0.5f;
        thumb.height = (std::min)(visualWidth, bar.thumb.height);
    }
    const float radius = (std::min)(thumb.width, thumb.height) * 0.5f;
    const Shape shape =
        rectShape(thumb, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                  host_.resolveVisualSmoothing(CornerSmoothing{}));
    context.drawShape(shape, paint);
    if (detail::isHighContrast(view.theme) && view.enabled) {
        context.drawBorder(shape, detail::uniformBorder(view.theme.color(ColorRole::Surface)));
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<ScrollBarVisual> createScrollBarVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayScrollBarVisual>(host);
}

} // namespace jewel::style
