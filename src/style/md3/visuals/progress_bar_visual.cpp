#include <jewel/style/control_visual.hpp>

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/property_target.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>

namespace jewel::style::md3 {
namespace {

// MD3 线性进度指示（material-web 的 md-comp-linear-progress v0_192）：轨道 4 DIP 高、两端
// 半圆，指示条主色，末尾一颗 4 DIP 的停止点。
constexpr float kTrackHeight = 4.0f;
constexpr float kStopSize = 4.0f;

// 禁用态：指示条 38% 中性色、轨道 12%（MD3 的 disabled 规格）。
constexpr float kDisabledActiveAlpha = 0.38f;
constexpr float kDisabledTrackAlpha = 0.12f;

// 不定态一段循环 1.8 s。再短会显得急，再长又像卡住了。
constexpr auto kLoopDuration = std::chrono::milliseconds(1800);

// 一段循环拆成"长出来 → 整段右移 → 缩没"三截，比例加起来是 1；长出来时宽度到 70%，
// 右移时再走 30%，缩没时左边缘追到右边缘。
constexpr float kGrowPhase = 0.45f;
constexpr float kSlidePhase = 0.25f;
constexpr float kGrowWidth = 0.7f;
constexpr float kSlideWidth = 0.3f;

// 平滑两端的一阶曲线：不定态不需要 MD3 的 emphasis 曲线，只要拐点不生硬。
float smoothStep(float value) {
    const float t = (std::clamp)(value, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// 不定态指示条在归一化轨道上的左右边缘。
struct Span {
    float left = 0.0f;  // 左边缘，0..1。
    float right = 0.0f; // 右边缘，0..1。
};

Span indeterminateSpan(float phase) {
    if (phase < kGrowPhase) {
        // 从左端长出来：左边缘不动，右边缘推出去。
        return Span{0.0f, kGrowWidth * smoothStep(phase / kGrowPhase)};
    }
    if (phase < kGrowPhase + kSlidePhase) {
        // 整段右移，宽度不变。
        const float t = kSlideWidth * smoothStep((phase - kGrowPhase) / kSlidePhase);
        return Span{t, kGrowWidth + t};
    }
    // 右边缘停在末尾，左边缘追上去：缩到零宽。缩完之后位置跳回左端看不见（宽度是 0），
    // 因此循环接缝是隐形的。
    const float shrink = smoothStep((phase - kGrowPhase - kSlidePhase) /
                                    (1.0f - kGrowPhase - kSlidePhase));
    return Span{kSlideWidth + kGrowWidth * shrink, 1.0f};
}

// 画刷退化成纯色；渐变等无法比较的颜色改用中性兜底，避免绘制出错误的单色。
Color flatOf(const Brush& brush, const Color& fallback) {
    if (const std::optional<Color> flat = brush.flatColor(); flat.has_value()) {
        return *flat;
    }
    return fallback;
}

// MD3 的进度条外观：一根圆头轨道 + 主色指示条 + 末尾停止点。
//
// 确定态的宽度跟着 `progress` 平滑走（值变了才起过渡）；不定态由这里自己起一段循环动画，
// 循环的写法是 MD3 的"长出来、滑过去、缩没"，控件对此一无所知。
class Md3ProgressBarVisual final : public ProgressBarVisual {
public:
    explicit Md3ProgressBarVisual(VisualHost& host)
        : host_(host),
          fill_(host.createAnimatedValue(0.0f)),
          // 相位不从 0 起：宿主还没有时钟时循环动画根本不会被采样（`Control::animate()`
          // 跳过没有终点的动画），停在 0 就是一根空轨道。从半程起，静态那一帧也能看到一段条。
          phase_(host.createAnimatedValue(0.5f)) {}

    float thickness(const Theme& theme) const override;
    Size measure(const ProgressBarView& view, Size available) override;
    void stateChanged(const ProgressBarView& view) override;
    void paint(PaintContext& context, const ProgressBarView& view) override;

private:
    Color activeColor(const ProgressBarView& view) const;
    Color trackColor(const ProgressBarView& view) const;
    // 轨道矩形：竖直居中，高度永远是轨道厚度。
    Rect trackRect(const ProgressBarView& view) const;

    VisualHost& host_;
    // 过渡进度：不是属性，只在绘制时被读。
    anim::AnimatedValue<float> fill_;
    anim::AnimatedValue<float> phase_;
    // 上一次见到的目标：只有它真的变了才重起过渡，`stateChanged()` 因此是幂等的。
    float target_ = 0.0f;
    bool indeterminate_ = false;
};

float Md3ProgressBarVisual::thickness(const Theme& theme) const {
    (void)theme;
    return kTrackHeight;
}

Size Md3ProgressBarVisual::measure(const ProgressBarView& view, Size available) {
    (void)view;
    // 高度就是一根轨道；宽度跟着可用宽度走（在 Column 里默认被拉伸，这里只是让有限宽度
    // 也能铺满），没有可用宽度时退化成 0——横向的 Row 里它需要显式宽度。
    return Size{std::isfinite(available.width) ? available.width : 0.0f, kTrackHeight};
}

Color Md3ProgressBarVisual::trackColor(const ProgressBarView& view) const {
    const Theme& theme = view.theme;
    const Color base = flatOf(theme.brush(style::ColorRole::SurfaceContainerHighest),
                              theme.color(style::ColorRole::SurfaceContainerHighest));
    return view.enabled ? base : base.withAlpha(base.a * kDisabledTrackAlpha);
}

Color Md3ProgressBarVisual::activeColor(const ProgressBarView& view) const {
    const Theme& theme = view.theme;
    const Color fallback = theme.color(style::ColorRole::Primary);
    if (!view.enabled) {
        return theme.color(style::ColorRole::OnSurface).withAlpha(kDisabledActiveAlpha);
    }
    // 显式背景覆盖就是指示条的颜色（与复选框把 `background()` 当方框填充同一取舍）。
    const Brush overridden = host_.resolveVisualBackground(Brush::none());
    if (!overridden.isNone()) {
        return flatOf(overridden, fallback);
    }
    return flatOf(theme.brush(style::ColorRole::Primary), fallback);
}

Rect Md3ProgressBarVisual::trackRect(const ProgressBarView& view) const {
    return Rect{view.bounds.x, view.bounds.y + (view.bounds.height - kTrackHeight) * 0.5f,
                view.bounds.width, kTrackHeight};
}

void Md3ProgressBarVisual::stateChanged(const ProgressBarView& view) {
    if (view.indeterminate != indeterminate_) {
        indeterminate_ = view.indeterminate;
        if (view.indeterminate) {
            // 循环动画的通道就是 `phase_` 自己：再开一次会替换上一段，不会两段一起跑。
            host_.animateVisual(
                anim::bind(anim::Tween<float>{anim::Timeline{.duration = kLoopDuration}, 0.0f,
                                              1.0f},
                           phase_.target())
                    .forever());
        } else {
            // 只写值不够：循环仍在队列里，下一帧会把刚清零的进度推回去。零时长动画替换
            // 同一通道上的旧播放，替换过程中旧动画不再写值（与焦点环同一个做法）。
            host_.animateVisual(anim::tween(phase_, 0.0f, anim::Duration::zero()));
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

void Md3ProgressBarVisual::paint(PaintContext& context, const ProgressBarView& view) {
    const Rect track = trackRect(view);
    if (track.width <= 0.0f) {
        return;
    }
    const float radius = kTrackHeight * 0.5f;
    const CornerRadii round = CornerRadii::uniform(radius);
    const CornerSmoothing smoothing = host_.resolveVisualSmoothing(CornerSmoothing{});

    // 轨道铺满整条可用宽度，两端是半圆，因此 0% 与 100% 都不会露出方角。
    context.drawShape(rectShape(track, round, smoothing), SolidBrush{trackColor(view)});

    const Color active = activeColor(view);
    Span span;
    if (view.indeterminate) {
        // 相位可能正好落在 1（循环走完一轮、下一帧才折回）：折一下再算，宽度不会突然
        // 变成 0 又跳回来。
        span = indeterminateSpan(std::fmod(phase_.get(), 1.0f));
    } else {
        span = Span{0.0f, fill_.get()};
    }
    const float left = track.x + track.width * span.left;
    const float width = track.width * (span.right - span.left);
    if (width > 0.0f) {
        context.drawShape(rectShape(Rect{left, track.y, width, kTrackHeight}, round, smoothing),
                          SolidBrush{active});
    }

    // 停止点：轨道末尾那颗 4 DIP 的圆点，标出"整条走到这里"。不定态不画——条一直在动，
    // 一颗不动的点会被读成故障。
    if (!view.indeterminate && view.enabled) {
        const float dotY = track.y + (kTrackHeight - kStopSize) * 0.5f;
        const Shape dot = rectShape(Rect{track.x + track.width - kStopSize, dotY, kStopSize,
                                        kStopSize},
                                    CornerRadii::uniform(kStopSize * 0.5f), smoothing);
        context.drawShape(dot, SolidBrush{active});
    }
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<ProgressBarVisual> createProgressBarVisual(VisualHost& host) {
    return std::make_unique<md3::Md3ProgressBarVisual>(host);
}

} // namespace jewel::style
