#pragma once

/// @file
/// @brief MD3 交互反馈的共用实现：状态层、按下的水波纹与焦点环脉冲。
///
/// 按钮与芯片必须给出**一模一样**的反馈：悬停/焦点蒙版的强度、水波纹的时长与径向
/// 渐变、焦点环的脉冲曲线都只有这一份实现，两个控件各自只提供"沿哪条轮廓画、用什么
/// 颜色"。复制一遍令牌数学也能让两边暂时一致，但任何一次调整都会漏掉一边。
///
/// @warning 内部接口：仅限 MD3 包内部使用。

#include <jewel/animation/animated_value.hpp>
#include <jewel/core/geometry.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/paint_context.hpp>

namespace jewel::style::md3 {

/// @brief 一个控件实例的交互反馈：锚定变量、状态差异判断与三段绘制。
///
/// 只读快照、不碰控件：什么时候通知它由控件的状态组决定，画在什么轮廓上由包决定。
/// @par 线程安全
/// 仅限 UI 线程。
class InteractionFeedback {
public:
    /// @brief 在控件提供的宿主上建立自己的锚定变量。
    /// @param[in] host 控件提供的运行环境；引用必须比本对象活得久。
    explicit InteractionFeedback(VisualHost& host);

    /// @brief 按快照与上一次的差异起过渡；重复调用必须幂等。
    ///
    /// 悬停/按下是一组，焦点是另一组：一组变了不能打断另一组正在跑的过渡。
    /// @param[in] theme 当前主题（动效时长与曲线跟着它）。
    /// @param[in] hovered 指针是否悬停。
    /// @param[in] pressed 是否被按下。
    /// @param[in] focused 是否持有键盘焦点。
    void stateChanged(const Theme& theme, bool hovered, bool pressed, bool focused);

    /// @brief 指针按下：记住按压点并从那里长出 12% 的水波纹。
    /// @param[in] position 按压点，控件本地坐标。
    void pressed(Point position);

    /// @brief 指针抬起：把波纹补到满强度再淡出。
    void released();

    /// @brief 上一次 `stateChanged()` 看到的按下状态。
    ///
    /// 需要跟着按下进度做派生效果（例如按钮的圆角形变）的实现用它判断"该不该重起
    /// 那条过渡"，不必再自己记一份。
    /// @return 按下时为 `true`。
    bool isPressed() const noexcept { return pressed_; }

    /// @brief 悬停蒙版当前的进度，0..1。
    ///
    /// 需要按悬停进度插值别的效果（例如按钮的高度层级）的实现读它。
    /// @return 悬停进度。
    float hoverProgress() const noexcept { return hover_.get(); }

    /// @brief 按下蒙版当前的进度，0..1。
    /// @return 按下进度。
    float pressProgress() const noexcept { return press_.get(); }

    /// @brief 叠悬停（8%）与焦点（12%）两层状态蒙版。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] bounds 容器轮廓：蒙版与容器同一条形状。
    /// @param[in] tint 状态层颜色（MD3 要求与标签同色）。
    void paintStateLayers(PaintContext& context, const Shape& bounds, const Color& tint) const;

    /// @brief 画水波纹：径向渐变，软边由容器轮廓自己裁掉。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] bounds 容器轮廓。
    /// @param[in] box 容器矩形，与 `pressed()` 收到的按压点同一个坐标系（控件本地），
    /// 用来算圆心与半径；控件里的子区域（例如分段按钮的一段）可以直接传它自己的矩形，
    /// 圆心会跟着搬进那一段。
    /// @param[in] tint 状态层颜色。
    void paintRipple(PaintContext& context,
                     const Shape& bounds,
                     const Rect& box,
                     const Color& tint) const;

    /// @brief 画焦点环：沿容器轮廓外扩 `offset`。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] theme 当前主题。
    /// @param[in] bounds 容器轮廓。
    /// @param[in] offset 环的中线相对轮廓的偏移，单位 DIP。
    void paintFocus(PaintContext& context,
                    const Theme& theme,
                    const Shape& bounds,
                    float offset) const;

private:
    VisualHost& host_;
    // 过渡进度：不是属性，只在绘制时被读成蒙版强度、波纹半径与焦点环宽度。
    anim::AnimatedValue<float> hover_;
    anim::AnimatedValue<float> press_;
    anim::AnimatedValue<float> focus_;
    // 水波纹的涨满与淡出是两个通道：两者时长不同，分开才能各自走完。
    anim::AnimatedValue<float> rippleProgress_;
    anim::AnimatedValue<float> rippleFade_;
    Point rippleOrigin_{};
    // 焦点环的脉冲进度：0 → 1 走过"涨到 8 DIP 再回落到 3 DIP"的整条曲线。
    anim::AnimatedValue<float> focusRing_;
    // 上一次见到的交互状态：两组各自独立，只在本组真的变了时才重起动画。
    bool hovered_ = false;
    bool pressed_ = false;
    bool focused_ = false;
};

} // namespace jewel::style::md3
