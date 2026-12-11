#include <jewel/style/control_visual.hpp>

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/easing.hpp>
#include <jewel/animation/property_target.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/ellipse_shape.hpp>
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

// MD3 的不定态：弧长 10° ↔ 270°、1333 ms 一个来回；同时整圈匀速转（360° / 1568 ms，
// 见 material-web 的 circular-progress：ARCSIZE 270、ARCTIME 1333、线性旋转 1333 × 360/306）。
//
// 关键是**先伸长、再收短**这两个半程各自只有一端在动：伸长时尾端按住在 A、头端走向 B；
// 收短时头端在 B 附近、尾端追上去。这样两个端头在任何时刻都只向前走，不会往回缩——这也是
// 官方那套"两个半圆 + 遮罩"分解出来的效果。每圈弧本身前进一个最长弧（270°），加上线性
// 旋转的 306°，一圈共 576°；20 圈正好 11520°，是 360 的整数倍，接缝回到同一个样子。
constexpr auto kLoopDuration = std::chrono::milliseconds(26660);

constexpr float kMinSweep = 10.0f;           // 最短弧（收短到这一小段），单位度
constexpr float kMaxSweep = 270.0f;          // 最长弧
constexpr float kArcCycles = 20.0f;          // 一个循环里伸长/收短 20 次
constexpr float kLinearDegrees = 6120.0f;    // 线性旋转：17 圈
constexpr float kPi = std::numbers::pi_v<float>;

// MD3 的标准缓动。
constexpr anim::Easing kStandardEasing{0.4f, 0.0f, 0.2f, 1.0f};

// 12 点方向是 0 度，顺时针为正。
Point pointOnCircle(Point center, float radius, float degrees) {
    const float radians = degrees * kPi / 180.0f;
    return Point{center.x + radius * std::sin(radians), center.y - radius * std::cos(radians)};
}

// 从 `startDegrees` 顺时针扫 `sweepDegrees` 的一段弧。
//
// 弧不画成路径，而是"整圈椭圆描边 + 虚线遮罩"：虚线沿轮廓的弧长从 12 点起顺时针计，
// 一段实线接一大段空隙就是一段弧。这样几何每帧都不变（永远是一条整圈椭圆），只有相位与
// 长度这两个实例参数在动——没有路径展平、没有逐帧重烘焙的距离场贴图，着色器按解析距离场
// 一次抗锯齿，边缘因此在旋转时也是稳定的。
void drawArc(PaintContext& context,
             Point center,
             float radius,
             float startDegrees,
             float sweepDegrees,
             const Color& color) {
    if (!(radius > 0.0f) || !(sweepDegrees > 0.0f)) {
        return;
    }
    const Shape ring = EllipseShape{
        Rect{center.x - radius, center.y - radius, radius * 2.0f, radius * 2.0f}};
    StrokeStyle stroke;
    stroke.width = kStroke;
    stroke.cap = LineCap::Round;
    stroke.join = LineJoin::Round;
    stroke.brush = SolidBrush{color};

    float start = std::fmod(startDegrees, 360.0f);
    if (start < 0.0f) {
        start += 360.0f;
    }
    const float sweep = (std::min)(sweepDegrees, 360.0f);
    // 整圈时不加虚线：模式正好在起点收尾，遮罩的抗锯齿会在接缝处留下一条淡痕。
    if (sweep >= 359.99f) {
        context.drawShape(ring, Brush::none(), stroke);
        return;
    }

    // 虚线遮罩只按弧长切开，端点因此是平头；两端各补一个圆点当圆头端点。
    // `StrokeStyle` 默认是 1 DIP 的描边，这里显式给 0，画出来只有填充。
    const StrokeStyle noStroke{.width = 0.0f};
    for (const float angle : {start, start + sweep}) {
        const Point cap = pointOnCircle(center, radius, angle);
        context.drawShape(Shape{EllipseShape{Rect{cap.x - kStroke * 0.5f, cap.y - kStroke * 0.5f,
                                                 kStroke, kStroke}}},
                          SolidBrush{color}, noStroke);
    }

    const float perimeter = 2.0f * kPi * radius;
    stroke.dash.pattern = {perimeter * sweep / 360.0f, perimeter * (1.0f - sweep / 360.0f)};
    // 相位是"实线从这里开始"，与 `pointOnCircle` 的 0 度（12 点）同一口径。
    stroke.dash.offset = perimeter * start / 360.0f;
    context.drawShape(ring, Brush::none(), stroke);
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
          // 这个位置弧长正好在中间（约 140 度）而且已经转过 144 度，静态那一帧就有
          // 一段看得清方向的指示弧。
          phase_(host.createAnimatedValue(0.0125f)) {}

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

    // 轨道：整圈，用描述性描边画环。
    stroke.brush = SolidBrush{trackColor(view)};
    context.drawShape(Shape{EllipseShape{Rect{ringCenter.x - ringRadius, ringCenter.y - ringRadius,
                                            ringRadius * 2.0f, ringRadius * 2.0f}}},
                      Brush::none(), stroke);

    // 指示弧：确定态从 12 点顺时针铺到进度；不定态整体匀速转、弧长按正弦呼吸。
    float start = 0.0f;
    float sweep = 0.0f;
    if (view.indeterminate) {
        const float phase = std::fmod(phase_.get(), 1.0f);
        // 一圈 1333 ms：前半段头端向前伸长，后半段尾端向前追上，两个端头都只往前走。
        const float cycles = phase * kArcCycles;
        const float index = std::floor(cycles);
        const float sub = cycles - index;
        const float base = index * kMaxSweep + phase * kLinearDegrees;
        float head = base;
        float tail = base;
        if (sub < 0.5f) {
            const float eased = kStandardEasing(sub * 2.0f);
            head = base + kMinSweep + (kMaxSweep - kMinSweep) * eased;
        } else {
            const float eased = kStandardEasing((sub - 0.5f) * 2.0f);
            // 头端自己也在慢慢补上最短弧那 10°，尾端把剩下的长度追完：两者都不回缩。
            head = base + kMaxSweep + kMinSweep * eased;
            tail = head - (kMaxSweep - (kMaxSweep - kMinSweep) * eased);
        }
        start = tail;
        sweep = head - tail;
    } else if (fill_.get() > 0.0f) {
        sweep = fill_.get() * 360.0f;
    }
    drawArc(context, ringCenter, ringRadius, start, sweep, activeColor(view));
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<ProgressRingVisual> createProgressRingVisual(VisualHost& host) {
    return std::make_unique<md3::Md3ProgressRingVisual>(host);
}

} // namespace jewel::style
