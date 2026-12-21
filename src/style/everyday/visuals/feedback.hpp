#pragma once

/// @file
/// @brief Jewel Everyday 交互反馈的共用实现：状态层、水波纹与焦点环。
///
/// 按钮、芯片、列表项等控件共用同一份状态层强度、水波纹时序与焦点画法，避免同一
/// 状态在控件之间出现强度或时长分叉（设计 10 §3）。
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/animation/animated_value.hpp>
#include <jewel/core/geometry.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/paint_context.hpp>

#include "common.hpp"

namespace jewel::style::everyday::detail {

/// @brief 一个控件实例的交互反馈：锚定变量、状态差异判断与三层绘制。
///
/// 只读快照、不碰控件：何时通知由控件的状态组决定，画在什么轮廓上由包决定。
/// @par 线程安全
/// 仅限 UI 线程。
class InteractionFeedback {
public:
    /// @brief 在控件提供的宿主上建立自己的锚定变量。
    /// @param[in] host 控件提供的运行环境；引用必须比本对象活得久。
    explicit InteractionFeedback(VisualHost& host);

    /// @brief 按快照与上一次的差异起过渡；重复调用必须幂等。
    ///
    /// 悬停/按下是一组，焦点是另一组；禁用时不响应指针与焦点。
    /// @param[in] theme 当前主题。
    /// @param[in] enabled 控件是否可用。
    /// @param[in] hovered 指针是否悬停。
    /// @param[in] pressed 是否被按下。
    /// @param[in] focused 是否持有键盘焦点。
    void stateChanged(const Theme& theme, bool enabled, bool hovered, bool pressed, bool focused);

    /// @brief 指针按下：记住按压点并启动水波纹。
    /// @param[in] theme 当前主题。
    /// @param[in] position 按压点，控件本地坐标。
    void pressed(const Theme& theme, Point position);

    /// @brief 指针抬起：波纹继续扩散并在 160ms 内淡出。
    /// @param[in] theme 当前主题。
    void released(const Theme& theme);

    /// @brief 按下被取消（拖出、失去捕获或禁用）：不扩散并在 100ms 内淡出。
    /// @param[in] theme 当前主题。
    void cancelled(const Theme& theme);

    /// @brief 上一次 `stateChanged()` 看到的按下状态。
    /// @return 按下时为 `true`。
    bool isPressed() const noexcept { return pressed_; }

    /// @brief 悬停状态层当前的进度 0..1。
    /// @return 悬停进度。
    float hoverProgress() const noexcept { return hover_.get(); }

    /// @brief 按下状态层当前的进度 0..1。
    /// @return 按下进度。
    float pressProgress() const noexcept { return press_.get(); }

    /// @brief 叠悬停与按下两层状态蒙版；HC 下改为边框/反相填充。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] theme 当前主题。
    /// @param[in] shape 容器轮廓。
    /// @param[in] colors 反馈颜色组。
    void paintStateLayers(PaintContext& context,
                          const Theme& theme,
                          const Shape& shape,
                          const FeedbackColors& colors) const;

    /// @brief 画水波纹：径向渐变，按容器轮廓裁剪。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] theme 当前主题。
    /// @param[in] shape 容器轮廓。
    /// @param[in] box 目标交互区域（控件本地坐标）；按压点会被夹进这个区域。
    /// @param[in] colors 反馈颜色组；使用其中的 `ripple` 与 `solid`。
    void paintRipple(PaintContext& context,
                     const Theme& theme,
                     const Shape& shape,
                     const Rect& box,
                     const FeedbackColors& colors) const;

    /// @brief 画焦点：2 DIP 静态环立即出现，外加 100ms 淡入/淡出的光晕。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] theme 当前主题。
    /// @param[in] shape 容器轮廓。
    void paintFocus(PaintContext& context, const Theme& theme, const Shape& shape) const;

private:
    VisualHost& host_;
    anim::AnimatedValue<float> hover_;
    anim::AnimatedValue<float> press_;
    anim::AnimatedValue<float> focusGlow_;
    anim::AnimatedValue<float> rippleProgress_;
    anim::AnimatedValue<float> rippleFade_;
    Point rippleOrigin_{};
    bool hovered_ = false;
    bool pressed_ = false;
    bool focused_ = false;
    bool rippleActive_ = false;
};

} // namespace jewel::style::everyday::detail
