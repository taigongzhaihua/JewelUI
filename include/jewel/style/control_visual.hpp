#pragma once

/// @file
/// @brief 控件外观实现的契约：绘制、度量与动画都由设计包提供，控件只转发。
///
/// 这是**开放的**接口：包实现的是普通 C++ 类，想画什么都行——不存在"外观种类"枚举，
/// 也不存在只有框架预设的几种效果。控件负责"用户做了什么、这算什么状态"，包负责
/// "长什么样、怎么动"（设计 08 §2）。
///
/// 选包发生在 CMake 配置期：`-DJEWEL_DESIGN=<pack>` 同时选中 token 表与视觉实现目标，
/// 因此换设计语言不需要改动控件代码。

#include <jewel/animation/scheduler.hpp>
#include <jewel/core/export.hpp>
#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shadow_style.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/text/text_layout.hpp>
#include <jewel/ui/paint_context.hpp>

#include <memory>
#include <string_view>

namespace jewel::style {

/// @brief 控件提供给它外观实现的运行环境。
///
/// 实现自己决定要不要用动画：用调度器启动自己的动画、值变化时叫控件重画即可。
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。
class VisualHost {
public:
    virtual ~VisualHost() = default;

    /// @brief 动画调度器；没有窗口（未上屏）时为 `nullptr`。
    /// @return 调度器指针，可为空。
    virtual anim::AnimationScheduler* visualScheduler() const = 0;

    /// @brief 让控件在下一次绘制时重画。
    ///
    /// 动画值变化后调用：控件据此加重绘标记，帧泵随即产出新的一帧。
    virtual void visualInvalidate() = 0;
};

/// @brief 按钮交给自己外观实现的输入快照。
///
/// 只有"控件知道而实现不知道"的东西：几何、文本、语义强调级别、交互状态，以及控件
/// 解析出来的**显式外观覆盖**（`background()`/`foreground()`/`border()`/`shadow()`/
/// `cornerRadii()`/`font()`）。后者必须随快照传进来：那些属性属于控件 API，包不能自己
/// 去读，否则会出现"设置了却没生效"的两套真相。
struct ButtonView {
    const Theme& theme;                    ///< 当前主题（配色、字号、形状、动效）。
    std::string_view text;                 ///< 标签文本。
    Rect bounds;                           ///< 控件本地坐标下的容器矩形。
    float dpiScale = 1.0f;                 ///< 设备像素比，用于排版与像素对齐。
    int emphasis = 0;                      ///< 语义强调级别（`Button::Variant` 的数值）。
    bool enabled = true;                   ///< 是否可用。
    bool hovered = false;                  ///< 指针是否悬停。
    bool pressed = false;                  ///< 是否被按下。
    bool focused = false;                  ///< 是否持有键盘焦点。
    Brush background;                      ///< 显式背景覆盖；空表示由包决定。
    Brush foreground;                      ///< 显式前景覆盖；空表示由包决定。
    BorderStyle border;                    ///< 显式轮廓；空表示由包决定。
    ShadowStyle shadow;                    ///< 显式阴影；空表示由包决定。
    CornerRadii cornerRadii;               ///< 显式圆角；`isEmpty()` 表示由包决定。
    CornerSmoothing cornerSmoothing;       ///< 显式圆角平滑度。
    Font font;                             ///< 显式字体；`isEmpty()` 表示由包决定。
};

/// @brief 按钮的外观实现：一个实例对应一个按钮，绘制与动画状态都在实现里。
///
/// 每个设计包必须实现它（`createButtonVisual()`），选择在编译期完成。
class ButtonVisual {
public:
    virtual ~ButtonVisual() = default;

    /// @brief 测量按钮期望的尺寸。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 期望尺寸。
    virtual Size measure(const ButtonView& view, Size available) = 0;

    /// @brief 绘制按钮。
    ///
    /// 实现自己推进动画：需要下一帧时用 `host.visualScheduler()` 起动画、值变了调
    /// `host.visualInvalidate()`。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    /// @param[in] host 控件提供的运行环境（调度器与失效重绘）。
    virtual void paint(PaintContext& context, const ButtonView& view, VisualHost& host) = 0;

    /// @brief 指针在按钮上按下（局部坐标）：需要从按点长出水波纹之类的实现自己记下。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    /// @param[in] host 控件提供的运行环境。
    virtual void pressed(const ButtonView& view, Point position, VisualHost& host) {
        (void)view;
        (void)position;
        (void)host;
    }

    /// @brief 指针在按钮上抬起。
    /// @param[in] view 输入快照。
    /// @param[in] host 控件提供的运行环境。
    virtual void released(const ButtonView& view, VisualHost& host) {
        (void)view;
        (void)host;
    }
};

/// @brief 当前设计语言包提供的按钮外观实现。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<ButtonVisual> createButtonVisual();

} // namespace jewel::style
