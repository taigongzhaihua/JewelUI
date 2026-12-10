#pragma once

/// @file
/// @brief 交互控件共用的绘制辅助。
///
/// 集中解析主题前景色、画 MD3 焦点环与换算动效 token，避免每个控件各自推导。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/easing.hpp>
#include <jewel/animation/timeline.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/style/motion_spec.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/paint_context.hpp>

#include <chrono>

/// @brief 控件绘制的内部实现细节
namespace jewel::detail {

/// @brief 控件实际用于绘制的前景色
///
/// 显式画刷优先；没有显式画刷时取当前主题中该角色的画刷。
/// @param[in] explicitBrush 显式画刷，可为空。
/// @param[in] theme 当前主题。
/// @param[in] role 前景角色。
/// @return 用于绘制的画刷。
inline Brush resolveForeground(const Brush& explicitBrush,
                               const Theme& theme,
                               style::ColorRole role) {
    return explicitBrush.isNone() ? theme.brush(role) : explicitBrush;
}

/// @brief MD3 焦点环（`md.comp.focus-ring`）的静止宽度。
inline constexpr float kMd3FocusRingWidth = 3.0f;

/// @brief 焦点环刚出现时的脉冲峰值宽度。
inline constexpr float kMd3FocusRingActiveWidth = 8.0f;

/// @brief 焦点环的脉冲宽度：进度 0→1 时先涨到峰值，再回落到静止宽度。
///
/// 曲线就是 `md-focus-ring` 的两条关键帧：前 1/4 涨、后 3/4 落。
/// @param[in] progress 出现进度 0..1；0 表示不画。
/// @return 当前的环宽（DIP）。
float md3FocusRingWidth(float progress) noexcept;

/// @brief 焦点环"出现"的动画：把锚定变量从 0 动到 1。
///
/// 时长与曲线取主题的强调动效（MD3 的 long4），因此跟随动效缩放。
/// @param[in] theme 当前主题。
/// @param[in,out] value 焦点环进度锚定变量。
/// @return 可以直接交给 `Control::animate` 的动画。
anim::Animation md3FocusRingPulse(const Theme& theme, anim::AnimatedValue<float>& value);

/// @brief 焦点环消失：立刻归零，并让还在播的"出现"动画停下。
///
/// 只写值是不够的：`md-focus-ring` 的出现是一段几百毫秒的脉冲，若在它跑完之前失焦，
/// 那条动画仍在队列里，下一帧会把刚清零的进度又推回去，环于是留在画面上。
/// 返回值必须交给 `Control::animate`——零时长动画替换同一通道上的旧播放，替换过程中
/// 旧动画不会再写值。
/// @param[in,out] value 焦点环进度锚定变量。
/// @return 可以直接交给 `Control::animate` 的零时长动画。
anim::Animation md3FocusRingHide(anim::AnimatedValue<float>& value);

/// @brief 画 MD3 焦点环：沿 `shape` 外扩 `offset` 处描一圈 `secondary`。
///
/// 环跟随的是容器**自己**的轮廓：外扩靠描边偏移表达，既不改几何也不做放大变换，
/// 距离场因此始终是解析的，边缘不会因为 CPU 展宽而发毛。
/// @param[in,out] context 目标绘制上下文。
/// @param[in] theme 当前主题。
/// @param[in] shape 容器轮廓（通常是本体，不做外扩变换）。
/// @param[in] offset 环的中线相对轮廓的偏移，单位 DIP。
/// @param[in] progress 出现进度 0..1；0 表示不画。
void paintMd3FocusRing(PaintContext& context,
                       const Theme& theme,
                       const Shape& shape,
                       float offset,
                       float progress);

/// @brief 一次过渡的时长与曲线。
struct AnimMotion {
    anim::Duration duration; ///< 时长；设计包关闭动效时为 0。
    anim::Easing easing;     ///< 缓动曲线。
};

/// @brief 把设计包的动效 token 转成动画系统能用的时长与曲线。
///
/// 时长已经带上 `Theme::motionScale()`：减弱动效时缩短到 0，动画随即瞬时落值。
/// @param[in] theme 当前主题。
/// @param[in] token 动效 token。
/// @return 时长与曲线。
inline AnimMotion motionOf(const Theme& theme, style::MotionToken token) {
    const style::MotionSpec spec = theme.motion(token);
    return AnimMotion{std::chrono::duration_cast<anim::Duration>(spec.duration),
                      anim::Easing{spec.easing.x1, spec.easing.y1, spec.easing.x2, spec.easing.y2}};
}

} // namespace jewel::detail
