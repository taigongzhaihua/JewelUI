#include <jewel/style/control_visual.hpp>

#include <jewel/animation/interpolation.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <optional>

namespace jewel::style::md3 {
namespace {

// MD3 开关度量，位于 4 DIP 网格（material-web 的 md-comp-switch v0_192）：
// 轨道 52×32、outline 2 DIP；滑块未选中 16 DIP（内缩 8）、选中 24 DIP（内缩 4）、
// 按下两种状态都放大到 28 DIP；状态层是压在滑块下面的 40 DIP 圆，不铺满轨道。
constexpr float kTrackWidth = 52.0f;
constexpr float kTrackHeight = 32.0f;
// MD3 的 touch-target-size 是 48：控件本体比轨道大一圈，40 DIP 的状态层圆因此完整落在
// 控件内部（不会被控件边界切掉），命中区域也达到 48 的无障碍下限。水平方向同样留出
// `kHaloMargin`，圆在未选中时正好贴着左边缘。
constexpr float kTouchHeight = 48.0f;
constexpr float kHaloMargin = 4.0f;
constexpr float kKnobSizeOff = 16.0f;
constexpr float kKnobSizeOn = 24.0f;
constexpr float kKnobSizePressed = 28.0f;
constexpr float kKnobInsetOff = 8.0f;
constexpr float kKnobInsetOn = 4.0f;
constexpr float kOutlineWidth = 2.0f;
constexpr float kStateLayerSize = 40.0f;

// 状态层强度：md-sys-state 的 hover 8%、focus 12%、pressed 12%。
constexpr float kHoverAlpha = 0.08f;
constexpr float kFocusAlpha = 0.12f;
constexpr float kPressAlpha = 0.12f;

// MD3 禁用态：轨道 12% 中性色，未选中滑块 38% 中性色。
constexpr float kDisabledContainerAlpha = 0.12f;
constexpr float kDisabledContentAlpha = 0.38f;

// 焦点环沿轨道外扩 3.5 DIP（与按钮同一个取舍）：带宽 2..5 DIP，与轨道自己的 2 DIP
// 轮廓之间留出 1 DIP，两条边也都落在整设备像素上。水平方向会伸出控件本体 1 DIP——
// 控件不裁剪，命中与失效区域都按描边宽度扩张过，因此无碍。
constexpr float kFocusRingOffset = 3.5f;

// 画刷退化成纯色；渐变等无法比较的颜色改用中性兜底，避免绘制出错误的单色。
Color flatOf(const Brush& brush, const Color& fallback) {
    if (const std::optional<Color> flat = brush.flatColor(); flat.has_value()) {
        return *flat;
    }
    return fallback;
}

// MD3 的开关外观：轨道 + 滑块 + 滑块下面的状态层圆 + 焦点环。
//
// 选中是"值移到新的静止位置"，悬停/焦点/按下各自独立推进，因此三组状态可以同时成立、
// 互不打断。
class Md3ToggleSwitchVisual final : public ToggleSwitchVisual {
public:
    explicit Md3ToggleSwitchVisual(VisualHost& host)
        : host_(host),
          hover_(host.createAnimatedValue(0.0f)),
          press_(host.createAnimatedValue(0.0f)),
          focus_(host.createAnimatedValue(0.0f)),
          on_(host.createAnimatedValue(0.0f)),
          focusRing_(host.createAnimatedValue(0.0f)) {}

    Size measure(const ToggleSwitchView& view, Size available) override;
    Shape surface(const ToggleSwitchView& view) const override;
    void stateChanged(const ToggleSwitchView& view) override;
    void paint(PaintContext& context, const ToggleSwitchView& view) override;

private:
    // 轨道矩形（控件本地坐标）：控件本体 = 轨道 + 每边 `kHaloMargin` + 上下给状态层留的余量。
    Rect trackRect(const ToggleSwitchView& view) const;
    Shape trackShape(const ToggleSwitchView& view) const;
    Shape knobShape(const ToggleSwitchView& view) const;
    // 滑块的静止圆心与当前直径；状态层圆与滑块都以这个圆心为中心。
    float knobCenterX(const ToggleSwitchView& view) const;
    float knobSize() const;
    // 轨道与滑块的当前颜色：由选中进度在两端角色之间插值。
    Color trackColor(const ToggleSwitchView& view) const;
    Color knobColor(const ToggleSwitchView& view) const;
    // 状态层（滑块下面的圆）的强度。
    float stateLayerOpacity() const;

