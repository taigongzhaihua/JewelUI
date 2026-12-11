#include <jewel/style/control_visual.hpp>

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/property_target.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/ellipse_shape.hpp>
#include <jewel/graphics/path_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <optional>

namespace jewel::style::md3 {
namespace {

// MD3 圆环进度（material-web 的 md-comp-circular-progress v0_192）：直径 48 DIP、环宽 4 DIP。
constexpr float kDiameter = 48.0f;
constexpr float kStroke = 4.0f;

// 禁用态：指示弧 38% 中性色、轨道 12%（与进度条同一套 MD3 规格）。
constexpr float kDisabledAlpha = 0.38f;
constexpr float kDisabledTrackAlpha = 0.12f;

// 不定态一段循环 5.28 s：转 3 整圈、弧长呼吸 2 次。两个比例都取整，接缝处位置与弧长
// 都连续；转速（1.76 s 一圈）与呼吸率（2.64 s 一涨一落）都不是整数比，看起来才不像
// 节拍器。这两个数是 MD3 网页实现（1.568 s 转一圈 + 5.332 s 弧长周期）的近似值。
constexpr auto kLoopDuration = std::chrono::milliseconds(5280);

// 不定态＝"匀速转 + 弧长呼吸"：旋转每循环正好整数圈，弧长走正弦，两者都连续，接缝看不见。
constexpr float kMinSweep = 30.0f;       // 最短弧，单位度
constexpr float kMaxSweep = 290.0f;      // 最长弧
constexpr float kTurnsPerCycle = 3.0f;   // 一个循环转三整圈
constexpr float kBreathsPerCycle = 2.0f; // 弧长呼吸两次
constexpr float kPi = std::numbers::pi_v<float>;

// 12 点方向是 0 度，顺时针为正。
Point pointOnCircle(Point center, float radius, float degrees) {
    const float radians = degrees * kPi / 180.0f;
    return Point{center.x + radius * std::sin(radians), center.y - radius * std::cos(radians)};
}

// 从 `startDegrees` 顺时针画 `sweepDegrees` 的弧。
Shape arcShape(Point center, float radius, float startDegrees, float sweepDegrees) {
    if (!(sweepDegrees > 0.0f) || !(radius > 0.0f)) {
        return Shape{};
    }
    // 每段最多半圈：`isLargeArc` 只能在"大于 180"与"小于 180"之间选，超过半圈的一段
    // 表达不出来，必须拆开。
    constexpr float kMaxStep = 180.0f;
    PathFigure figure{.startPoint = pointOnCircle(center, radius, startDegrees)};
    float remaining = (std::min)(sweepDegrees, 360.0f);
    float angle = startDegrees;
    while (remaining > 0.0f) {
        const float step = (std::min)(remaining, kMaxStep);
        angle += step;
        figure.segments.push_back(ArcSegment{
            .point = pointOnCircle(center, radius, angle),
            .size = Size{radius, radius},
            .sweepDirection = SweepDirection::Clockwise,
        });
        remaining -= step;
    }
    figure.isClosed = false;
    return PathShape{.figures = {figure}};
}

// 画刷退化成纯色；渐变等无法比较的颜色改用中性兜底，避免绘制出错误的单色。
Color flatOf(const Brush& brush, const Color& fallback) {
    if (const std::optional<Color> flat = brush.flatColor(); flat.has_value()) {
        return *flat;
    }
    return fallback;
}

// MD3 的圆环进度外观：一圈轨道 + 一段主色指示弧。
//
// 确定态的弧长跟着 `progress` 平滑走；不定态由这里自己起一段循环动画——整体匀速旋转，
// 同时弧长按正弦呼吸，两个量都连续，因此没有"卡一下"的接缝。
class Md3ProgressRingVisual final : public ProgressRingVisual {
public:
    explicit Md3ProgressRingVisual(VisualHost& host)
        : host_(host),
          fill_(host.createAnimatedValue(0.0f)),
          // 相位不从 0 起：宿主还没有时钟时循环不会被采样，停在 0 就只有一圈轨道。
          // 四分之一程正好是弧长最长的那一刻，静态那一帧也是一段接近整圈的指示弧。
          phase_(host.createAnimatedValue(0.25f)) {}

    Size measure(const ProgressRingView& view, Size available) override;
    void stateChanged(const ProgressRingView& view) override;
    void paint(PaintContext& context, const ProgressRingView& view) override;

private:
    // 圆环的圆心与半径：按较短边居中，半径让出半个环宽（描边压在圆上）。
    Point center(const ProgressRingView& view) const;
    float radius(const ProgressRingView& view) const;
    Color activeColor(const ProgressRingView& view) const;
    Color trackColor(const ProgressRingView& view) const;
    // 起一段循环（幂等）。`stateChanged()` 与 `paint()` 都会叫它，原因见实现。
    void ensureLoop();
    void stopLoop();

