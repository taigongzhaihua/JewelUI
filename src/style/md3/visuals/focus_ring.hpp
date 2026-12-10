#pragma once

/// @file
/// @brief MD3 焦点环（`md.comp.focus-ring`）：MD3 包自己的画法，不是框架的规定。
///
/// 框架只跟踪"谁有焦点"，画不画、画成什么样全归设计包的视觉实现。这里之所以抽成一组
/// 函数，只是 MD3 的按钮与开关要共用同一份画法——换一个包就换一套，不需要也不应该跟
/// 框架对齐。
///
/// @warning 内部接口：仅限 MD3 包内部使用。

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/timeline.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/paint_context.hpp>

namespace jewel::style::md3 {

/// @brief 焦点环的静止宽度，单位 DIP。
inline constexpr float kFocusRingWidth = 3.0f;

/// @brief 焦点环刚出现时的脉冲峰值宽度，单位 DIP。
inline constexpr float kFocusRingActiveWidth = 8.0f;

/// @brief 脉冲宽度：进度 0→1 时先涨到峰值，再回落到静止宽度。
///
/// 曲线就是 `md-focus-ring` 的两条关键帧：前 1/4 涨、后 3/4 落。
/// @param[in] progress 出现进度 0..1；0 表示不画。
/// @return 当前的环宽（DIP）。
float focusRingWidth(float progress) noexcept;

/// @brief 焦点环"出现"的动画：把锚定变量从 0 动到 1。
///
/// 时长与曲线取主题的强调动效（MD3 的 long4），因此跟随动效缩放。
/// @param[in] theme 当前主题。
/// @param[in,out] value 焦点环进度锚定变量。
/// @return 可以直接交给 `VisualHost::animateVisual` 的动画。
anim::Animation focusRingPulse(const Theme& theme, anim::AnimatedValue<float>& value);

/// @brief 焦点环消失：立刻归零，并让还在播的"出现"动画停下。
///
/// 只写值是不够的：出现是一段几百毫秒的脉冲，若在它跑完之前失焦，那条动画仍在队列里，
/// 下一帧会把刚清零的进度又推回去，环于是留在画面上。返回值必须交给 `animateVisual()`
/// ——零时长动画替换同一通道上的旧播放，替换过程中旧动画不会再写值。
/// @param[in,out] value 焦点环进度锚定变量。
/// @return 可以直接交给 `VisualHost::animateVisual` 的零时长动画。
anim::Animation focusRingHide(anim::AnimatedValue<float>& value);

/// @brief 画焦点环：沿 `shape` 外扩 `offset` 处描一圈 `secondary`。
///
/// 环跟随的是容器**自己**的轮廓：外扩靠描边偏移表达，既不改几何也不做放大变换，
/// 距离场因此始终是解析的，边缘不会因为 CPU 展宽而发毛。
/// @param[in,out] context 目标绘制上下文。
/// @param[in] theme 当前主题。
/// @param[in] shape 容器轮廓（通常是本体，不做外扩变换）。
/// @param[in] offset 环的中线相对轮廓的偏移，单位 DIP。
/// @param[in] progress 出现进度 0..1；0 表示不画。
void paintFocusRing(PaintContext& context,
                    const Theme& theme,
                    const Shape& shape,
                    float offset,
                    float progress);

} // namespace jewel::style::md3
