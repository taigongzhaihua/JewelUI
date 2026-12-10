#include <jewel/style/control_visual.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <memory>

namespace jewel::style::md3 {
namespace {

// 滚动条厚度：MD3 的滚动条是一条 8 DIP 的细条。
constexpr float kBarThickness = 8.0f;
// 滚动条滑块的最小尺寸，使极大的内容范围仍显示可抓取的部分。
constexpr float kMinThumb = 24.0f;
// 滑块使用主题轮廓色并稍微收一档不透明度，避免抢走内容的注意力；悬停时提亮一档
// （MD3 的滚动条在指针上来时变得更明显）。
constexpr float kThumbOpacity = 0.6f;
constexpr float kThumbHoverOpacity = 0.9f;

// MD3 的滚动条：一条与轨道等宽的胶囊，长度按可见比例、位置按滚动比例。
class Md3ScrollBarVisual final : public ScrollBarVisual {
public:
    explicit Md3ScrollBarVisual(VisualHost& host)
        : host_(host), hover_(host.createAnimatedValue(0.0f)) {}

    float thickness(const Theme& theme) const override;
    ScrollBarGeometry geometry(const ScrollBarView& view) const override;
    void stateChanged(const ScrollBarView& view) override;
    void paint(PaintContext& context, const ScrollBarView& view) override;

private:
    Brush thumbBrush(const ScrollBarView& view) const;

    VisualHost& host_;
    // 悬停强度：0 静止、1 完全悬停。控件在绘制前喂状态，这里只做差异检测。
    anim::AnimatedValue<float> hover_;
    bool hovered_ = false;
};

float Md3ScrollBarVisual::thickness(const Theme& theme) const {
    (void)theme;
    return kBarThickness;
}

Brush Md3ScrollBarVisual::thumbBrush(const ScrollBarView& view) const {
    if (!view.thumbBrush.isNone()) {
        return view.thumbBrush;
    }
    const float t = std::clamp(hover_.get(), 0.0f, 1.0f);
    const float opacity = kThumbOpacity + (kThumbHoverOpacity - kThumbOpacity) * t;
    return view.theme.brush(style::ColorRole::Outline).withOpacity(opacity);
}

ScrollBarGeometry Md3ScrollBarVisual::geometry(const ScrollBarView& view) const {
    ScrollBarGeometry bar;
    const Rect bounds = view.bounds;
    if (bounds.isEmpty()) {
        return bar;
    }
    bar.track = bounds;
    const bool vertical = view.vertical;
    const float trackLength = vertical ? bounds.height : bounds.width;
    const float thickness = vertical ? bounds.width : bounds.height;
    // 可滚范围就是值域：视口占"视口 + 可滚余量"的比例就是滑块占比。
    const float span = (std::max)(view.maximum - view.minimum, 0.0f);
    const float content = view.viewportSize + span;
    const float visibleRatio =
        content > 0.0f ? std::clamp(view.viewportSize / content, 0.0f, 1.0f) : 1.0f;
    const float thumbLength =
        (std::min)((std::max)(trackLength * visibleRatio, kMinThumb), trackLength);
    const float travel = trackLength - thumbLength;
    const float valueRatio = span > 0.0f
                                 ? std::clamp((view.value - view.minimum) / span, 0.0f, 1.0f)
                                 : 0.0f;
    bar.thumb = vertical
                    ? Rect{bounds.x, bounds.y + travel * valueRatio, thickness, thumbLength}
                    : Rect{bounds.x + travel * valueRatio, bounds.y, thumbLength, thickness};
    return bar;
}

void Md3ScrollBarVisual::stateChanged(const ScrollBarView& view) {
    if (view.hovered == hovered_) {
        return;
    }
    hovered_ = view.hovered;
    const style::MotionToken token = view.hovered ? style::MotionToken::StandardDecelerate
                                                  : style::MotionToken::StandardAccelerate;
    const detail::AnimMotion motion = detail::motionOf(view.theme, token);
    host_.animateVisual(anim::tween(hover_, view.hovered ? 1.0f : 0.0f, motion.duration,
                                    motion.easing));
}

void Md3ScrollBarVisual::paint(PaintContext& context, const ScrollBarView& view) {
    const Brush paint = thumbBrush(view);
    if (paint.isNone()) {
        return;
    }
    const ScrollBarGeometry bar = geometry(view);
    if (bar.thumb.isEmpty()) {
        return;
    }
    const float radius = (std::min)(bar.thumb.width, bar.thumb.height) * 0.5f;
    context.drawShape(rectShape(bar.thumb, CornerRadii::uniform(radius)), paint);
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<ScrollBarVisual> createScrollBarVisual(VisualHost& host) {
    return std::make_unique<md3::Md3ScrollBarVisual>(host);
}

} // namespace jewel::style
