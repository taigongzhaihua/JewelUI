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
#include <numbers>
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

// 不定态的一段指示条在归一化轨道上的左右边缘。
//
// 两个边缘都从"匀速移动的中心线"加"正弦起伏的半宽"推出来，因此速度处处连续。反过来，把
// 一段循环拆成"长出来 / 右移 / 缩没"三段各自缓动，每个接缝都会把速度降回 0——眼睛看到
// 的就是一顿一顿（1.8 s 里卡三下）。宽度在首尾归零，循环接缝因此看不见。
constexpr float kCenterFrom = -0.35f;  // 起点在轨道左侧外面，此时半宽是 0
constexpr float kCenterTo = 1.35f;     // 终点在右侧外面，同样看不见
constexpr float kMaxHalfWidth = 0.28f; // 最宽时占轨道的 56%

struct Span {
    float left = 0.0f;  // 左边缘，0..1。
    float right = 0.0f; // 右边缘，0..1。
};

Span indeterminateSpan(float phase) {
    const float center = kCenterFrom + (kCenterTo - kCenterFrom) * phase;
    const float half = kMaxHalfWidth * std::sin(std::numbers::pi_v<float> * phase);
    return Span{center - half, center + half};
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
// 循环怎么走、多快都在这里，控件对此一无所知。
class Md3ProgressBarVisual final : public ProgressBarVisual {
public:
    explicit Md3ProgressBarVisual(VisualHost& host)
        : host_(host),
          fill_(host.createAnimatedValue(0.0f)),
          // 相位不从 0 起：宿主还没有时钟时循环动画根本不会被采样（`Control::animate()`
          // 跳过没有终点的动画），停在 0 就只剩一根空轨道。从四分之一程起，两条指示条
          // 正好一头一尾，静态那一帧看起来就是"在跑"。真跑起来时第一次采样就会接管。
          phase_(host.createAnimatedValue(0.25f)) {}

    float thickness(const Theme& theme) const override;
    Size measure(const ProgressBarView& view, Size available) override;
    void stateChanged(const ProgressBarView& view) override;
    void paint(PaintContext& context, const ProgressBarView& view) override;

private:
    Color activeColor(const ProgressBarView& view) const;
    Color trackColor(const ProgressBarView& view) const;
    // 轨道矩形：竖直居中，高度永远是轨道厚度。
    Rect trackRect(const ProgressBarView& view) const;
    // 起一段循环（幂等）。`stateChanged()` 与 `paint()` 都会叫它，原因见实现。
    void ensureLoop(const ProgressBarView& view);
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
            ensureLoop(view);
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

void Md3ProgressBarVisual::ensureLoop(const ProgressBarView& view) {
    (void)view;
    if (loop_.isRunning()) {
        return;
    }
    // 循环动画的通道就是 `phase_` 自己：再开一次会替换上一段，不会两段一起跑。
    loop_ = host_.animateVisual(
        anim::bind(anim::Tween<float>{anim::Timeline{.duration = kLoopDuration}, 0.0f, 1.0f},
                   phase_.target())
            .forever());
}

void Md3ProgressBarVisual::stopLoop() {
    // 只写值不够：循环仍在队列里，下一帧会把刚清零的进度推回去。零时长动画替换同一通道
    // 上的旧播放，替换过程中旧动画不再写值（与焦点环同一个做法）。
    loop_ = host_.animateVisual(anim::tween(phase_, 0.0f, anim::Duration::zero()));
}

void Md3ProgressBarVisual::paint(PaintContext& context, const ProgressBarView& view) {
    const Rect track = trackRect(view);
    if (track.width <= 0.0f) {
        return;
    }
    // 常数动画只能在这里补：控件挂载时属性先于父节点写入，那一刻树还没接上窗口，
    // `animateVisual()` 没有时钟可用——循环动画没有终点，于是被直接丢掉，而且之后没有
    // 任何状态变化会再叫一次 `stateChanged()`。画到屏幕上的第一帧一定已经有父节点，
    // 因此在这里检查一次"循环还在不在跑"，不在就补上。
    if (view.indeterminate) {
        ensureLoop(view);
    }
    const float radius = kTrackHeight * 0.5f;
    const CornerRadii round = CornerRadii::uniform(radius);
    const CornerSmoothing smoothing = host_.resolveVisualSmoothing(CornerSmoothing{});

    // 轨道铺满整条可用宽度，两端是半圆，因此 0% 与 100% 都不会露出方角。
    context.drawShape(rectShape(track, round, smoothing), SolidBrush{trackColor(view)});

    const Color active = activeColor(view);
    // 一段指示条：夹进轨道，零宽直接跳过（不定态的首尾就是这样隐形的）。
    const auto paintSpan = [&](Span span, const Color& color) {
        span.left = (std::clamp)(span.left, 0.0f, 1.0f);
        span.right = (std::clamp)(span.right, 0.0f, 1.0f);
        const float width = track.width * (span.right - span.left);
        if (width <= 0.0f) {
            return;
        }
        context.drawShape(
            rectShape(Rect{track.x + track.width * span.left, track.y, width, kTrackHeight}, round,
                      smoothing),
            SolidBrush{color});
    };
    if (view.indeterminate) {
        // 相位可能正好落在 1（循环走完一轮、下一帧才折回）：折一下再算。
        const float phase = std::fmod(phase_.get(), 1.0f);
        // 两条错开半个周期、同色：单条在循环首尾会整段消失小半秒，中间留白看起来像"又卡了
        // 一下"；错开后任何时刻都至少有一段在动。两条的中心始终相差半个周期的行程，
        // 因此永远不会叠在一起。
        paintSpan(indeterminateSpan(std::fmod(phase + 0.5f, 1.0f)), active);
        paintSpan(indeterminateSpan(phase), active);
    } else {
        paintSpan(Span{0.0f, fill_.get()}, active);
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
