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
    ScrollBarGeometry verticalBar(const ScrollViewerView& view) const override;
    ScrollBarGeometry horizontalBar(const ScrollViewerView& view) const override;
    void stateChanged(const ScrollViewerView& view) override;
    void paint(PaintContext& context, const ScrollViewerView& view) override;

private:
    Brush barBrush(const ScrollViewerView& view) const;
    // 一根条的两块几何：轨道按控件给定的厚度铺满对应边，滑块长度按可见比例、位置按滚动比例。
    static ScrollBarGeometry barGeometry(const ScrollViewerView& view, bool vertical);
    void paintThumb(PaintContext& context, const Brush& paint, const ScrollBarGeometry& bar) const;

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

ScrollBarGeometry Md3ScrollViewerVisual::barGeometry(const ScrollViewerView& view, bool vertical) {
    ScrollBarGeometry bar;
    const Rect content = view.contentBounds;
    const bool shown = vertical ? view.verticalBar : view.horizontalBar;
    if (!shown || view.barThickness <= 0.0f) {
        return bar;
    }
    if (vertical) {
        bar.track = Rect{content.width - view.barThickness, 0.0f, view.barThickness,
                         view.viewport.height};
    } else {
        bar.track = Rect{0.0f, content.height - view.barThickness, view.viewport.width,
                         view.barThickness};
    }
    const float offset = vertical ? view.offset.y : view.offset.x;
    const float trackLength = vertical ? bar.track.height : bar.track.width;
    const float thickness = vertical ? bar.track.width : bar.track.height;
    const float extent = vertical ? view.extent.height : view.extent.width;
    const float viewport = vertical ? view.viewport.height : view.viewport.width;
    const float visibleRatio = extent > 0.0f ? (std::min)(viewport / extent, 1.0f) : 1.0f;
    const float maxOffset = (std::max)(extent - viewport, 0.0f);
    const float offsetRatio = maxOffset > 0.0f ? offset / maxOffset : 0.0f;
    const float thumbLength =
        (std::min)((std::max)(trackLength * visibleRatio, kMinThumb), trackLength);
    const float travel = trackLength - thumbLength;
    bar.thumb = vertical
                    ? Rect{bar.track.x, bar.track.y + travel * offsetRatio, thickness, thumbLength}
                    : Rect{bar.track.x + travel * offsetRatio, bar.track.y, thumbLength, thickness};
    return bar;
}

ScrollBarGeometry Md3ScrollViewerVisual::verticalBar(const ScrollViewerView& view) const {
    return barGeometry(view, true);
}

ScrollBarGeometry Md3ScrollViewerVisual::horizontalBar(const ScrollViewerView& view) const {
    return barGeometry(view, false);
}

void Md3ScrollViewerVisual::paintThumb(PaintContext& context,
                                       const Brush& paint,
                                       const ScrollBarGeometry& bar) const {
    if (paint.isNone() || bar.thumb.isEmpty()) {
        return;
    }
    const float radius = (std::min)(bar.thumb.width, bar.thumb.height) * 0.5f;
    context.drawShape(rectShape(bar.thumb, CornerRadii::uniform(radius)), paint);
}

void Md3ScrollViewerVisual::paint(PaintContext& context, const ScrollViewerView& view) {
    const Brush paint = barBrush(view);
    paintThumb(context, paint, verticalBar(view));
    paintThumb(context, paint, horizontalBar(view));
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<ScrollViewerVisual> createScrollViewerVisual(VisualHost& host) {
    return std::make_unique<md3::Md3ScrollViewerVisual>(host);
}

} // namespace jewel::style