    VisualHost& host_;
    // 过渡进度：不是属性，只在绘制时被读。
    anim::AnimatedValue<float> fill_;
    anim::AnimatedValue<float> phase_;
    // 循环的播放句柄：只用来判断"还在不在跑"，句柄的所有权仍在控件手里。
    anim::AnimationHandle loop_;
    // 上一次见到的目标：只有它真的变了才重起过渡，`stateChanged()` 因此是幂等的。
    float target_ = 0.0f;
    bool indeterminate_ = false;
};

Size Md3ProgressRingVisual::measure(const ProgressRingView& view, Size available) {
    (void)view;
    // 圆环是圆：给一块正方形。可用尺寸更小时跟着收缩，没有可用尺寸时用包的默认直径。
    float diameter = kDiameter;
    if (std::isfinite(available.width)) {
        diameter = (std::min)(diameter, (std::max)(available.width, 0.0f));
    }
    if (std::isfinite(available.height)) {
        diameter = (std::min)(diameter, (std::max)(available.height, 0.0f));
    }
    return Size{diameter, diameter};
}

Point Md3ProgressRingVisual::center(const ProgressRingView& view) const {
    return Point{view.bounds.x + view.bounds.width * 0.5f, view.bounds.y + view.bounds.height * 0.5f};
}

float Md3ProgressRingVisual::radius(const ProgressRingView& view) const {
    const float side = (std::min)(view.bounds.width, view.bounds.height) - kStroke;
    return (std::max)(side * 0.5f, 0.0f);
}

Color Md3ProgressRingVisual::trackColor(const ProgressRingView& view) const {
    const Theme& theme = view.theme;
    const Color base = flatOf(theme.brush(style::ColorRole::SurfaceContainerHighest),
                              theme.color(style::ColorRole::SurfaceContainerHighest));
    return view.enabled ? base : base.withAlpha(base.a * kDisabledTrackAlpha);
}

Color Md3ProgressRingVisual::activeColor(const ProgressRingView& view) const {
    const Theme& theme = view.theme;
    const Color fallback = theme.color(style::ColorRole::Primary);
    if (!view.enabled) {
        return theme.color(style::ColorRole::OnSurface).withAlpha(kDisabledAlpha);
    }
    // 显式背景覆盖就是指示弧的颜色（与进度条同一取舍）。
    const Brush overridden = host_.resolveVisualBackground(Brush::none());
    if (!overridden.isNone()) {
        return flatOf(overridden, fallback);
    }
    return flatOf(theme.brush(style::ColorRole::Primary), fallback);
}

void Md3ProgressRingVisual::stateChanged(const ProgressRingView& view) {
    if (view.indeterminate != indeterminate_) {
        indeterminate_ = view.indeterminate;
        if (view.indeterminate) {
            ensureLoop();
        } else {
            stopLoop();
        }
    }
    if (view.progress != target_) {
        target_ = view.progress;
        // 进度是"值移到新位置"，用 MD3 的标准动效；时长随主题的动效缩放。
        const detail::AnimMotion motion =
            detail::motionOf(view.theme, style::MotionToken::Standard);
        host_.animateVisual(anim::tween(fill_, target_, motion.duration, motion.easing));
    }
}

void Md3ProgressRingVisual::ensureLoop() {
    if (loop_.isRunning()) {
        return;
    }
    // 循环动画的通道就是 `phase_` 自己：再开一次会替换上一段，不会两段一起跑。
    loop_ = host_.animateVisual(
        anim::bind(anim::Tween<float>{anim::Timeline{.duration = kLoopDuration}, 0.0f, 1.0f},
                   phase_.target())
            .forever());
}

void Md3ProgressRingVisual::stopLoop() {
    // 只写值不够：循环仍在队列里，下一帧会把刚清零的进度推回去。零时长动画替换同一通道
    // 上的旧播放，替换过程中旧动画不再写值（与进度条、焦点环同一个做法）。
    loop_ = host_.animateVisual(anim::tween(phase_, 0.0f, anim::Duration::zero()));
}

void Md3ProgressRingVisual::paint(PaintContext& context, const ProgressRingView& view) {
    const float ringRadius = radius(view);
    if (!(ringRadius > 0.0f)) {
        return;
    }
    // 常数动画只能在这里补：控件挂载时属性先于父节点写入，那一刻还没有时钟，没有终点的
    // 循环动画会被直接丢掉，之后也没有状态变化会再叫一次 `stateChanged()`。
    if (view.indeterminate) {
        ensureLoop();
    }

    const Point ringCenter = center(view);
    StrokeStyle stroke;
    stroke.width = kStroke;
    stroke.cap = LineCap::Round;
    stroke.join = LineJoin::Round;

    // 轨道：整圈，用描边画环。
    stroke.brush = SolidBrush{trackColor(view)};
    context.drawShape(Shape{EllipseShape{Rect{ringCenter.x - ringRadius, ringCenter.y - ringRadius,
                                            ringRadius * 2.0f, ringRadius * 2.0f}}},
                      Brush::none(), stroke);

    // 指示弧：确定态从 12 点顺时针铺到进度；不定态整体匀速转、弧长按正弦呼吸。
    float start = 0.0f;
    float sweep = 0.0f;
    if (view.indeterminate) {
        const float phase = std::fmod(phase_.get(), 1.0f);
        start = phase * 360.0f * kTurnsPerCycle;
        // 弧长在最短与最长之间平滑往返，两端都停在正弦的极值上：速度为零但位置连续，
        // 不会出现折线拐点。
        const float breathe = 0.5f - 0.5f * std::cos(kBreathsPerCycle * 2.0f * kPi * phase);
        sweep = kMinSweep + (kMaxSweep - kMinSweep) * breathe;
    } else if (fill_.get() > 0.0f) {
        sweep = fill_.get() * 360.0f;
    }
    const Shape arc = arcShape(ringCenter, ringRadius, start, sweep);
    if (!arc.isEmpty()) {
        stroke.brush = SolidBrush{activeColor(view)};
        context.drawShape(arc, Brush::none(), stroke);
    }
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<ProgressRingVisual> createProgressRingVisual(VisualHost& host) {
    return std::make_unique<md3::Md3ProgressRingVisual>(host);
}

} // namespace jewel::style
