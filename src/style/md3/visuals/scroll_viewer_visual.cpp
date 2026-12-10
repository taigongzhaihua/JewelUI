#include <jewel/style/control_visual.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>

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
class Md3ScrollViewerVisual final : public ScrollViewerVisual {
public:
    explicit Md3ScrollViewerVisual(VisualHost& host)
        : host_(host), hover_(host.createAnimatedValue(0.0f)) {}

    float barThickness(const Theme& theme) const override;
    void stateChanged(const ScrollViewerView& view) override;
    void paint(PaintContext& context, const ScrollViewerView& view) override;

private:
    Brush barBrush(const ScrollViewerView& view) const;
    void paintThumb(PaintContext& context,
                    const Brush& paint,
                    Rect track,
                    float visibleRatio,
                    float offsetRatio) const;

    VisualHost& host_;
    // 悬停强度：0 静止、1 完全悬停。控件在绘制前喂状态，这里只做差异检测。
    anim::AnimatedValue<float> hover_;
    bool hovered_ = false;
};

float Md3ScrollViewerVisual::barThickness(const Theme& theme) const {
    (void)theme;
    return kBarThickness;
}

Brush Md3ScrollViewerVisual::barBrush(const ScrollViewerView& view) const {
    if (!view.barBrush.isNone()) {
        return view.barBrush;
    }
    const float t = std::clamp(hover_.get(), 0.0f, 1.0f);
    const float opacity = kThumbOpacity + (kThumbHoverOpacity - kThumbOpacity) * t;
    return view.theme.brush(style::ColorRole::Outline).withOpacity(opacity);
}

void Md3ScrollViewerVisual::stateChanged(const ScrollViewerView& view) {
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

void Md3ScrollViewerVisual::paintThumb(PaintContext& context,
                                       const Brush& paint,
                                       Rect track,
                                       float visibleRatio,
                                       float offsetRatio) const {
    if (paint.isNone() || track.isEmpty()) {
        return;
    }
    const bool vertical = track.height >= track.width;
    const float trackLength = vertical ? track.height : track.width;
    const float thickness = vertical ? track.width : track.height;
    const float thumbLength =
        (std::min)((std::max)(trackLength * visibleRatio, kMinThumb), trackLength);
    const float travel = trackLength - thumbLength;
    const Rect thumb = vertical
                           ? Rect{track.x, track.y + travel * offsetRatio, thickness, thumbLength}
                           : Rect{track.x + travel * offsetRatio, track.y, thumbLength, thickness};
    context.drawShape(rectShape(thumb, CornerRadii::uniform(thickness * 0.5f)), paint);
}

void Md3ScrollViewerVisual::paint(PaintContext& context, const ScrollViewerView& view) {
    const Brush paint = barBrush(view);
    const Rect content = view.contentBounds;
    if (view.verticalBar && view.barThickness > 0.0f) {
        const Rect track{
            content.width - view.barThickness, 0.0f, view.barThickness, view.viewport.height};
        const float ratio =
            view.extent.height > 0.0f ? (std::min)(view.viewport.height / view.extent.height, 1.0f)
                                      : 1.0f;
        const float maxOffset = (std::max)(view.extent.height - view.viewport.height, 0.0f);
        const float offsetRatio = maxOffset > 0.0f ? view.offset.y / maxOffset : 0.0f;
        paintThumb(context, paint, track, ratio, offsetRatio);
    }
    if (view.horizontalBar && view.barThickness > 0.0f) {
        const Rect track{
            0.0f, content.height - view.barThickness, view.viewport.width, view.barThickness};
        const float ratio =
            view.extent.width > 0.0f ? (std::min)(view.viewport.width / view.extent.width, 1.0f)
                                     : 1.0f;
        const float maxOffset = (std::max)(view.extent.width - view.viewport.width, 0.0f);
        const float offsetRatio = maxOffset > 0.0f ? view.offset.x / maxOffset : 0.0f;
        paintThumb(context, paint, track, ratio, offsetRatio);
    }
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<ScrollViewerVisual> createScrollViewerVisual(VisualHost& host) {
    return std::make_unique<md3::Md3ScrollViewerVisual>(host);
}

} // namespace jewel::style