    VisualHost& host_;
    // 过渡进度：不是属性，只在绘制时被读。
    anim::AnimatedValue<float> hover_;
    anim::AnimatedValue<float> press_;
    anim::AnimatedValue<float> focus_;
    anim::AnimatedValue<float> on_;
    // 焦点环的脉冲进度：与 `focus_` 分开，因为环只做"出现"、失焦直接消失（与按钮一致）。
    anim::AnimatedValue<float> focusRing_;
    // 上一次见到的状态：三组各自独立，只在本组真的变了时才重起动画。
    bool hovered_ = false;
    bool pressed_ = false;
    bool focused_ = false;
    bool checked_ = false;
};

Rect Md3ToggleSwitchVisual::trackRect(const ToggleSwitchView& view) const {
    const Rect bounds = view.bounds;
    // 控件本体比轨道大一圈：上下留给 40 DIP 的状态层圆（48 的触摸目标），左右各留
    // `kHaloMargin`，圆在未选中时正好贴着控件左边缘，不会被边界切掉。
    const float height = (std::min)(kTrackHeight, bounds.height);
    const float width = (std::max)(bounds.width - 2.0f * kHaloMargin, 0.0f);
    return Rect{kHaloMargin, (bounds.height - height) * 0.5f, width, height};
}

Shape Md3ToggleSwitchVisual::trackShape(const ToggleSwitchView& view) const {
    const Rect track = trackRect(view);
    const float radius =
        view.theme.cornerRadius(style::ShapeScale::Full, (std::min)(track.width, track.height));
    return rectShape(track, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

float Md3ToggleSwitchVisual::knobCenterX(const ToggleSwitchView& view) const {
    const Rect track = trackRect(view);
    // 圆心先按"静止尺寸"在两端之间插值（未选中 8+8、选中 4+12），再按尺寸向两侧各扩半径：
    // 因此放大以圆心为锚，位置与尺寸互不干扰。
    const float centerOff = track.x + kKnobInsetOff + kKnobSizeOff * 0.5f;
    const float centerOn =
        (std::max)(track.x + track.width - kKnobInsetOn - kKnobSizeOn * 0.5f, centerOff);
    return centerOff + (centerOn - centerOff) * on_.get();
}

float Md3ToggleSwitchVisual::knobSize() const {
    const float resting = kKnobSizeOff + (kKnobSizeOn - kKnobSizeOff) * on_.get();
    // 按下时两种状态都放大到同一个直径，因此未选中长得更多（16 → 28，选中只有 24 → 28）。
    return resting + (kKnobSizePressed - resting) * press_.get();
}

Shape Md3ToggleSwitchVisual::knobShape(const ToggleSwitchView& view) const {
    const float size = knobSize();
    const float centerX = knobCenterX(view);
    const float y = (view.bounds.height - size) * 0.5f;
    return rectShape(Rect{centerX - size * 0.5f, y, size, size},
                     CornerRadii::uniform(size * 0.5f),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Color Md3ToggleSwitchVisual::trackColor(const ToggleSwitchView& view) const {
    const Theme& theme = view.theme;
    const Color fallback = theme.color(style::ColorRole::OnSurface);
    const Color off = flatOf(
        host_.resolveVisualBackground(theme.brush(style::ColorRole::SurfaceContainerHighest)),
        fallback);
    const Color on = flatOf(host_.resolveVisualBackground(theme.brush(style::ColorRole::Primary)),
                            fallback);
    return anim::Lerp<Color>{}(off, on, on_.get());
}

Color Md3ToggleSwitchVisual::knobColor(const ToggleSwitchView& view) const {
    const Theme& theme = view.theme;
    const Color fallback = theme.color(style::ColorRole::OnSurface);
    // 显式前景覆盖就是滑块的颜色，交互时不再改色。传空令牌即"只要显式覆盖"。
    const Brush overridden = host_.resolveVisualForeground(Brush::none());
    if (!overridden.isNone()) {
        return flatOf(overridden, fallback);
    }
    // 交互中滑块换成"活动色"：未选中 on-surface-variant、选中 primary-container（MD3 的
    // *-hover/focus/pressed-handle-color，三者同色，因此取最强的那一个插值）。
    const float active = (std::max)({hover_.get(), focus_.get(), press_.get()});
    const Color idleOff = flatOf(theme.brush(style::ColorRole::Outline), fallback);
    const Color activeOff = flatOf(theme.brush(style::ColorRole::OnSurfaceVariant), fallback);
    const Color idleOn = flatOf(theme.brush(style::ColorRole::OnPrimary), fallback);
    const Color activeOn = flatOf(theme.brush(style::ColorRole::PrimaryContainer), fallback);
    const Color off = anim::Lerp<Color>{}(idleOff, activeOff, active);
    const Color on = anim::Lerp<Color>{}(idleOn, activeOn, active);
    return anim::Lerp<Color>{}(off, on, on_.get());
}

float Md3ToggleSwitchVisual::stateLayerOpacity() const {
    // 三层取最大值而不是相加：按下的同时必然悬停，相加会画出 MD3 里没有的深色。
    return (std::max)({kHoverAlpha * hover_.get(), kFocusAlpha * focus_.get(),
                       kPressAlpha * press_.get()});
}

Size Md3ToggleSwitchVisual::measure(const ToggleSwitchView& view, Size available) {
    (void)view;
    (void)available;
    return Size{kTrackWidth + 2.0f * kHaloMargin, kTouchHeight};
}

Shape Md3ToggleSwitchVisual::surface(const ToggleSwitchView& view) const {
    // 命中区域是 48 DIP 的触摸目标（控件边界），不是只有 32 DIP 高的轨道。
    return rectShape(view.bounds, CornerRadii{});
}

void Md3ToggleSwitchVisual::stateChanged(const ToggleSwitchView& view) {
    // 三组状态各自独立：只有本组真的变了才重起动画。
    if (view.hovered != hovered_ || view.pressed != pressed_) {
        hovered_ = view.hovered;
        pressed_ = view.pressed;
        // 淡入用标准减速、淡出用标准加速（设计 08 §5.5）；时长随主题的动效缩放。
        const bool normal = !view.hovered && !view.pressed;
        const style::MotionToken token = normal ? style::MotionToken::StandardAccelerate
                                                : style::MotionToken::StandardDecelerate;
        const detail::AnimMotion motion = detail::motionOf(view.theme, token);
        host_.animateVisual(
            anim::tween(hover_, view.hovered ? 1.0f : 0.0f, motion.duration, motion.easing));
        host_.animateVisual(
            anim::tween(press_, view.pressed ? 1.0f : 0.0f, motion.duration, motion.easing));
    }
    if (view.focused != focused_) {
        focused_ = view.focused;
        const style::MotionToken token = view.focused ? style::MotionToken::StandardDecelerate
                                                      : style::MotionToken::StandardAccelerate;
        const detail::AnimMotion motion = detail::motionOf(view.theme, token);
        host_.animateVisual(
            anim::tween(focus_, view.focused ? 1.0f : 0.0f, motion.duration, motion.easing));
        // 焦点环与按钮同一套：只做"出现"，失焦直接消失。
        if (view.focused) {
            host_.animateVisual(detail::md3FocusRingPulse(view.theme, focusRing_));
        } else {
            host_.animateVisual(detail::md3FocusRingHide(focusRing_));
        }
    }
    if (view.checked != checked_) {
        checked_ = view.checked;
        // 选中是"值移到新的静止位置"，两个方向都用标准减速，手感对称。
        const detail::AnimMotion motion =
            detail::motionOf(view.theme, style::MotionToken::StandardDecelerate);
        host_.animateVisual(
            anim::tween(on_, view.checked ? 1.0f : 0.0f, motion.duration, motion.easing));
    }
}

void Md3ToggleSwitchVisual::paint(PaintContext& context, const ToggleSwitchView& view) {
    const Theme& theme = view.theme;
    const Shape track = trackShape(view);
    const float on = on_.get();

    if (!view.enabled) {
        // 禁用：轨道是 12% 的中性色；未选中滑块 38% 中性色，选中滑块是实心 surface
        // （MD3 的 disabled-selected-handle 不降透明度）。
        context.drawShape(
            track, SolidBrush{theme.color(style::ColorRole::OnSurface)
                                  .withAlpha(kDisabledContainerAlpha)});
        const Color knob = on >= 0.5f ? theme.color(style::ColorRole::Surface)
                                      : theme.color(style::ColorRole::OnSurface)
                                            .withAlpha(kDisabledContentAlpha);
        context.drawShape(knobShape(view), SolidBrush{knob});
        return;
    }

    // 轨道只跟选中状态有关：MD3 的 hover/focus/pressed 轨道色与静止态相同。
    context.drawShape(track, SolidBrush{trackColor(view)});
    // 未选中的描边随选中进度淡出：开状态没有轮廓。
    BorderStyle outline;
    for (const BorderEdge edge :
         {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom, BorderEdge::Left}) {
        EdgeStroke& target = outline.edge(edge);
        target.width = kOutlineWidth;
        target.brush = theme.brush(style::ColorRole::Outline).withOpacity(1.0f - on);
    }
    const BorderStyle border = host_.resolveVisualBorder(outline);
    if (on < 1.0f && !border.isEmpty()) {
        context.drawBorder(track, border);
    }
    // 状态层是滑块下面的 40 DIP 圆（MD3 的 state-layer-size/shape），不铺满轨道：颜色按
    // 选中状态取 on-surface/primary，强度取当前交互状态的目标值（取最大，不叠加）。
    const float layer = stateLayerOpacity();
    if (layer > 0.0f) {
        const float centerX = knobCenterX(view);
        const float centerY = view.bounds.height * 0.5f;
        const float radius = kStateLayerSize * 0.5f;
        const Shape halo =
            rectShape(Rect{centerX - radius, centerY - radius, kStateLayerSize, kStateLayerSize},
                      CornerRadii::uniform(radius), CornerSmoothing{});
        const Color color = anim::Lerp<Color>{}(theme.color(style::ColorRole::OnSurface),
                                                theme.color(style::ColorRole::Primary), on);
        context.drawShape(halo, SolidBrush{color.withAlpha(layer)});
    }
    // MD3 焦点环：沿轨道外扩，环跟随的是轨道那一条轮廓（与按钮同一份实现）。
    detail::paintMd3FocusRing(context, theme, track, kFocusRingOffset, focusRing_.get());
    context.drawShape(knobShape(view), SolidBrush{knobColor(view)});
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<ToggleSwitchVisual> createToggleSwitchVisual(VisualHost& host) {
    return std::make_unique<md3::Md3ToggleSwitchVisual>(host);
}

} // namespace jewel::style
