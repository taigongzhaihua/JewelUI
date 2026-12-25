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

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/animation_handle.hpp>
#include <jewel/animation/timeline.hpp>
#include <jewel/core/export.hpp>
#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/shadow_style.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/style/standard_icons.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/text/text_layout.hpp>
#include <jewel/ui/controls/dialog_action.hpp>
#include <jewel/ui/controls/menu_types.hpp>
#include <jewel/ui/paint_context.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace jewel::style {

/// @brief 控件提供给它外观实现的运行环境。
///
/// 外观表达式（`background()`、`foreground()`、`border()`、`shadow()`、`cornerRadii()`、
/// `cornerSmoothing()`、`font()`）是控件 API，合并规则也只应存在一处，因此实现不直接读
/// 它们，而是给出自己的令牌、由控件按令牌合并——否则会出现"设置了却没生效"的两套真相。
/// 动画同理：实现用 `animate()` 与 `animatedValue()` 建自己的过渡，播放句柄由控件保管。
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。
class VisualHost {
public:
    /// @brief 析构；实现在控件析构前就被销毁，因此不必处理宿主先走的情况。
    virtual ~VisualHost() = default;

    /// @brief 播放一段动画；播放句柄由控件保管，实现不必自己留。
    ///
    /// 同一通道上的新动画会替换旧的，因此实现可以在每次状态变化时放心重发。
    /// @param[in] animation 动画。
    /// @return 播放句柄；控件没有时钟时立刻落到终点。
    virtual anim::AnimationHandle animateVisual(anim::Animation animation) = 0;

    /// @brief 新建一块"值一变就重绘"的锚定变量。
    ///
    /// 实现把返回值声明成成员，过渡进度就归实现自己所有：控件只负责在值变化后重画。
    /// @param[in] initial 初始值。
    /// @return 锚定变量。
    virtual anim::AnimatedValue<float> createAnimatedValue(float initial) = 0;

    /// @brief 按令牌合并显式背景。
    /// @param[in] tokenFill 实现自己的背景令牌。
    /// @return 实际使用的背景。
    virtual Brush resolveVisualBackground(const Brush& tokenFill) const = 0;

    /// @brief 按令牌合并显式前景。
    /// @param[in] tokenForeground 实现自己的前景令牌。
    /// @return 实际使用的前景。
    virtual Brush resolveVisualForeground(const Brush& tokenForeground) const = 0;

    /// @brief 按令牌合并显式轮廓。
    /// @param[in] tokenBorder 实现自己的轮廓令牌。
    /// @return 实际使用的轮廓。
    virtual BorderStyle resolveVisualBorder(const BorderStyle& tokenBorder) const = 0;

    /// @brief 按令牌合并显式阴影。
    /// @param[in] tokenShadow 实现自己的阴影令牌。
    /// @return 实际使用的阴影。
    virtual ShadowStyle resolveVisualShadow(const ShadowStyle& tokenShadow) const = 0;

    /// @brief 按令牌合并显式圆角。
    /// @param[in] tokenCorners 实现自己的圆角令牌。
    /// @return 实际使用的圆角。
    virtual CornerRadii resolveVisualCorners(const CornerRadii& tokenCorners) const = 0;

    /// @brief 按令牌合并显式圆角平滑度。
    /// @param[in] tokenSmoothing 实现自己的平滑度令牌。
    /// @return 实际使用的平滑度。
    virtual CornerSmoothing resolveVisualSmoothing(const CornerSmoothing& tokenSmoothing) const = 0;

    /// @brief 按令牌合并显式字体（含家族/字号/字重的逐项覆盖）。
    /// @param[in] tokenFont 实现自己的字体令牌。
    /// @return 实际使用的字体。
    virtual Font resolveVisualFont(const Font& tokenFont) const = 0;
};

/// @brief 覆盖按钮变体自带配色的令牌表。
///
/// 只有"容器、内容、轮廓该用哪几个令牌"能被覆盖；状态层、水波纹、焦点环、按压变形仍然
/// 由 `ButtonVisual` 自己按这套配色算。图标按钮用它带上 MD3 图标按钮的令牌表（未选中/
/// 选中两套），却不必再写一份绘制——按钮的反馈怎么变，图标按钮就怎么变。空的可选项表示
/// "这一项不画"（例如没有容器、没有轮廓），而不是"按变体取"。
struct ButtonPalette {
    std::optional<ColorRole> container; ///< 容器令牌；空表示没有容器（透明）。
    ColorRole content = ColorRole::Primary; ///< 内容（标签/图标）令牌；状态层也用它。
    std::optional<ColorRole> border;    ///< 轮廓令牌；空表示不画轮廓。
};

/// @brief 按钮交给自己外观实现的输入快照。
///
/// 只有"控件知道而实现不知道"的东西：几何、文本、语义强调级别与交互状态。外观令牌与
/// 显式覆盖的合并不在这里——那是 `VisualHost` 的职责。
struct ButtonView {
    const Theme& theme;      ///< 当前主题（配色、字号、形状、动效）。
    std::string_view text;   ///< 标签文本。
    Rect bounds;             ///< 控件本地坐标下的容器矩形。
    Rect contentBounds;      ///< 控件本地坐标下的内边距盒，标签摆在它里面。
    float dpiScale = 1.0f;   ///< 设备像素比，用于排版与像素对齐。
    std::string_view variant; ///< 外观样式名；空表示用包的默认样式。
    bool enabled = true;     ///< 是否可用。
    bool hovered = false;    ///< 指针是否悬停。
    bool pressed = false;    ///< 是否被按下。
    bool focused = false;    ///< 是否持有键盘焦点。
    /// @brief 配色覆盖；为空表示完全按 `variant` 取（普通按钮如此）。
    ///
    /// 派生控件（图标按钮）用它带上自己的令牌表，共用绘制却不必共用配色。
    std::optional<ButtonPalette> palette;
};

/// @brief 按钮的外观实现：一个实例对应一个按钮，绘制与动画状态都在实现里。
///
/// 每个设计包必须实现它（`createButtonVisual()`），选择在编译期完成。
class ButtonVisual {
public:
    /// @brief 析构；实现可以在析构时释放自己的动画状态。
    virtual ~ButtonVisual() = default;

    /// @brief 测量按钮期望的尺寸（含实现自己的内边距）。
    /// @param[in] view 输入快照。
    /// @param[in] available 内边距盒的可用尺寸，宽高可能为无穷。
    /// @param[in] content 已测量的子元素尺寸；没有 `content()` 时为空。
    /// @return 期望尺寸。
    virtual Size measure(const ButtonView& view,
                         Size available,
                         std::optional<Size> content) = 0;

    /// @brief 容器轮廓：命中范围与祖先裁剪要用它。
    ///
    /// 轮廓随实现自己的动画变化时（例如按压缩放或圆角变形），命中范围也跟着变。
    /// @param[in] view 输入快照。
    /// @return 容器形状；空形状表示整块矩形。
    virtual Shape surface(const ButtonView& view) const = 0;

    /// @brief 交互状态变化：实现在这里决定"该动到哪儿、用多长"。
    ///
    /// 控件只在状态真的变了以后调用它，因此实现可以按快照里的 `hovered`/`pressed`/
    /// `focused` 与上一次的差异各自动画；重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const ButtonView& view) = 0;

    /// @brief 绘制按钮。实现只读状态，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const ButtonView& view) = 0;

    /// @brief 指针在按钮上按下。
    ///
    /// 实现如果要做"从按点长出来"的反馈（例如水波纹），就在这里自己记下这个点。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void pressed(const ButtonView& view, Point position) {
        (void)view;
        (void)position;
    }

    /// @brief 指针在按钮上抬起。
    /// @param[in] view 输入快照。
    virtual void released(const ButtonView& view) { (void)view; }

    /// @brief 标签使用的单色。
    ///
    /// 控件要给非文本内容上色时（图标按钮把图标染成"当前标签色"）读这里，因此派生控件
    /// 不必再抄一份配色表：包换配色，图标跟着换。默认取 `OnSurface`。
    /// @param[in] view 输入快照。
    /// @return 当前样式、当前状态下的标签颜色。
    virtual Color contentColor(const ButtonView& view) const {
        return view.theme.color(style::ColorRole::OnSurface);
    }
};

/// @brief 当前设计语言包提供的按钮外观实现。
/// @param[in] host 控件提供的运行环境；实现可以保存引用，控件保证它活得更久。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<ButtonVisual> createButtonVisual(VisualHost& host);

/// @brief 切换按钮交给自己外观实现的输入快照。
///
/// 与 `ButtonView` 是同一套字段，只多一个"现在是否选中"。单独一个结构体（而不是给
/// `ButtonView` 加字段）是刻意的：普通按钮没有勾选状态，加了字段等于让每个包的每个按钮
/// 实现都去处理一个对它不可能成立的状态，也会让"按钮的外观契约"随派生控件一起变。
struct ToggleButtonView {
    const Theme& theme;       ///< 当前主题（配色、字号、形状、动效）。
    std::string_view text;    ///< 标签文本。
    Rect bounds;              ///< 控件本地坐标下的容器矩形。
    Rect contentBounds;       ///< 控件本地坐标下的内边距盒，标签摆在它里面。
    float dpiScale = 1.0f;    ///< 设备像素比，用于排版与像素对齐。
    std::string_view variant; ///< 外观样式名；空表示用包的默认样式。
    bool enabled = true;      ///< 是否可用。
    bool hovered = false;     ///< 指针是否悬停。
    bool pressed = false;     ///< 是否被按下。
    bool focused = false;     ///< 是否持有键盘焦点。
    bool checked = false;     ///< 是否选中：容器、轮廓与标签换成另一套令牌。
};

/// @brief 切换按钮的外观实现：分工与 `ButtonVisual` 完全一样，只是多读一个勾选状态。
///
/// 每个设计包必须实现它（`createToggleButtonVisual()`），选择在编译期完成。
class ToggleButtonVisual {
public:
    /// @brief 析构；实现可以在析构时释放自己的动画状态。
    virtual ~ToggleButtonVisual() = default;

    /// @brief 测量切换按钮期望的尺寸（含实现自己的内边距）。
    /// @param[in] view 输入快照。
    /// @param[in] available 内边距盒的可用尺寸，宽高可能为无穷。
    /// @param[in] content 已测量的子元素尺寸；没有 `content()` 时为空。
    /// @return 期望尺寸。
    virtual Size measure(const ToggleButtonView& view,
                         Size available,
                         std::optional<Size> content) = 0;

    /// @brief 容器轮廓：命中范围与祖先裁剪要用它。
    ///
    /// 轮廓随实现自己的动画变化时（例如按压缩放或圆角变形），命中范围也跟着变。
    /// @param[in] view 输入快照。
    /// @return 容器形状；空形状表示整块矩形。
    virtual Shape surface(const ToggleButtonView& view) const = 0;

    /// @brief 交互或勾选状态变化：实现在这里决定"该动到哪儿、用多长"。
    ///
    /// 控件只在状态真的变了以后调用它，因此实现可以按快照与上一次的差异各自动画；重复
    /// 调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const ToggleButtonView& view) = 0;

    /// @brief 绘制切换按钮。实现只读状态，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const ToggleButtonView& view) = 0;

    /// @brief 指针在控件上按下。
    ///
    /// 实现如果要做"从按点长出来"的反馈（例如水波纹），就在这里自己记下这个点。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void pressed(const ToggleButtonView& view, Point position) {
        (void)view;
        (void)position;
    }

    /// @brief 指针在控件上抬起。
    /// @param[in] view 输入快照。
    virtual void released(const ToggleButtonView& view) { (void)view; }
};

/// @brief 当前设计语言包提供的切换按钮外观实现。
/// @param[in] host 控件提供的运行环境；实现可以保存引用，控件保证它活得更久。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<ToggleButtonVisual> createToggleButtonVisual(VisualHost& host);

/// @brief 图标按钮交给自己外观实现的输入快照。
///
/// 与 `ButtonView` 是同一套字段，去掉文本、多出形状名与勾选状态：内容是一个挂载的子
/// 元素（通常是 `VectorImage`），外观实现只画容器、状态层与轮廓，图标由子元素自己画。
struct IconButtonView {
    const Theme& theme;       ///< 当前主题（配色、字号、形状、动效）。
    Rect bounds;              ///< 控件本地坐标下的容器矩形。
    Rect contentBounds;       ///< 控件本地坐标下的内边距盒，图标摆在它里面。
    float dpiScale = 1.0f;    ///< 设备像素比，用于像素对齐。
    std::string_view variant; ///< 外观样式名；空表示用包的默认样式。
    bool enabled = true;      ///< 是否可用。
    bool hovered = false;     ///< 指针是否悬停。
    bool pressed = false;     ///< 是否被按下。
    bool focused = false;     ///< 是否持有键盘焦点。
    bool checked = false;     ///< 是否选中：容器、轮廓与图标色换成另一套令牌。
};

/// @brief 图标按钮的外观实现：容器、状态层、水波纹与焦点环归实现，图标由子元素自绘。
///
/// 每个设计包必须实现它（`createIconButtonVisual()`），选择在编译期完成。MD3 的实现
/// **整体转发给按钮视觉**——图标按钮就是"没有标签、内容是图标的按钮"，因此反馈与按钮
/// 逐值相同，不会出现"图标按钮按下去没反应、按钮有"这类分叉。
class IconButtonVisual {
public:
    /// @brief 析构；实现可以在析构时释放自己的动画状态。
    virtual ~IconButtonVisual() = default;

    /// @brief 测量图标按钮期望的尺寸（含实现自己的内边距与最小尺寸）。
    /// @param[in] view 输入快照。
    /// @param[in] available 内边距盒的可用尺寸，宽高可能为无穷。
    /// @param[in] content 已测量的子元素尺寸；没有挂载图标时为空。
    /// @return 期望尺寸。
    virtual Size measure(const IconButtonView& view,
                         Size available,
                         std::optional<Size> content) = 0;

    /// @brief 容器轮廓：命中范围与祖先裁剪要用它。
    /// @param[in] view 输入快照。
    /// @return 容器形状；空形状表示整块矩形。
    virtual Shape surface(const IconButtonView& view) const = 0;

    /// @brief 交互或勾选状态变化：实现在这里决定"该动到哪儿、用多长"。
    ///
    /// 控件只在状态真的变了以后调用它，因此实现可以按快照与上一次的差异各自动画；重复
    /// 调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const IconButtonView& view) = 0;

    /// @brief 绘制容器、状态层、水波纹、轮廓与焦点环；图标由子元素自己画。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const IconButtonView& view) = 0;

    /// @brief 指针在控件上按下。
    ///
    /// 实现如果要做"从按点长出来"的反馈（例如水波纹），就在这里自己记下这个点。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void pressed(const IconButtonView& view, Point position) {
        (void)view;
        (void)position;
    }

    /// @brief 指针在控件上抬起。
    /// @param[in] view 输入快照。
    virtual void released(const IconButtonView& view) { (void)view; }

    /// @brief 图标实际该用的颜色。
    ///
    /// 图标是挂载的子元素、由它自己绘制，控件拿不到实现的画刷，因此实现直接给出颜色：
    /// 控件在绘制前把它写进 `VectorImage` 的调色板 `currentColor`（禁用时的 38% 也算在
    /// 这里）。MD3 要求状态层与图标同色，因此它同时也是状态层颜色。
    /// @param[in] view 输入快照。
    /// @return 图标颜色。
    virtual Color iconColor(const IconButtonView& view) const = 0;
};

/// @brief 当前设计语言包提供的图标按钮外观实现。
/// @param[in] host 控件提供的运行环境；实现可以保存引用，控件保证它活得更久。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<IconButtonVisual> createIconButtonVisual(VisualHost& host);

/// @brief 开关交给自己外观实现的输入快照。
///
/// 与 `ButtonView` 同一套思路：只有控件知道的东西，没有令牌、没有覆盖。
struct ToggleSwitchView {
    const Theme& theme;    ///< 当前主题。
    Rect bounds;             ///< 控件本地坐标下的边界；实现自己的余量都画在里面。
    float dpiScale = 1.0f; ///< 设备像素比。
    bool enabled = true;   ///< 是否可用。
    bool hovered = false;  ///< 指针是否悬停。
    bool pressed = false;  ///< 是否被按下。
    bool focused = false;  ///< 是否持有键盘焦点。
    bool checked = false;  ///< 目标选中状态；实现自己负责过渡到它。
};

/// @brief 开关的外观实现：长什么样、怎么动全在实现里。
///
/// 交互语义（点击/空格切换、勾选状态、回调）留在控件，外观全在包里。
class ToggleSwitchVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~ToggleSwitchVisual() = default;

    /// @brief 测量开关期望的尺寸。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 期望尺寸。
    virtual Size measure(const ToggleSwitchView& view, Size available) = 0;

    /// @brief 命中区域：开关是 48 DIP 的触摸目标，因此通常就是控件边界。
    /// @param[in] view 输入快照。
    /// @return 用于命中测试的形状。
    virtual Shape surface(const ToggleSwitchView& view) const = 0;

    /// @brief 交互或勾选状态变化：实现在这里起自己的过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const ToggleSwitchView& view) = 0;

    /// @brief 绘制开关。实现只读状态，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const ToggleSwitchView& view) = 0;
};

/// @brief 当前设计语言包提供的开关外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<ToggleSwitchVisual> createToggleSwitchVisual(VisualHost& host);

/// @brief 复选框交给自己外观实现的输入快照。
///
/// 勾选语义（两态/三态、点击与空格的切换规则）留在控件；方框、对勾、状态层与标签的
/// 排版口径都在包里，因此这里只说"现在是哪个勾选状态、被怎么按着"。
struct CheckBoxView {
    const Theme& theme;        ///< 当前主题。
    Rect bounds;               ///< 控件本地坐标下的边界，已经包含标签。
    float dpiScale = 1.0f;     ///< 设备像素比。
    bool enabled = true;       ///< 是否可用。
    bool hovered = false;      ///< 指针是否悬停。
    bool pressed = false;      ///< 是否被按下。
    bool focused = false;      ///< 是否持有键盘焦点。
    bool checked = false;      ///< 已勾选。
    bool indeterminate = false; ///< 不确定态：填满方框但画横杠。
};

/// @brief 复选框的外观实现：方框、勾选标记、状态层与标签的样式和画法。
///
/// 控件负责排版标签（它要缓存行布局），实现负责"用什么字、留多少空、怎么画"。
class CheckBoxVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~CheckBoxVisual() = default;

    /// @brief 标签文字的基础样式：字体、行高、字距默认值与文字色。
    /// @param[in] view 输入快照。
    /// @return 交给控件排版用的样式。
    virtual TextStyle labelStyle(const CheckBoxView& view) const = 0;

    /// @brief 方框一侧占掉的横向空间，含状态层与标签前的间隙。
    ///
    /// 控件按它给标签分配宽度，因此这个值必须与 `paint()` 里的实际排版一致。
    /// @param[in] view 输入快照。
    /// @return 横向占用，单位 DIP。
    virtual float leadingWidth(const CheckBoxView& view) const = 0;

    /// @brief 测量复选框期望的尺寸。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @param[in] labelSize 控件排好的标签尺寸。
    /// @return 期望尺寸。
    virtual Size measure(const CheckBoxView& view, Size available, Size labelSize) = 0;

    /// @brief 命中区域：复选框通常整行可点，因此通常就是控件边界。
    /// @param[in] view 输入快照。
    /// @return 用于命中测试的形状。
    virtual Shape surface(const CheckBoxView& view) const = 0;

    /// @brief 交互或勾选状态变化：实现在这里起自己的过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const CheckBoxView& view) = 0;

    /// @brief 绘制方框与标签。实现只读状态，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    /// @param[in] label 控件已经排好的标签布局。
    virtual void paint(PaintContext& context,
                       const CheckBoxView& view,
                       const TextLayout& label) = 0;
};

/// @brief 当前设计语言包提供的复选框外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<CheckBoxVisual> createCheckBoxVisual(VisualHost& host);

/// @brief 单选按钮交给自己外观实现的输入快照。
///
/// 分组互斥、选中之后不能再点掉这类语义留在控件；圆圈、圆点、状态层与标签的排版口径都在
/// 包里，因此这里只说"现在是哪个选中状态、被怎么按着"。
struct RadioButtonView {
    const Theme& theme;        ///< 当前主题。
    Rect bounds;               ///< 控件本地坐标下的边界，已经包含标签。
    float dpiScale = 1.0f;     ///< 设备像素比。
    bool enabled = true;       ///< 是否可用。
    bool hovered = false;      ///< 指针是否悬停。
    bool pressed = false;      ///< 是否被按下。
    bool focused = false;      ///< 是否持有键盘焦点。
    bool checked = false;      ///< 已选中：同组里唯一。
};

/// @brief 单选按钮的外观实现：圆圈、圆点、状态层与标签的样式和画法。
///
/// 与 `CheckBoxVisual` 同一套分工：控件负责排版标签（它要缓存行布局），实现负责"用什么字、
/// 留多少空、怎么画"。
class RadioButtonVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~RadioButtonVisual() = default;

    /// @brief 标签文字的基础样式：字体、行高、字距默认值与文字色。
    /// @param[in] view 输入快照。
    /// @return 交给控件排版用的样式。
    virtual TextStyle labelStyle(const RadioButtonView& view) const = 0;

    /// @brief 圆圈一侧占掉的横向空间，含状态层与标签前的间隙。
    ///
    /// 控件按它给标签分配宽度，因此这个值必须与 `paint()` 里的实际排版一致。
    /// @param[in] view 输入快照。
    /// @return 横向占用，单位 DIP。
    virtual float leadingWidth(const RadioButtonView& view) const = 0;

    /// @brief 测量单选按钮期望的尺寸。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @param[in] labelSize 控件排好的标签尺寸。
    /// @return 期望尺寸。
    virtual Size measure(const RadioButtonView& view, Size available, Size labelSize) = 0;

    /// @brief 命中区域：单选按钮通常整行可点，因此通常就是控件边界。
    /// @param[in] view 输入快照。
    /// @return 用于命中测试的形状。
    virtual Shape surface(const RadioButtonView& view) const = 0;

    /// @brief 交互或选中状态变化：实现在这里起自己的过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const RadioButtonView& view) = 0;

    /// @brief 绘制圆圈与标签。实现只读状态，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    /// @param[in] label 控件已经排好的标签布局。
    virtual void paint(PaintContext& context,
                       const RadioButtonView& view,
                       const TextLayout& label) = 0;
};

/// @brief 当前设计语言包提供的单选按钮外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<RadioButtonVisual> createRadioButtonVisual(VisualHost& host);

/// @brief 进度条交给自己外观实现的输入快照。
///
/// 范围与取值（`minimum`/`maximum`/`value` 怎么归一化）留在控件；轨道多厚、指示条怎么走、
/// 不定态怎么循环都在包里，因此这里只有一个已经算好的完成比例。
struct ProgressBarView {
    const Theme& theme;        ///< 当前主题。
    Rect bounds;               ///< 控件本地坐标下的边界；轨道就铺满它。
    float dpiScale = 1.0f;     ///< 设备像素比。
    bool enabled = true;       ///< 是否可用。
    float progress = 0.0f;     ///< 已完成比例 0..1；不定态时不参与绘制。
    bool indeterminate = false; ///< 不定态：没有具体进度，由实现自己循环。
};

/// @brief 进度条的外观实现：轨道、指示条与不定态循环的样式和画法。
///
/// 不定态不是"静态的第二种样子"：实现得自己起一段循环动画（`VisualHost::animateVisual`），
/// 循环怎么走、多快，全归包。
class ProgressBarVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~ProgressBarVisual() = default;

    /// @brief 轨道厚度：进度条不画内容，纵向占用就只有这一条。
    ///
    /// 控件按它测量高度，因此这个值必须与 `paint()` 里实际画的轨道一致。
    /// @param[in] theme 当前主题。
    /// @return 厚度，单位 DIP。
    virtual float thickness(const Theme& theme) const = 0;

    /// @brief 测量进度条期望的尺寸。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 期望尺寸。
    virtual Size measure(const ProgressBarView& view, Size available) = 0;

    /// @brief 进度或不定态变化：实现在这里起自己的过渡与循环。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const ProgressBarView& view) = 0;

    /// @brief 绘制轨道与指示条。实现只读状态，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const ProgressBarView& view) = 0;
};

/// @brief 当前设计语言包提供的进度条外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<ProgressBarVisual> createProgressBarVisual(VisualHost& host);

/// @brief 一根滑杆的两块几何。
///
/// 拇指能走多远、轨道到哪儿结束由外观实现决定（它知道拇指多大、两端留多少空），控件按
/// `track` 把指针位置换算成值，因此"拖到哪儿就是哪个值"与画面永远不会脱节。
struct SliderGeometry {
    Rect track; ///< 轨道；拇指中心沿它的水平中线移动，空表示还没量出来。
    Rect thumb; ///< 拇指；空表示没有可拖的部分。
};

/// @brief 滑杆交给自己外观实现的输入快照。
///
/// 取值范围与步长留在控件；轨道多厚、拇指多大、怎么起状态层都在包里，因此这里只有一个
/// 已经归一化好的完成比例。
struct SliderView {
    const Theme& theme;        ///< 当前主题。
    Rect bounds;               ///< 控件本地坐标下的边界；轨道与拇指都画在里面。
    float dpiScale = 1.0f;     ///< 设备像素比。
    bool enabled = true;       ///< 是否可用。
    bool hovered = false;      ///< 指针是否悬停。
    bool pressed = false;      ///< 是否正按着（拖拽也算按下）。
    bool focused = false;      ///< 是否持有键盘焦点。
    float progress = 0.0f;     ///< 已完成比例 0..1。
};

/// @brief 滑杆的外观实现：轨道、已走过的一段、拇指与状态层。
///
/// 值随指针 1:1 跟随，因此没有"值过渡"这一说；实现只需要按快照给几何与画法。
class SliderVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~SliderVisual() = default;

    /// @brief 测量滑杆期望的尺寸。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 期望尺寸。
    virtual Size measure(const SliderView& view, Size available) = 0;

    /// @brief 当前几何：轨道与拇指。
    ///
    /// 控件用它在指针位置与取值之间换算，因此必须与 `paint()` 画出来的完全一致。
    /// @param[in] view 输入快照。
    /// @return 轨道与拇指。
    virtual SliderGeometry geometry(const SliderView& view) const = 0;

    /// @brief 交互状态变化：实现在这里起自己的过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const SliderView& view) = 0;

    /// @brief 绘制轨道、拇指与焦点环。实现只读状态，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const SliderView& view) = 0;
};

/// @brief 当前设计语言包提供的滑杆外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<SliderVisual> createSliderVisual(VisualHost& host);

/// @brief 范围滑杆的三块几何。
///
/// 与 `SliderGeometry` 同一口径：拇指能走多远、轨道在哪儿由外观实现决定，控件按
/// `track` 把指针位置换算成取值，因此"拖到哪儿就是哪个值"与画面永远一致。
struct RangeSliderGeometry {
    Rect track;     ///< 轨道；两个拇指的中心沿它的水平中线移动，空表示还没量出来。
    Rect lowThumb;  ///< 下界拇指的矩形。
    Rect highThumb; ///< 上界拇指的矩形；与下界取值相同时与它重合。
};

/// @brief 范围滑杆交给自己外观实现的输入快照。
///
/// 取值范围与步长留在控件；轨道多厚、拇指多大、怎么起状态层都在包里。两个拇指
/// 用下标表达：`0` 下界、`1` 上界、`-1` 无（与 `SegmentedButtonView` 同一个思路）。
struct RangeSliderView {
    /// @brief 下界拇指下标。
    static constexpr int kLowThumb = 0;
    /// @brief 上界拇指下标。
    static constexpr int kHighThumb = 1;
    /// @brief 不在任何拇指上的取值。
    static constexpr int kNoThumb = -1;

    const Theme& theme;        ///< 当前主题。
    Rect bounds;               ///< 控件本地坐标下的边界；轨道与拇指都画在里面。
    float dpiScale = 1.0f;     ///< 设备像素比。
    bool enabled = true;       ///< 是否可用。
    bool focused = false;      ///< 是否持有键盘焦点：整只控件只有一个焦点停靠点。
    float lowProgress = 0.0f;  ///< 下界归一化比例 0..1。
    float highProgress = 1.0f; ///< 上界归一化比例 0..1。
    int hoveredThumb = kNoThumb; ///< 指针悬停的拇指；不在任何拇指上时为 `-1`。
    int pressedThumb = kNoThumb; ///< 正在按下的拇指；没有按下时为 `-1`。
    int activeThumb = kLowThumb; ///< 键盘与焦点环当前作用的拇指。
};

/// @brief 范围滑杆的外观实现：轨道、两拇指之间选中一段、两个拇指与状态层。
///
/// 与 `SliderVisual` 同一套分工：值随指针 1:1 跟随，因此没有"值过渡"；实现只需要
/// 按快照给几何与画法。每个拇指有自己的悬停 / 按下 / 焦点状态层，焦点环跟随活动拇指。
class RangeSliderVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~RangeSliderVisual() = default;

    /// @brief 测量范围滑杆期望的尺寸。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 期望尺寸。
    virtual Size measure(const RangeSliderView& view, Size available) = 0;

    /// @brief 当前几何：轨道与两个拇指。
    ///
    /// 控件用它在指针位置与取值之间换算，因此必须与 `paint()` 画出来的完全一致。
    /// @param[in] view 输入快照。
    /// @return 轨道与两个拇指。
    virtual RangeSliderGeometry geometry(const RangeSliderView& view) const = 0;

    /// @brief 交互状态变化：实现在这里起自己的过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const RangeSliderView& view) = 0;

    /// @brief 绘制轨道、选中段、两个拇指与焦点环。实现只读状态，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const RangeSliderView& view) = 0;
};

/// @brief 当前设计语言包提供的范围滑杆外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<RangeSliderVisual> createRangeSliderVisual(VisualHost& host);

/// @brief 圆环进度交给自己外观实现的输入快照。
///
/// 与进度条同一套：范围与取值归控件，圆环多粗、弧怎么走、不定态怎么转都在包里。
struct ProgressRingView {
    const Theme& theme;        ///< 当前主题。
    Rect bounds;               ///< 控件本地坐标下的边界；圆环按较短边居中。
    float dpiScale = 1.0f;     ///< 设备像素比。
    bool enabled = true;       ///< 是否可用。
    float progress = 0.0f;     ///< 已完成比例 0..1；不定态时不参与绘制。
    bool indeterminate = false; ///< 不定态：没有具体进度，由实现自己转。
};

/// @brief 圆环进度的外观实现：轨道环、指示弧与不定态的旋转。
///
/// 不确定性与进度条一样由包负责：实现自己起循环动画，框架只提供时钟。
class ProgressRingVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~ProgressRingVisual() = default;

    /// @brief 测量圆环期望的尺寸。
    ///
    /// 圆环是圆，因此通常是"直径 × 直径"；`available` 更小时按它收缩。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 期望尺寸。
    virtual Size measure(const ProgressRingView& view, Size available) = 0;

    /// @brief 进度或不定态变化：实现在这里起自己的过渡与循环。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const ProgressRingView& view) = 0;

    /// @brief 绘制轨道环与指示弧。实现只读状态，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const ProgressRingView& view) = 0;
};

/// @brief 当前设计语言包提供的圆环进度外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<ProgressRingVisual> createProgressRingVisual(VisualHost& host);

/// @brief 文本框交给自己外观实现的输入快照。
///
/// 编辑状态（文本、光标、选区、滚动、输入法组合串）都在控件里，因此快照比按钮多一项：
/// 按文本宽度取排版。控件给它带缓存，实现可以每帧多次调用。
struct TextBoxView {
    /// @brief 按文本宽度取排版。
    ///
    /// 折行、字号、行高与文字色都已经在控件里定好，实现只需要说"给我这个宽度的排版"。
    /// @param width 文本可用宽度；0 表示不限宽（量自然宽度）。
    /// @param placeholder 取占位文本的排版而不是正文的。
    /// @return 排版引用，生命周期到下一次取用为止。
    using LayoutSource = std::function<const TextLayout&(float width, bool placeholder)>;

    const Theme& theme;      ///< 当前主题。
    Rect bounds;             ///< 控件本地坐标下的边界。
    float dpiScale = 1.0f;   ///< 设备像素比。
    std::string_view variant; ///< 外观样式名；空表示用包的默认样式。
    bool enabled = true;     ///< 是否可用。
    bool hovered = false;    ///< 指针是否悬停。
    bool focused = false;    ///< 是否持有键盘焦点。
    bool multiline = false;  ///< 是否多行（接受回车或折行）。
    bool hasText = false;    ///< 是否有已提交文本。
    bool placeholderVisible = false; ///< 该画占位文本。
    bool compositionVisible = false; ///< 该画输入法组合串。
    bool showCaret = false;          ///< 该画光标（可用、有焦点、无选区且相位为可见）。
    std::size_t caret = 0;           ///< 光标字节偏移。
    std::size_t selectionStart = 0;  ///< 选区起点字节偏移。
    std::size_t selectionLength = 0; ///< 选区字节长度。
    std::size_t compositionLength = 0; ///< 组合串字节长度（从光标处开始）。
    float scrollOffset = 0.0f;       ///< 内容向上滚过的距离，单位 DIP。
    float horizontalScrollOffset = 0.0f; ///< 不折行时内容向左滚过的距离，单位 DIP。
    float caretWidth = 1.0f;         ///< 光标宽度，单位 DIP；取自系统的插入符宽度。
    LayoutSource layout;             ///< 按宽度取排版。
};

/// @brief 文本框的外观实现：容器、轮廓/指示条、文本、选区、光标与滚动条都在这里画。
///
/// 编辑语义（输入、光标移动、选区、撤销、输入法、连击）留在控件。
class TextBoxVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~TextBoxVisual() = default;

    /// @brief 测量文本框期望的尺寸。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 期望尺寸。
    virtual Size measure(const TextBoxView& view, Size available) = 0;

    /// @brief 内边距以内的绘制区：控件按它摆光标、判断滚动范围，因此实现必须与绘制一致。
    /// @param[in] view 输入快照。
    /// @return 内容矩形，控件本地坐标。
    virtual Rect contentBox(const TextBoxView& view) const = 0;

    /// @brief 正文或占位文本的样式（字体、行高、字距与文字色）。
    ///
    /// 折行方式与行数上限由控件按自己的属性覆盖，因此实现不必设它们。
    /// @param[in] view 输入快照。
    /// @param[in] placeholder 取占位文本的样式而不是正文的。
    /// @return 交给控件排版用的样式。
    virtual TextStyle textStyle(const TextBoxView& view, bool placeholder) const = 0;

    /// @brief 容器轮廓：绘制与命中共用。
    /// @param[in] view 输入快照。
    /// @return 容器形状。
    virtual Shape surface(const TextBoxView& view) const = 0;

    /// @brief 交互状态变化：实现在这里起自己的过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const TextBoxView& view) = 0;

    /// @brief 绘制文本框。实现只读状态，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const TextBoxView& view) = 0;
};

/// @brief 当前设计语言包提供的文本框外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<TextBoxVisual> createTextBoxVisual(VisualHost& host);

/// @brief 步进列交给自己外观实现的输入快照。
///
/// 数字输入框把文本编辑交给内部子文本框（它自带整套 `TextBoxVisual` 外观），这一份
/// 契约只管**步进列**：上下两个按钮的几何、状态层与箭头。两个按钮用下标表达：`0` 上、
/// `1` 下、`-1` 无。
struct NumberBoxView {
    /// @brief 上步进按钮的下标。
    static constexpr int kUpSpin = 0;
    /// @brief 下步进按钮的下标。
    static constexpr int kDownSpin = 1;
    /// @brief 不在任何按钮上的取值。
    static constexpr int kNoSpin = -1;

    const Theme& theme;       ///< 当前主题（配色、字号、形状、动效）。
    Rect bounds;              ///< 整个数字输入框的本地矩形（文本框 + 间隙 + 步进列）。
    float dpiScale = 1.0f;    ///< 设备像素比。
    std::string_view variant; ///< 外观样式名；与文本字段一致（空 / `"filled"` / `"outlined"`）。
    bool enabled = true;      ///< 是否可用。
    int hoveredSpin = kNoSpin; ///< 指针悬停的步进按钮；不在任何按钮上时为 `-1`。
    int pressedSpin = kNoSpin; ///< 正在按下的步进按钮；没有按下时为 `-1`。
};

/// @brief 数字输入框步进列的外观实现：两个箭头按钮、状态层与轮廓。
///
/// 分工与 `SegmentedButtonVisual` 同一套：控件决定按钮在哪、指针悬停/按着哪一个，
/// 包决定步进列多宽、与文本框隔多远、箭头怎么画、状态层与禁用怎么褪色。文本框本身
/// 由子控件绘制（`createTextBoxVisual()`），这里不重复它的外观。
class NumberBoxVisual {
public:
    /// @brief 析构；实现可以在析构时释放自己的动画状态。
    virtual ~NumberBoxVisual() = default;

    /// @brief 步进列连同它与文本框之间间隙的总宽度，单位 DIP。
    ///
    /// 控件按它从可用宽度里给子文本框留出空间，因此必须与 `fieldBounds()` 一致。
    /// @param[in] view 输入快照。
    /// @return 尾部占用的宽度。
    virtual float trailingInset(const NumberBoxView& view) const = 0;

    /// @brief 组合后的期望尺寸：文本框期望尺寸 + 尾部步进列。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @param[in] field 已测量的子文本框期望尺寸。
    /// @return 期望尺寸。
    virtual Size measure(const NumberBoxView& view, Size available, Size field) = 0;

    /// @brief 子文本框应占的矩形（控件本地坐标）。
    /// @param[in] view 输入快照。
    /// @return 文本框矩形；剩余部分归步进列。
    virtual Rect fieldBounds(const NumberBoxView& view) const = 0;

    /// @brief 本地坐标落在哪个步进按钮上。
    ///
    /// 命中与悬停都靠它，因此必须与 `paint()` 画出来的完全一致。
    /// @param[in] view 输入快照。
    /// @param[in] position 查询点，控件本地坐标。
    /// @return 按钮下标；落在步进列之外时返回 `kNoSpin`。
    virtual int spinAt(const NumberBoxView& view, Point position) const = 0;

    /// @brief 交互状态变化：实现在这里起自己的过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const NumberBoxView& view) = 0;

    /// @brief 绘制步进列。实现只读状态，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const NumberBoxView& view) = 0;
};

/// @brief 当前设计语言包提供的数字输入框步进列外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<NumberBoxVisual> createNumberBoxVisual(VisualHost& host);

/// @brief 搜索框交给自己外观实现的输入快照。
///
/// 文本编辑交给内部子文本框（它用 `"bare"` 变体只画正文），这一份契约只管搜索框的
/// 胶囊容器、前置搜索图标、清除按钮与交互反馈。
struct SearchBoxView {
    const Theme& theme;       ///< 当前主题（配色、字号、形状、动效）。
    Rect bounds;              ///< 控件本地坐标下的边界。
    float dpiScale = 1.0f;    ///< 设备像素比。
    std::string_view variant; ///< 外观样式名：空/`"filled"` 为填充胶囊，`"outlined"` 为描边。
    bool enabled = true;      ///< 是否可用。
    bool hovered = false;     ///< 指针是否悬停在整条搜索框上。
    bool focused = false;     ///< 内部文本框是否持有键盘焦点。
    bool hasText = false;     ///< 是否有文本（决定清除按钮是否出现）。
    bool clearHovered = false; ///< 指针是否悬停在清除按钮上。
    bool clearPressed = false; ///< 清除按钮是否正被按下。
};

/// @brief 搜索框的外观实现：胶囊容器、搜索图标、清除按钮与状态层/焦点环。
///
/// 文本框本身由子控件绘制（`createTextBoxVisual()` 的 `"bare"` 变体），这里不重复它的
/// 外观。
class SearchBoxVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~SearchBoxVisual() = default;

    /// @brief 前置图标连同它与文本之间间隔的总宽度，单位 DIP。
    ///
    /// 控件按它从可用宽度里给子文本框留出左侧空间，因此必须与 `fieldBounds()` 一致。
    /// @param[in] view 输入快照。
    /// @return 左侧占用的宽度。
    virtual float leadingInset(const SearchBoxView& view) const = 0;

    /// @brief 尾部清除按钮连同它与文本之间间隔的总宽度，单位 DIP。
    ///
    /// 控件按它从可用宽度里给子文本框留出右侧空间，因此必须与 `fieldBounds()` 一致。
    /// @param[in] view 输入快照。
    /// @return 右侧占用的宽度。
    virtual float trailingInset(const SearchBoxView& view) const = 0;

    /// @brief 组合后的期望尺寸：文本框期望尺寸 + 两侧留白，且至少为包的最小尺寸。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @param[in] field 已测量的子文本框期望尺寸。
    /// @return 期望尺寸。
    virtual Size measure(const SearchBoxView& view, Size available, Size field) = 0;

    /// @brief 子文本框应占的矩形（控件本地坐标）。
    /// @param[in] view 输入快照。
    /// @return 文本框矩形；两侧留白归图标与清除按钮。
    virtual Rect fieldBounds(const SearchBoxView& view) const = 0;

    /// @brief 本地坐标是否落在清除按钮上。
    ///
    /// 命中与悬停都靠它，因此必须与 `paint()` 画出来的完全一致；没有文本时恒为否。
    /// @param[in] view 输入快照。
    /// @param[in] position 查询点，控件本地坐标。
    /// @return 落在清除按钮上时为 `true`。
    virtual bool clearButtonAt(const SearchBoxView& view, Point position) const = 0;

    /// @brief 容器轮廓：绘制与命中共用。
    /// @param[in] view 输入快照。
    /// @return 容器形状。
    virtual Shape surface(const SearchBoxView& view) const = 0;

    /// @brief 交互状态变化：实现在这里起自己的过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const SearchBoxView& view) = 0;

    /// @brief 清除按钮按下：实现可以在这里记下与水波纹有关的按点。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void clearPressed(const SearchBoxView& view, Point position) = 0;

    /// @brief 清除按钮松开或按下被取消：实现收掉按下反馈。
    /// @param[in] view 输入快照。
    virtual void clearReleased(const SearchBoxView& view) = 0;

    /// @brief 绘制容器、搜索图标与清除按钮。实现只读状态，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const SearchBoxView& view) = 0;
};

/// @brief 当前设计语言包提供的搜索框外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<SearchBoxVisual> createSearchBoxVisual(VisualHost& host);

/// @brief 标签项交给自己外观实现的输入快照。
///
/// 标签项是标签条里的原子控件：选中、悬停、按下与焦点都在控件里，快照只把文字与
/// 这些状态带过来；标签条怎么排列、页面区域怎么切换由 `TabControl` 负责。
struct TabItemView {
    const Theme& theme;       ///< 当前主题（配色、字号、形状、动效）。
    std::string_view header;  ///< 标签文字，UTF-8 编码。
    Rect bounds;              ///< 控件本地坐标下的边界。
    float dpiScale = 1.0f;    ///< 设备像素比。
    bool selected = false;    ///< 是否是当前选中的标签。
    bool enabled = true;      ///< 是否可用。
    bool hovered = false;     ///< 指针是否悬停。
    bool pressed = false;     ///< 指针是否按下。
    bool focused = false;     ///< 是否持有键盘焦点。
};

/// @brief 标签项的外观实现：一个标签头、选中指示条、状态层与焦点环。
///
/// 元素子节点与页面不属于标签项：标签项只画自己的标签头；页面由 `TabControl` 的页面
/// 承载件呈现。
class TabItemVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~TabItemVisual() = default;

    /// @brief 测量标签项期望的尺寸（含标签头内边距与最小宽度）。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 期望尺寸。
    virtual Size measure(const TabItemView& view, Size available) = 0;

    /// @brief 交互状态变化：实现在这里起自己的过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const TabItemView& view) = 0;

    /// @brief 指针在标签项上按下：实现可以在这里记下与水波纹有关的按点。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void pressed(const TabItemView& view, Point position) = 0;

    /// @brief 指针松开或按下被取消：实现收掉按下反馈。
    virtual void released() = 0;

    /// @brief 绘制标签项。实现只读状态，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const TabItemView& view) = 0;
};

/// @brief 当前设计语言包提供的标签项外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<TabItemVisual> createTabItemVisual(VisualHost& host);

/// @brief 页签区背景层交给自己外观实现的输入快照。
///
/// 背景层与标签条同大小，控件只告诉包选中标签的矩形（相对背景层）与有没有选中。
/// 选中指示条是不是存在、多高、什么形状、要不要滑动，都是包在这个原子控件里的内部
/// 实现；不画指示条设计的包在 `paint()` 里什么都不画即可。
struct TabBackgroundView {
    const Theme& theme;        ///< 当前主题（配色、字号、形状、动效）。
    Rect bounds;               ///< 背景层在控件本地坐标下的整块矩形。
    Rect selected;             ///< 选中标签相对背景层的矩形；没有选中时为空矩形。
    bool hasSelection = false; ///< 是否有选中的标签。
    float dpiScale = 1.0f;     ///< 设备像素比。
};

/// @brief 页签区背景层的外观实现：包可以画选中指示条或其它选中装饰。
///
/// 选中变化由控件经 `stateChanged()` 通知；包可以在自己的锚定变量里做滑动过渡，
/// 也可以不画指示条（例如用 `TabItemVisual` 的选中态表达选中）。
class TabBackgroundVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~TabBackgroundVisual() = default;

    /// @brief 选中标签或页签几何变化：实现在这里决定要不要起滑动过渡。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const TabBackgroundView& view) = 0;

    /// @brief 绘制背景层（选中指示条等）。实现只读状态，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const TabBackgroundView& view) = 0;
};

/// @brief 当前设计语言包提供的页签区背景层外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空；不需要选中装饰时返回只做空操作/不绘制的实现。
std::unique_ptr<TabBackgroundVisual> createTabBackgroundVisual(VisualHost& host);

/// @brief 下拉选择框交给自己外观实现的输入快照。
///
/// 选中项、展开态与焦点在控件里，快照只把"要画什么"带过来：文字是选中项的文字（没有
/// 选中项时是占位文本），`open` 告诉实现要不要把尾部箭头翻上去。
struct ComboBoxView {
    const Theme& theme;       ///< 当前主题。
    std::string_view text;    ///< 显示的文字：选中项的文字，没有选中项时是占位文本或空。
    Rect bounds;              ///< 控件本地坐标下的边界。
    float dpiScale = 1.0f;    ///< 设备像素比。
    std::string_view variant; ///< 外观样式名；空表示用包的默认样式。
    bool enabled = true;      ///< 是否可用。
    bool hovered = false;     ///< 指针是否悬停。
    bool pressed = false;     ///< 指针是否按下。
    bool focused = false;     ///< 是否持有键盘焦点。
    bool placeholder = false; ///< `text` 是占位文本（没有选中项）。
    bool open = false;        ///< 下拉菜单是否展开。
};

/// @brief 下拉选择框的外观实现：容器、指示条/轮廓、文字、尾部箭头与焦点都在这里画。
///
/// 弹出与收起、键盘漫游、选中回调这些语义留在控件；实现只管把当前状态画出来，外加悬停、
/// 聚焦与展开三条过渡。
class ComboBoxVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~ComboBoxVisual() = default;

    /// @brief 测量下拉选择框期望的尺寸。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 期望尺寸，含尾部箭头的空间。
    virtual Size measure(const ComboBoxView& view, Size available) = 0;

    /// @brief 容器轮廓：绘制与命中共用。
    /// @param[in] view 输入快照。
    /// @return 容器形状。
    virtual Shape surface(const ComboBoxView& view) const = 0;

    /// @brief 交互状态变化：实现在这里起自己的过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const ComboBoxView& view) = 0;

    /// @brief 绘制下拉选择框。实现只读状态，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const ComboBoxView& view) = 0;
};

/// @brief 当前设计语言包提供的下拉选择框外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<ComboBoxVisual> createComboBoxVisual(VisualHost& host);

/// @brief 文本块交给自己外观实现的输入快照。
struct TextBlockView {
    const Theme& theme;      ///< 当前主题。
    std::string_view text;   ///< 文本内容。
    Rect contentBounds;      ///< 内边距以内的绘制区，控件本地坐标。
    float dpiScale = 1.0f;   ///< 设备像素比。
    TypeScale scale;         ///< 字号阶梯上的哪一级，即这段文字的语义级别。
};

/// @brief 文本块的外观实现：字体、行高与文字色，以及文字与装饰线怎么画。
///
/// 排版（宽度、折行、截断、行数）与布局缓存留在控件——它们是控件的属性，也可能是命中的
/// 依据；实现只回答"用什么字、什么颜色、怎么落笔"。
class TextBlockVisual {
public:
    /// @brief 析构；实现没有动画状态时也没什么可做。
    virtual ~TextBlockVisual() = default;

    /// @brief 基础文字样式：字体、行高与字距的**默认值**、文字色。
    ///
    /// 控件会把显式设置的 `lineHeight()`/`letterSpacing()`/`alignment()`/`wrapping()`/
    /// `trimming()`/`maxLines()`/`decorations()` 逐项盖上去，因此实现不必管它们。
    /// @param[in] view 输入快照。
    /// @return 交给控件排版用的样式。
    virtual TextStyle style(const TextBlockView& view) const = 0;

    /// @brief 画文字与它的装饰线。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    /// @param[in] layout 控件已经排好的布局。
    virtual void paint(PaintContext& context,
                       const TextBlockView& view,
                       const TextLayout& layout) = 0;
};

/// @brief 当前设计语言包提供的文本块外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<TextBlockVisual> createTextBlockVisual(VisualHost& host);

/// @brief 一根滚动条的两块几何。
///
/// 滑块的长度与位置由外观实现决定（它知道最短长度与圆角），控件按 `track` 做命中、
/// 按 `thumb` 做拖拽，因此命中区域与画面永远不会脱节。
struct ScrollBarGeometry {
    Rect track; ///< 轨道；空表示这根条不显示。
    Rect thumb; ///< 滑块；空表示没有可拖的部分。
};

/// @brief 滚动条交给自己外观实现的输入快照。
///
/// 条只知道自己的值域与整块矩形；内容怎么摆、位移怎么夹是视口容器的逻辑。
struct ScrollBarView {
    const Theme& theme;        ///< 当前主题。
    Rect bounds;               ///< 控件本地坐标下的整条矩形。
    float dpiScale = 1.0f;     ///< 设备像素比。
    Brush thumbBrush;          ///< 显式滑块画刷；空表示由包决定。
    bool vertical = true;      ///< 是否为竖直条。
    float minimum = 0.0f;      ///< 值域下界。
    float maximum = 0.0f;      ///< 值域上界。
    float viewportSize = 0.0f; ///< 视口在滚动方向上的长度，决定滑块占比。
    float value = 0.0f;        ///< 当前值。
    bool enabled = true;       ///< 是否可用。
    bool hovered = false;      ///< 指针是否悬停在这根条上。
    bool pressed = false;      ///< 是否正按住滑块。
};

/// @brief 滚动条的外观实现：一根条长什么样。
///
/// 实现只回答"厚度、轨道与滑块在哪、画成什么样"；换算、拖拽与翻页留在控件。
class ScrollBarVisual {
public:
    /// @brief 析构；实现没有动画状态时也没什么可做。
    virtual ~ScrollBarVisual() = default;

    /// @brief 交叉轴上的厚度。
    ///
    /// 厚度参与布局（它挤占视口或内容），所以它单独是一个查询，而不是放进几何里。
    /// @param[in] theme 当前主题，单位与颜色都可从中取。
    /// @return 厚度，单位 DIP。
    virtual float thickness(const Theme& theme) const = 0;

    /// @brief 轨道与滑块。
    /// @param[in] view 输入快照。
    /// @return 两块矩形；滑块为空表示没有可拖的部分。
    virtual ScrollBarGeometry geometry(const ScrollBarView& view) const = 0;

    /// @brief 交互状态变化：实现在这里起自己的外观过渡（例如悬停淡入）。
    ///
    /// 控件在绘制前用当前快照调用本方法，实现按快照差异各自动画，因此重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const ScrollBarView& view) { (void)view; }

    /// @brief 画这根条。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const ScrollBarView& view) = 0;
};

/// @brief 当前设计语言包提供的滚动条外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<ScrollBarVisual> createScrollBarVisual(VisualHost& host);

/// @brief 卡片交给自己外观实现的输入快照。
///
/// 容器色、轮廓与高度层级都由包按样式名决定，控件不保留任何度量或配色。卡片默认不
/// 可交互；`interactive` 为真时才响应指针、键盘与焦点，外观实现按状态字段绘制反馈。
struct CardView {
    const Theme& theme;       ///< 当前主题。
    Rect bounds;              ///< 控件本地坐标下的容器矩形。
    std::string_view variant; ///< 外观样式名；空表示用包的默认样式。
    bool interactive = false; ///< 是否处于可交互模式。
    bool enabled = true;      ///< 卡片是否可用。
    bool hovered = false;     ///< 指针是否悬停。
    bool pressed = false;     ///< 指针是否按下。
    bool focused = false;     ///< 是否持有键盘焦点。
};

/// @brief 卡片的外观实现：容器色、轮廓、高度层级与交互反馈。
class CardVisual {
public:
    /// @brief 析构；实现释放自己的动画状态。
    virtual ~CardVisual() = default;

    /// @brief 测量卡片的期望尺寸。
    /// @param[in] view 输入快照。
    /// @param[in] available 内容盒的可用尺寸，宽高可能为无穷。
    /// @param[in] content 已测量的内容尺寸；没有内容时为空。
    /// @return 期望尺寸。
    virtual Size measure(const CardView& view,
                         Size available,
                         std::optional<Size> content) = 0;

    /// @brief 卡片表面轮廓，用于命中与状态反馈。
    /// @param[in] view 输入快照。
    /// @return 容器形状。
    virtual Shape surface(const CardView& view) const = 0;

    /// @brief 状态变化：实现在这里为悬停、按下与焦点起过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const CardView& view) = 0;

    /// @brief 指针在卡片上按下。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void pressed(const CardView& view, Point position) {
        (void)view;
        (void)position;
    }

    /// @brief 指针抬起或按下被取消。
    /// @param[in] view 输入快照。
    virtual void released(const CardView& view) { (void)view; }

    /// @brief 绘制卡片。实现只读快照，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const CardView& view) = 0;
};

/// @brief 当前设计语言包提供的卡片外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<CardVisual> createCardVisual(VisualHost& host);

/// @brief 工具提示交给自己外观实现的输入快照。
///
/// 提示条没有交互状态、也没有子控件：快照里只有几何、文字与 DPI。`bounds` 是**整块**
/// 浮层矩形，其中包含设计包留给阴影的留白——卡片本体由实现在 `bounds` 内缩出
/// `shadowBleed()` 得到，因此"阴影能画在哪儿"也归实现决定。
struct TooltipView {
    const Theme& theme;        ///< 当前主题。
    Rect bounds;               ///< 控件本地坐标下的整块矩形（含阴影留白）。
    std::string_view text;     ///< 提示文字，UTF-8 编码。
    float dpiScale = 1.0f;     ///< 每 DIP 的设备像素数。
};

/// @brief 工具提示的外观实现：一块圆角容器 + 阴影 + 一行文字。
///
/// 与 `CardVisual` 的差别在于它**自带最小尺寸与留白**：提示条由内容定尺寸，而阴影必须画在
/// 容器外面，因此实现要告诉控件"文字之外还要多少空间"（`shadowBleed()` 与内边距），
/// 控件只负责把文字喂进来。
class TooltipVisual {
public:
    /// @brief 析构；实现不持有动画状态。
    virtual ~TooltipVisual() = default;

    /// @brief 容器四周留给阴影的留白。
    /// @return 留白宽度，单位 DIP；0 表示这个包不用自绘阴影。
    virtual float shadowBleed() const = 0;

    /// @brief 按文字测量整块浮层的期望尺寸
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 期望尺寸，含内边距与阴影留白。
    virtual Size measure(const TooltipView& view, Size available) = 0;

    /// @brief 绘制浮层：阴影、容器与文字都归实现。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const TooltipView& view) = 0;
};

/// @brief 当前设计语言包提供的工具提示外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<TooltipVisual> createTooltipVisual(VisualHost& host);

/// @brief 菜单项交给自己外观实现的输入快照。
///
/// 菜单项是原子控件：文字、辅助文本、徽标、快捷键、标记/图标、行尾图标、子菜单箭头与
/// 选中/高亮/焦点状态都在控件里，快照把它们交给包。四个 `Present` 标志由 `Menu` 按整列
/// 内容算好：只要菜单里有一行带行首图标，整列都留行首图标槽；否则有一行带标记就都留
/// 标记/图标槽——当前未勾选的行即使 `mark == None` 也保留这个槽位，文字不会左右跳动；
/// 有一行带子菜单就都留箭头槽；有一行带行尾图标就都留行尾图标槽，各行因此始终对齐。
/// `bounds` 是行槽（含行与行、行与容器边的间隔留白），可视化实现在槽内画自己的容器形状。
struct MenuItemView {
    const Theme& theme;           ///< 当前主题（配色、字号、形状、动效）。
    Rect bounds;                  ///< 控件本地坐标下的整行矩形。
    MenuItemKind kind = MenuItemKind::Item; ///< 行的类型。
    std::string_view label;       ///< 行文字，UTF-8 编码。
    std::string_view shortcut;    ///< 右侧快捷键/尾部文本；空表示没有。
    std::string_view supportingText; ///< 标签下方辅助文本；空表示单行项。
    std::string_view badge;       ///< 行尾徽标文字；空表示没有。
    SvgDocument trailingIcon;     ///< 行尾图标；空表示没有。
    bool enabled = true;          ///< 是否可用。
    bool selected = false;        ///< 是否是当前选中项（如下拉框弹出列表）。
    MenuMark mark = MenuMark::None; ///< 行首标记。
    SvgDocument icon;             ///< 行首图标；空表示没有。
    bool submenu = false;         ///< 是否有下一级菜单（行尾画箭头）。
    bool active = false;          ///< 是否是当前高亮/悬停行。
    bool focused = false;         ///< 是否持有键盘焦点。
    bool focusVisible = false;    ///< 是否显示键盘焦点环（悬停不显示）。
    bool firstInMenu = false;     ///< 是否是整列最上一项（外侧上圆角更大）。
    bool lastInMenu = false;      ///< 是否是整列最下一项（外侧下圆角更大）。
    bool iconsPresent = false;    ///< 整列里是否有行带行首图标。
    bool marksPresent = false;    ///< 整列里是否有行带标记。
    bool submenusPresent = false; ///< 整列里是否有行带子菜单。
    bool trailingIconsPresent = false; ///< 整列里是否有行带行尾图标。
    float dpiScale = 1.0f;        ///< 设备像素比。
};

/// @brief 菜单项的外观实现：一行菜单的文字、辅助文本、标记/图标、徽标、尾部文本与箭头。
///
/// 行高与内边距也归实现：`Menu` 用 `measure()` 得到每行高度与自然宽度，再按整列对齐。
/// 没有 `stateChanged()`：菜单的行高亮、选中与焦点指示都是即时的，不做过场动画。
class MenuItemVisual {
public:
    /// @brief 析构；实现不持有动画状态。
    virtual ~MenuItemVisual() = default;

    /// @brief 测量这一行的期望尺寸。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 期望尺寸，单位 DIP。
    virtual Size measure(const MenuItemView& view, Size available) = 0;

    /// @brief 绘制这一行：状态层、标记/图标、文字、辅助文本、徽标、尾部文本与箭头。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const MenuItemView& view) = 0;
};

/// @brief 当前设计语言包提供的菜单项外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<MenuItemVisual> createMenuItemVisual(VisualHost& host);

/// @brief 菜单容器交给自己外观实现的输入快照。
///
/// 菜单容器只画卡片与阴影：每一行由 `MenuItem` 子控件自己画。`bounds` 包含阴影留白，
/// 卡片本体由实现在 `bounds` 内缩出 `shadowBleed()` 得到；`contentSize` 是所有菜单项
/// 的自然内容尺寸，作为包计算卡片宽高（最小/最大宽度、可用高度夹紧）的输入。
struct MenuView {
    const Theme& theme; ///< 当前主题（配色、形状、动效）。
    Rect bounds;        ///< 控件本地坐标下的整块矩形（含阴影留白）。
    Size contentSize;   ///< 菜单项内容的自然尺寸，单位 DIP。
    std::span<const Rect> groups; ///< 分组容器矩形（本地坐标，已含滚动偏移）；空表示整块卡片。
    bool active = true; ///< 是否是当前活跃的一层；打开子菜单后父菜单回落为非活跃。
    float dpiScale = 1.0f; ///< 设备像素比。
};

/// @brief 菜单容器的外观实现：一块圆角卡片与阴影。
///
/// 菜单项怎么画归 `MenuItemVisual`；这里只管容器：阴影留白、卡片内边距、整块菜单的
/// 宽度/高度约束，以及子菜单从哪条边长出来。
class MenuVisual {
public:
    /// @brief 析构；实现不持有动画状态。
    virtual ~MenuVisual() = default;

    /// @brief 容器四周留给阴影的留白。
    /// @return 留白宽度，单位 DIP；0 表示这个包不用自绘阴影。
    virtual float shadowBleed() const = 0;

    /// @brief 卡片内侧四周留给菜单项的内边距。
    /// @return 内边距。
    virtual Thickness contentPadding() const = 0;

    /// @brief 按内容尺寸测量整块浮层的期望尺寸。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 期望尺寸，含内边距与阴影留白。
    virtual Size measure(const MenuView& view, Size available) = 0;

    /// @brief 输入状态变化后通知实现起过渡。
    ///
    /// 菜单的活跃层状态（是否展开子菜单）改变时调用；实现据此平滑过渡容器形状，
    /// 默认什么也不做。
    /// @param[in] view 当前输入快照。
    virtual void stateChanged(const MenuView& view) { (void)view; }

    /// @brief 某一行的子菜单锚点，本控件本地坐标。
    ///
    /// 下一级从这条边“长出来”，因此它不一定等于行矩形：行通常比容器内缩了一圈内边距，
    /// 照着行摆会让子菜单压进卡片里。默认就取行矩形，设计语言可以把它推到容器边上。
    /// @param[in] view 输入快照。
    /// @param[in] row 行在菜单本地坐标中的矩形。
    /// @return 锚点矩形。
    virtual Rect submenuAnchor(const MenuView& view, Rect row) {
        (void)view;
        return Rect{row.x + row.width, row.y, 0.0f, row.height};
    }

    /// @brief 绘制容器：阴影与卡片都归实现，菜单项由控件树随后绘制在它上面。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const MenuView& view) = 0;
};

/// @brief 当前设计语言包提供的菜单容器外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<MenuVisual> createMenuVisual(VisualHost& host);

/// @brief 分隔线交给自己外观实现的输入快照。
///
/// 分隔线既没有交互状态也没有内容：快照里只有几何、方向与线的度量。线宽为 0 表示
/// "用设计包的令牌"，两端内缩由样式名或显式写入给出——`hasInset` 区分"没写"与
/// "写了 0"。
struct DividerView {
    const Theme& theme;       ///< 当前主题。
    Rect bounds;              ///< 控件本地坐标下的整条矩形（内缩之前）。
    std::string_view variant; ///< 外观样式名；空表示用包的默认样式。
    bool vertical = false;    ///< 竖直线：沿高度方向延伸。
    float thickness = 0.0f;   ///< 线宽；0 表示用设计包的令牌。
    bool hasInset = false;    ///< `startInset`/`endInset` 是否是显式写入的值。
    float startInset = 0.0f;  ///< 起点一侧的内缩：水平线是左端，竖直线是顶端。
    float endInset = 0.0f;    ///< 终点一侧的内缩：水平线是右端，竖直线是底端。
    /// @brief 父控件四周的内边距。
    ///
    /// 分隔线的两种形态由它区分：**通栏**要越过父控件的内边距、一直画到父控件的边，
    /// **缩进**则正好落在父控件的内容区里（也就是这条线自己的布局盒）。控件只把父
    /// 控件的内边距交出来，"哪种样式吃不吃这圈留白"由包决定。
    Thickness parentPadding;
};

/// @brief 分隔线的外观实现：一条横跨或纵贯的细线。
///
/// 没有 `stateChanged()`：分隔线不建状态组，也不响应指针，外观只随属性变化。
class DividerVisual {
public:
    /// @brief 析构；实现不持有动画状态。
    virtual ~DividerVisual() = default;

    /// @brief 测量分隔线的期望尺寸。
    ///
    /// 水平线只占线宽那么高、宽度交给对齐撑满；竖直线相反。因此期望尺寸在"线的
    /// 延伸方向"上是 0，父面板按对齐给它整段长度。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 期望尺寸。
    virtual Size measure(const DividerView& view, Size available) = 0;

    /// @brief 画这条线。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const DividerView& view) = 0;
};

/// @brief 当前设计语言包提供的分隔线外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<DividerVisual> createDividerVisual(VisualHost& host);

/// @brief 芯片交给自己外观实现的输入快照。
///
/// 字段与 `ButtonView` 是同一套，只多一个"现在是否选中"。样式名里"筛选"那一支在
/// MD3 里会多画一个对勾、换一套容器令牌，因此实现还需要 `checked`；`variant` 原样
/// 交给包，包据此决定要不要画出选中态。
struct ChipView {
    const Theme& theme;       ///< 当前主题（配色、字号、形状、动效）。
    std::string_view text;    ///< 标签文本。
    Rect bounds;              ///< 控件本地坐标下的容器矩形。
    Rect contentBounds;       ///< 控件本地坐标下的内边距盒，标签摆在它里面。
    float dpiScale = 1.0f;    ///< 设备像素比，用于排版与像素对齐。
    std::string_view variant; ///< 外观样式名；空表示用包的默认样式。
    bool enabled = true;      ///< 是否可用。
    bool hovered = false;     ///< 指针是否悬停。
    bool pressed = false;     ///< 是否被按下。
    bool focused = false;     ///< 是否持有键盘焦点。
    bool checked = false;     ///< 是否选中：筛选芯片换容器令牌并画出对勾。
};

/// @brief 芯片的外观实现：分工与 `ButtonVisual` 完全一样，只是多读一个勾选状态。
///
/// 每个设计包必须实现它（`createChipVisual()`），选择在编译期完成。
class ChipVisual {
public:
    /// @brief 析构；实现可以在析构时释放自己的动画状态。
    virtual ~ChipVisual() = default;

    /// @brief 测量芯片期望的尺寸（含实现自己的内边距与选中时对勾占的宽度）。
    /// @param[in] view 输入快照。
    /// @param[in] available 内边距盒的可用尺寸，宽高可能为无穷。
    /// @param[in] content 已测量的子元素尺寸；没有内容子元素时为空。
    /// @return 期望尺寸。
    virtual Size measure(const ChipView& view,
                         Size available,
                         std::optional<Size> content) = 0;

    /// @brief 容器轮廓：命中范围与祖先裁剪要用它。
    /// @param[in] view 输入快照。
    /// @return 容器形状；空形状表示整块矩形。
    virtual Shape surface(const ChipView& view) const = 0;

    /// @brief 交互或勾选状态变化：实现在这里决定"该动到哪儿、用多长"。
    ///
    /// 控件只在状态真的变了以后调用它，因此实现可以按快照与上一次的差异各自动画；
    /// 重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const ChipView& view) = 0;

    /// @brief 绘制芯片。实现只读快照，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const ChipView& view) = 0;

    /// @brief 指针在芯片上按下。
    ///
    /// 实现如果要做"从按点长出来"的反馈（例如水波纹），就在这里自己记下这个点。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void pressed(const ChipView& view, Point position) {
        (void)view;
        (void)position;
    }

    /// @brief 指针在芯片上抬起。
    /// @param[in] view 输入快照。
    virtual void released(const ChipView& view) { (void)view; }
};

/// @brief 当前设计语言包提供的芯片外观实现。
/// @param[in] host 控件提供的运行环境；实现可以保存引用，控件保证它活得更久。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<ChipVisual> createChipVisual(VisualHost& host);

/// @brief 分段按钮交给自己外观实现的输入快照。
///
/// 段是包按标签画出来的，不是挂载的子控件，因此快照直接携带标签列表。每段的状态用
/// **下标**表达而不是枚举：同一个控件里"第 2 段悬停、第 1 段按着"是一个带下标的状态，
/// 单个"当前状态"的枚举列不出来，外观实现按这几个下标自己起过渡。
struct SegmentedButtonView {
    const Theme& theme;                    ///< 当前主题（配色、字号、形状、动效）。
    const std::vector<std::string>& items; ///< 各段标签，按从左到右排列。
    Rect bounds;                           ///< 控件本地坐标下的容器矩形。
    float dpiScale = 1.0f;                 ///< 设备像素比，用于排版与像素对齐。
    bool enabled = true;                   ///< 是否可用。
    bool focused = false;                  ///< 是否持有键盘焦点：整条控件只有一个焦点停靠点。
    int selectedIndex = -1;                ///< 选中段下标；没有段时为 `-1`。
    int hoveredIndex = -1;                 ///< 指针所在的段下标；不在任何段上时为 `-1`。
    int pressedIndex = -1;                 ///< 正在按下的段下标；没有按下时为 `-1`。
};

/// @brief 分段按钮的外观实现：逐段的容器、共享的边框、对勾与标签。
///
/// 分工与 `ChipVisual` 完全一样：控件决定"选了第几段、指针在哪一段、按着哪一段"，
/// 包决定段有多宽、容器与标签用什么令牌、边框怎么接、对勾画在哪儿。交互反馈不在这里
/// 重写：状态层、水波纹与焦点环由包内的 `InteractionFeedback` 提供（与按钮、芯片同一份）。
///
/// 每个设计包必须实现它（`createSegmentedButtonVisual()`），选择在编译期完成。
class SegmentedButtonVisual {
public:
    /// @brief 析构；实现可以在析构时释放自己的动画状态。
    virtual ~SegmentedButtonVisual() = default;

    /// @brief 测量整条控件的期望尺寸：各段标签宽度加内边距与对勾，高度至少 40 DIP。
    /// @param[in] view 输入快照；测量阶段 `bounds` 还是上一次排列的结果，不得依赖。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 期望尺寸。
    virtual Size measure(const SegmentedButtonView& view, Size available) = 0;

    /// @brief 整体轮廓：命中范围与焦点环跟随它，内部的共享边不影响它。
    /// @param[in] view 输入快照。
    /// @return 容器形状；两端的圆角是 `corner-full`，内部边是直角。
    virtual Shape surface(const SegmentedButtonView& view) const = 0;

    /// @brief 交互状态变化：实现在这里决定"该动到哪儿、用多长"。
    ///
    /// 控件只在悬停段、按下段或焦点真的变了以后调用它；重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const SegmentedButtonView& view) = 0;

    /// @brief 绘制整条控件。实现只读快照，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const SegmentedButtonView& view) = 0;

    /// @brief 指针在某一段上按下：水波纹从按压点长出来。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void pressed(const SegmentedButtonView& view, Point position) = 0;

    /// @brief 指针抬起：把水波纹补到满强度再淡出。
    /// @param[in] view 输入快照。
    virtual void released(const SegmentedButtonView& view) = 0;

    /// @brief 本地坐标落在第几段。
    ///
    /// 命中与悬停都靠它，因此这里给出的分段必须与 `paint()` 画出来的完全一致：控件
    /// 不认识标签宽度，也不该再算一遍。落在控件之外时返回 `-1`。
    /// @param[in] view 输入快照。
    /// @param[in] position 查询点，控件本地坐标。
    /// @return 段下标；落在控件之外或没有段时为 `-1`。
    virtual int segmentAt(const SegmentedButtonView& view, Point position) const = 0;
};

/// @brief 当前设计语言包提供的分段按钮外观实现。
/// @param[in] host 控件提供的运行环境；实现可以保存引用，控件保证它活得更久。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<SegmentedButtonVisual> createSegmentedButtonVisual(VisualHost& host);

/// @brief 分裂按钮交给自己外观实现的输入快照。
///
/// 主段与下拉段是同一条控件里的两段，段下标用 `0`（主段）与 `1`（下拉段）表达：同一时刻
/// "指针在主段、下拉段按着"是带下标的组合，单个"当前状态"的枚举列不出来（与
/// `SegmentedButtonView` 同一个思路）。
struct SplitButtonView {
    /// @brief 主段下标。
    static constexpr int kMainSegment = 0;
    /// @brief 下拉段下标。
    static constexpr int kMenuSegment = 1;
    /// @brief 不在任何一段上的取值。
    static constexpr int kNoSegment = -1;

    const Theme& theme;       ///< 当前主题（配色、字号、形状、动效）。
    std::string_view text;    ///< 主段标签文本。
    Rect bounds;              ///< 控件本地坐标下的整个容器矩形。
    float dpiScale = 1.0f;    ///< 设备像素比，用于排版与像素对齐。
    std::string_view variant; ///< 外观样式名；空表示用包的默认样式。
    bool enabled = true;      ///< 是否可用。
    bool focused = false;     ///< 是否持有键盘焦点：整只控件只有一个焦点停靠点。
    bool open = false;        ///< 下拉菜单是否展开。
    int hoveredSegment = kNoSegment; ///< 指针所在的段；不在任何段上时是 `kNoSegment`。
    int pressedSegment = kNoSegment; ///< 正在按下的段；没有按下时是 `kNoSegment`。
};

/// @brief 分裂按钮的外观实现：主段容器与标签、下拉段箭头与两段的圆角变形。
///
/// 分工与 `ButtonVisual` 一样：控件决定"指针在哪一段、按着哪一段、菜单开没开"，包决定
/// 两段各占多宽、容器与内容用什么令牌、内圆角怎么随交互变形。状态层、水波纹与焦点环
/// 由包内的 `InteractionFeedback` 提供（与按钮、芯片、分段按钮同一份）。
///
/// 每个设计包必须实现它（`createSplitButtonVisual()`），选择在编译期完成。
class SplitButtonVisual {
public:
    /// @brief 析构；实现可以在析构时释放自己的动画状态。
    virtual ~SplitButtonVisual() = default;

    /// @brief 测量整只控件的期望尺寸：主段标签宽度加内边距，再加缝隙与下拉段。
    /// @param[in] view 输入快照；测量阶段 `bounds` 还是上一次排列的结果，不得依赖。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 期望尺寸。
    virtual Size measure(const SplitButtonView& view, Size available) = 0;

    /// @brief 整体轮廓：命中范围与焦点环跟随它，两段之间的缝隙不影响它。
    /// @param[in] view 输入快照。
    /// @return 容器形状；外圆角是 `corner-full`。
    virtual Shape surface(const SplitButtonView& view) const = 0;

    /// @brief 本地坐标落在哪一段。
    ///
    /// 命中、悬停与按下都靠它，因此这里给出的分段必须与 `paint()` 画出来的完全一致。
    /// @param[in] view 输入快照。
    /// @param[in] position 查询点，控件本地坐标。
    /// @return 段下标；落在控件之外时返回 `kNoSegment`。
    virtual int segmentAt(const SplitButtonView& view, Point position) const = 0;

    /// @brief 交互状态变化：实现在这里决定"该动到哪儿、用多长"。
    ///
    /// 控件只在悬停段、按下段、展开态或焦点真的变了以后调用它；重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const SplitButtonView& view) = 0;

    /// @brief 指针在某一段上按下：水波纹从按压点长出来。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void pressed(const SplitButtonView& view, Point position) = 0;

    /// @brief 指针抬起：把水波纹补到满强度再淡出。
    /// @param[in] view 输入快照。
    virtual void released(const SplitButtonView& view) = 0;

    /// @brief 绘制整只控件：容器、标签、箭头与轮廓都归实现。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const SplitButtonView& view) = 0;
};

/// @brief 当前设计语言包提供的分裂按钮外观实现。
/// @param[in] host 控件提供的运行环境；实现可以保存引用，控件保证它活得更久。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<SplitButtonVisual> createSplitButtonVisual(VisualHost& host);

/// @brief 列表项交给自己外观实现的输入快照。
///
/// 列表项是"一行按钮"：标题、可选的辅助文本与尾部文本都由实现按令牌排版，前置内容
/// （图标、头像）是挂载的子控件，实现只给出它该占的盒子。`leadingBounds` 因此不是
/// 输入而是**输出**——控件因此不必再算一遍内边距，行高与文字基线也不会两处各写一份。
struct ListItemView {
    const Theme& theme;              ///< 当前主题（配色、字号、形状、动效）。
    std::string_view text;           ///< 标题文本（`BodyLarge`）。
    std::string_view supportingText; ///< 辅助文本（`BodyMedium`）；空表示单行项。
    std::string_view trailingText;   ///< 尾部文本（`LabelMedium`）；空表示没有。
    Rect bounds;                     ///< 控件本地坐标下的容器矩形。
    float dpiScale = 1.0f;           ///< 设备像素比，用于排版与像素对齐。
    std::string_view variant;        ///< 样式名：空 / `"navigation"` / `"navigation-compact"`。
    bool hasLeading = false;         ///< 是否挂了前置内容：决定文字块从哪儿开始排。
    /// @brief 前置内容的期望尺寸；没有前置内容时为空尺寸。
    ///
    /// 前置槽的宽度取它与 24 DIP 的较大者：图标是 24，头像与缩略图可以把槽撑宽。
    Size leadingSize;
    bool enabled = true;             ///< 是否可用。
    bool hovered = false;            ///< 指针是否悬停。
    bool pressed = false;            ///< 是否被按下。
    bool focused = false;            ///< 是否持有键盘焦点。
    bool selected = false;           ///< 是否选中：容器换 `secondary-container`。
    bool showDivider = false;        ///< 是否在行底部画一条分隔线（画在行内部，不占高度）。
    /// @brief 是否使用整行自定义内容（`ListItem::body()`）。
    ///
    /// 为 `true` 时实现只画行容器、状态层、水波纹与分隔线，不画标题/辅助/尾部文字，
    /// 也不使用前置槽；挂在行里的子控件由控件自己铺满整行。
    bool customBody = false;
};

/// @brief 列表项的外观实现：一行容器、两段文本与一个前置内容盒。
///
/// 分工与 `ButtonVisual` 一样：控件决定"指针在不在、按着没有、选没选中"，包决定这一行
/// 多高、文字怎么排、状态层与焦点环画在哪。交互反馈由包内的 `InteractionFeedback`
/// 提供，因此同一状态下列表项与按钮的蒙版强度、动画时长完全一致。
///
/// 每个设计包必须实现它（`createListItemVisual()`），选择在编译期完成。
class ListItemVisual {
public:
    /// @brief 析构；实现可以在析构时释放自己的动画状态。
    virtual ~ListItemVisual() = default;

    /// @brief 测量这一行的期望尺寸。
    ///
    /// 行高由内容决定：单行项至少 56 DIP，带辅助文本的两行项至少 72 DIP；前置内容
    /// 比这两者都高时（例如 40 DIP 的头像加留白）以它为准。
    /// @param[in] view 输入快照；测量阶段 `bounds` 还是上一次排列的结果，不得依赖。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @param[in] content 已测量的子内容尺寸：默认模式是前置内容，`customBody` 模式是
    /// 整行正文内容；没有子内容时为空。
    /// @return 期望尺寸。
    virtual Size measure(const ListItemView& view,
                         Size available,
                         std::optional<Size> content) = 0;

    /// @brief 容器轮廓：命中范围、状态层与水波纹都沿它。
    /// @param[in] view 输入快照。
    /// @return 容器形状；列表项默认为整块矩形（直角）。
    virtual Shape surface(const ListItemView& view) const = 0;

    /// @brief 交互状态变化：实现在这里决定"该动到哪儿、用多长"。
    ///
    /// 控件只在状态真的变了以后调用它，因此实现可以按快照与上一次的差异各自动画；
    /// 重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const ListItemView& view) = 0;

    /// @brief 绘制这一行。实现只读快照，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const ListItemView& view) = 0;

    /// @brief 指针在列表项上按下。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void pressed(const ListItemView& view, Point position) {
        (void)view;
        (void)position;
    }

    /// @brief 指针在列表项上抬起。
    /// @param[in] view 输入快照。
    virtual void released(const ListItemView& view) { (void)view; }

    /// @brief 前置内容该占的盒子。
    ///
    /// 控件拿它在 `arrange()` 里摆放前置子控件，因此这里给出的必须与 `paint()` 画出来的
    /// 文字位置是同一套几何：改内边距只需改这一处。
    /// @param[in] view 输入快照；`bounds` 必须是本次排列后的矩形。
    /// @return 前置内容盒，控件本地坐标；没有前置内容时宽高为 0。
    virtual Rect leadingBounds(const ListItemView& view) const = 0;

    /// @brief 前置内容（图标）该用的单色。
    ///
    /// 控件拿它去改子控件的 `currentColor`：图标由子控件自己画，实现给的画刷到不了它
    /// 手里。默认取 `OnSurfaceVariant`。
    /// @param[in] view 输入快照。
    /// @return 前置内容的颜色。
    virtual Color contentColor(const ListItemView& view) const {
        return view.theme.color(ColorRole::OnSurfaceVariant);
    }
};

/// @brief 当前设计语言包提供的列表项外观实现。
/// @param[in] host 控件提供的运行环境；实现可以保存引用，控件保证它活得更久。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<ListItemVisual> createListItemVisual(VisualHost& host);

/// @brief 导航项交给自己外观实现的输入快照。
///
/// 导航项继承 `ListItem` 的交互与状态，但拥有独立外观：展开形态是图标 + 文本的导航行，
/// 收起形态只显示居中图标；`compact` 明确表达当前形态，不依赖宽度猜测。
struct NavigationItemView {
    const Theme& theme;              ///< 当前主题（配色、字号、形状、动效）。
    std::string_view text;           ///< 标题文本。
    std::string_view supportingText; ///< 辅助文本；空表示单行项。
    std::string_view trailingText;   ///< 尾部文本；空表示没有。
    Rect bounds;                     ///< 控件本地坐标下的容器矩形。
    float dpiScale = 1.0f;           ///< 设备像素比，用于排版与像素对齐。
    bool compact = false;            ///< 收起形态：只显示居中图标，不排文本。
    bool hasLeading = false;         ///< 是否挂了前置图标。
    Size leadingSize;                ///< 前置内容的期望尺寸。
    bool enabled = true;             ///< 是否可用。
    bool hovered = false;            ///< 指针是否悬停。
    bool pressed = false;            ///< 是否被按下。
    bool focused = false;            ///< 是否持有键盘焦点。
    bool selected = false;           ///< 是否选中。
    bool showDivider = false;        ///< 是否在行底部画分隔线。
    bool customBody = false;         ///< 是否使用整行自定义内容。
    bool header = false;             ///< 是否为分组标题行（不可交互）。
    bool separator = false;          ///< 是否为分隔线行（不可交互）。
    int level = 0;                   ///< 层级深度；根项为 0，子项按级缩进。
    bool expandable = false;         ///< 是否拥有子项（决定是否画展开箭头）。
    bool expanded = false;           ///< 子项是否展开。
};

/// @brief 导航项的外观实现：展开/收起两种形态、图标槽、文字与交互反馈。
class NavigationItemVisual {
public:
    /// @brief 析构；实现可以在析构时释放自己的动画状态。
    virtual ~NavigationItemVisual() = default;

    /// @brief 测量这一行的期望尺寸。
    /// @param[in] view 输入快照；测量阶段 `bounds` 不得依赖。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @param[in] content 已测量的前置内容（或自定义正文）尺寸；没有子内容时为空。
    /// @return 期望尺寸。
    virtual Size measure(const NavigationItemView& view,
                         Size available,
                         std::optional<Size> content) = 0;

    /// @brief 容器轮廓：命中范围、选中底色、状态层与水波纹都沿它。
    /// @param[in] view 输入快照。
    /// @return 容器形状。
    virtual Shape surface(const NavigationItemView& view) const = 0;

    /// @brief 交互或选中状态变化：实现在这里起过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const NavigationItemView& view) = 0;

    /// @brief 绘制这一行。实现只读快照，动画由 `stateChanged()` 推进。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const NavigationItemView& view) = 0;

    /// @brief 指针在导航项上按下。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void pressed(const NavigationItemView& view, Point position) {
        (void)view;
        (void)position;
    }

    /// @brief 指针在导航项上抬起。
    /// @param[in] view 输入快照。
    virtual void released(const NavigationItemView& view) { (void)view; }

    /// @brief 前置图标该占的盒子。
    /// @param[in] view 输入快照。
    /// @return 前置图标盒；没有前置内容时宽高为 0。
    virtual Rect leadingBounds(const NavigationItemView& view) const = 0;

    /// @brief 前置图标该用的单色。
    /// @param[in] view 输入快照。
    /// @return 前置图标的颜色。
    virtual Color contentColor(const NavigationItemView& view) const {
        return view.theme.color(ColorRole::OnSurfaceVariant);
    }
};

/// @brief 当前设计语言包提供的导航项外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<NavigationItemVisual> createNavigationItemVisual(VisualHost& host);

/// @brief 树视图条目交给自己外观实现的输入快照。
///
/// `bounds` 是标题行的本地矩形（不含子条目区域）；深度、展开进度与子条目状态由控件
/// 给出，缩进与箭头旋转由实现按这些字段计算。子条目由控件自己的宿主排在标题行下方，
/// 外观实现只负责这一行。
struct TreeViewItemView {
    const Theme& theme;              ///< 当前主题（配色、字号、形状、动效）。
    Rect bounds;                     ///< 标题行的本地矩形。
    float dpiScale = 1.0f;           ///< 设备像素比，用于排版与像素对齐。
    std::string_view header;         ///< 标题文本（`BodyLarge`）。
    std::string_view supportingText; ///< 辅助文本（`BodyMedium`）；空表示单行条目。
    std::string_view trailingText;   ///< 尾部文本（`BodySmall`）；空表示没有。
    SvgDocument icon;                ///< 行首图标；空表示没有图标。
    int depth = 0;                   ///< 条目在树中的深度，根为 0。
    bool enabled = true;             ///< 是否可用。
    bool hovered = false;            ///< 指针是否悬停在标题行上。
    bool pressed = false;            ///< 标题行是否被按下。
    bool focused = false;            ///< 条目是否持有键盘焦点。
    bool selected = false;           ///< 是否选中。
    bool expandable = false;         ///< 是否拥有子条目（决定是否画箭头）。
    bool expanded = false;           ///< 目标展开状态。
    float reveal = 0.0f;             ///< 展开进度：0 收起、1 完全展开。
};

/// @brief 树视图条目的外观实现：标题行容器、缩进、箭头、图标、文本与交互反馈。
///
/// 子条目不在本实现的绘制范围内：控件把它们挂在标题行下方的子树宿主里。
class TreeViewItemVisual {
public:
    /// @brief 析构；实现可以在析构时释放自己的动画状态。
    virtual ~TreeViewItemVisual() = default;

    /// @brief 测量标题行的期望尺寸。
    /// @param[in] view 输入快照；测量阶段 `bounds` 不得依赖。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 标题行期望尺寸。
    virtual Size measure(const TreeViewItemView& view, Size available) = 0;

    /// @brief 标题行的交互容器轮廓：选中底色、状态层与水波纹都沿它。
    /// @param[in] view 输入快照。
    /// @return 容器形状；空形状表示整块矩形。
    virtual Shape surface(const TreeViewItemView& view) const = 0;

    /// @brief 展开箭头的命中区域。
    /// @param[in] view 输入快照。
    /// @return 命中矩形，控件本地坐标；没有子条目时为空矩形。
    virtual Rect chevronBounds(const TreeViewItemView& view) const = 0;

    /// @brief 交互状态变化：实现在这里起自己的过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const TreeViewItemView& view) = 0;

    /// @brief 指针在标题行上按下。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void pressed(const TreeViewItemView& view, Point position) = 0;

    /// @brief 指针抬起或按下被取消。
    /// @param[in] view 输入快照。
    virtual void released(const TreeViewItemView& view) = 0;

    /// @brief 绘制标题行：选中容器、状态层、水波纹、箭头、图标与文本。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const TreeViewItemView& view) = 0;
};

/// @brief 当前设计语言包提供的树视图条目外观实现。
/// @param[in] host 控件提供的运行环境；实现可以保存引用，控件保证它活得更久。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<TreeViewItemVisual> createTreeViewItemVisual(VisualHost& host);

/// @brief 对话框交给自己外观实现的输入快照。
///
/// 对话框铺满整个窗口：`bounds` 是控件本地坐标下的整块区域（遮罩），卡片本体由实现在
/// 其中居中算出（`cardBounds()`）。动作按钮的几何同样归实现：命中哪个按钮
/// （`actionAt()`）与绘制共用同一套布局。
struct DialogView {
    const Theme& theme;                     ///< 当前主题。
    std::string_view title;                 ///< 标题文字；空表示不画标题。
    std::string_view message;               ///< 正文文字；空表示不画正文。
    std::span<const DialogAction> actions;  ///< 动作按钮，顺序即从左到右。
    Rect bounds;                            ///< 控件本地坐标下的整块区域（整窗遮罩）。
    std::size_t hovered = kNoAction;        ///< 指针悬停的动作下标。
    std::size_t pressed = kNoAction;        ///< 指针按下中的动作下标。
    std::size_t active = kNoAction;         ///< 键盘高亮的动作下标。
    bool focused = false;                   ///< 对话框是否持有键盘焦点。
    float dpiScale = 1.0f;                  ///< 每 DIP 的设备像素数。

    /// @brief "没有动作"的取值。
    static constexpr std::size_t kNoAction = static_cast<std::size_t>(-1);
};

/// @brief 对话框的外观实现：遮罩、居中的卡片、标题、正文与动作按钮都归它画。
///
/// @par 线程安全
/// 仅限 UI 线程。
class DialogVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~DialogVisual() = default;

    /// @brief 测量对话框期望的尺寸（遮罩内的那张卡片）。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 卡片期望尺寸；铺满窗口时由窗口拉伸，这个值只影响按内容定尺寸的宿主。
    virtual Size measure(const DialogView& view, Size available) = 0;

    /// @brief 卡片在本控件本地坐标里的矩形（居中于 `view.bounds`）。
    /// @param[in] view 输入快照。
    /// @return 卡片矩形；空间不足时为空矩形。
    virtual Rect cardBounds(const DialogView& view) const = 0;

    /// @brief 某个动作按钮在本控件本地坐标里的矩形。
    /// @param[in] view 输入快照。
    /// @param[in] index 动作下标。
    /// @return 按钮矩形；下标越界时为空矩形。
    virtual Rect actionBounds(const DialogView& view, std::size_t index) const = 0;

    /// @brief 本控件本地坐标下的动作下标。
    /// @param[in] view 输入快照（几何以 `view.bounds` 为准）。
    /// @param[in] point 控件本地坐标。
    /// @return 命中的动作下标；落在动作外时返回 `DialogView::kNoAction`。
    virtual std::size_t actionAt(const DialogView& view, Point point) const = 0;

    /// @brief 交互状态变化：实现在这里起自己的过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const DialogView& view) = 0;

    /// @brief 指针在某个动作上按下。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void pressed(const DialogView& view, Point position) {
        (void)view;
        (void)position;
    }

    /// @brief 指针抬起或按下被取消。
    /// @param[in] view 输入快照。
    virtual void released(const DialogView& view) { (void)view; }

    /// @brief 绘制对话框：遮罩、阴影、卡片、文字与动作按钮都归实现。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const DialogView& view) = 0;
};

/// @brief 当前设计语言包提供的对话框外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<DialogVisual> createDialogVisual(VisualHost& host);

/// @brief Snackbar 交给自己外观实现的输入快照。
///
/// Snackbar 铺满整个宿主窗口：`bounds` 是控件本地坐标下的整块区域，容器本体由实现在
/// 底部居中算出（`cardBounds()`）。动作按钮与关闭按钮的几何同样归实现：命中哪个目标
/// （`targetAt()`）与绘制共用同一套布局；`kAction` / `kClose` 是目标下标。
struct SnackbarView {
    const Theme& theme;                 ///< 当前主题。
    std::string_view text;              ///< 消息文字；空表示只有容器底板。
    std::string_view action;            ///< 动作按钮文字；空表示没有动作按钮。
    bool closeIcon = false;             ///< 是否显示关闭图标按钮。
    Rect bounds;                        ///< 控件本地坐标下的整块区域（整窗浮层）。
    std::size_t hovered = kNoAction;    ///< 指针悬停的目标下标。
    std::size_t pressed = kNoAction;    ///< 指针按下中的目标下标。
    std::size_t active = kNoAction;     ///< 键盘高亮的目标下标。
    bool focused = false;               ///< Snackbar 是否持有键盘焦点。
    float reveal = 1.0f;                ///< 出现进度：0 完全隐藏，1 完全显示。
    float dpiScale = 1.0f;              ///< 每 DIP 的设备像素数。

    /// @brief "没有目标"的取值。
    static constexpr std::size_t kNoAction = static_cast<std::size_t>(-1);
    /// @brief 动作按钮的目标下标。
    static constexpr std::size_t kAction = 0;
    /// @brief 关闭图标按钮的目标下标。
    static constexpr std::size_t kClose = 1;
};

/// @brief Snackbar 的外观实现：底部居中的容器、消息文字、动作按钮与关闭按钮都归它画。
///
/// @par 线程安全
/// 仅限 UI 线程。
class SnackbarVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~SnackbarVisual() = default;

    /// @brief 测量 Snackbar 期望的尺寸（容器本体的宽高）。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 容器期望尺寸；作为整窗浮层时由宿主窗口拉伸，这个值只影响按内容定尺寸的宿主。
    virtual Size measure(const SnackbarView& view, Size available) = 0;

    /// @brief 容器本体在本控件本地坐标里的矩形（靠底部居中）。
    /// @param[in] view 输入快照。
    /// @return 容器矩形；空间不足时为空矩形。
    virtual Rect cardBounds(const SnackbarView& view) const = 0;

    /// @brief 某个可交互目标在本控件本地坐标里的矩形。
    /// @param[in] view 输入快照。
    /// @param[in] target 目标下标：`SnackbarView::kAction` 或 `SnackbarView::kClose`。
    /// @return 目标矩形；没有该目标时为空矩形。
    virtual Rect targetBounds(const SnackbarView& view, std::size_t target) const = 0;

    /// @brief 本控件本地坐标下的可交互目标。
    /// @param[in] view 输入快照（几何以 `view.bounds` 为准）。
    /// @param[in] point 控件本地坐标。
    /// @return 命中的目标下标；落在目标外时返回 `SnackbarView::kNoAction`。
    virtual std::size_t targetAt(const SnackbarView& view, Point point) const = 0;

    /// @brief 容器表面形状，用于命中几何。
    /// @param[in] view 输入快照。
    /// @return 容器轮廓形状。
    virtual Shape surface(const SnackbarView& view) const = 0;

    /// @brief 交互状态变化：实现在这里起自己的过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const SnackbarView& view) = 0;

    /// @brief 指针在某个目标上按下。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void pressed(const SnackbarView& view, Point position) {
        (void)view;
        (void)position;
    }

    /// @brief 指针抬起或按下被取消。
    /// @param[in] view 输入快照。
    virtual void released(const SnackbarView& view) { (void)view; }

    /// @brief 绘制 Snackbar：阴影、容器、消息文字、动作按钮与关闭按钮都归实现。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const SnackbarView& view) = 0;
};

/// @brief 当前设计语言包提供的 Snackbar 外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<SnackbarVisual> createSnackbarVisual(VisualHost& host);

/// @brief FAB 的尺寸与形态（设计 05 §7.1.19）。
enum class FabSize : std::uint8_t {
    Small,    ///< 40×40，圆角 12，图标 24。
    Regular,  ///< 56×56，圆角 16，图标 24；默认形态。
    Large,    ///< 96×96，圆角 28，图标 36。
    Extended, ///< 高 56、最小宽 80，圆角 16，带标签（可带图标）。
};

/// @brief FAB 交给自己外观实现的输入快照。
struct FabView {
    const Theme& theme;              ///< 当前主题（配色、字号、形状、动效）。
    std::string_view label;          ///< 扩展 FAB 的标签；非空时按扩展形态排版。
    Rect bounds;                     ///< 控件本地坐标下的容器矩形。
    float dpiScale = 1.0f;           ///< 设备像素比，用于排版与像素对齐。
    FabSize size = FabSize::Regular; ///< 尺寸与形态。
    std::string_view variant;        ///< 配色样式名；空表示 primary。
    bool hasIcon = false;            ///< 是否挂着图标子元素。
    bool enabled = true;             ///< 是否可用。
    bool hovered = false;            ///< 指针是否悬停。
    bool pressed = false;            ///< 是否被按下。
    bool focused = false;            ///< 是否持有键盘焦点。
};

/// @brief FAB 的外观实现：容器、阴影、状态层、水波纹、焦点环与标签都归它画。
///
/// 图标是挂载的子元素，由控件按 `iconBounds()` 摆放并写入 `currentColor`；其余绘制
/// 全部归实现，控件只负责转发状态。
class FabVisual {
public:
    /// @brief 析构；实现可以在析构时释放自己的动画状态。
    virtual ~FabVisual() = default;

    /// @brief 测量 FAB 期望的尺寸（含实现自己的内边距与最小尺寸）。
    /// @param[in] view 输入快照。
    /// @param[in] available 内边距盒的可用尺寸，宽高可能为无穷。
    /// @param[in] content 已测量的图标子元素尺寸；没有挂载图标时为空。
    /// @return 期望尺寸。
    virtual Size measure(const FabView& view,
                         Size available,
                         std::optional<Size> content) = 0;

    /// @brief 图标槽在本控件本地坐标里的矩形。
    /// @param[in] view 输入快照。
    /// @return 图标槽矩形；没有图标时为空矩形。
    virtual Rect iconBounds(const FabView& view) const = 0;

    /// @brief 容器轮廓：命中范围与祖先裁剪要用它。
    /// @param[in] view 输入快照。
    /// @return 容器形状；空形状表示整块矩形。
    virtual Shape surface(const FabView& view) const = 0;

    /// @brief 交互状态变化：实现在这里决定"该动到哪儿、用多长"。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const FabView& view) = 0;

    /// @brief 指针在控件上按下。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void pressed(const FabView& view, Point position) = 0;

    /// @brief 指针在控件上抬起或按下被取消。
    /// @param[in] view 输入快照。
    virtual void released(const FabView& view) = 0;

    /// @brief 当前状态下的内容颜色。
    ///
    /// 控件把它写进图标子元素的 `currentColor`；标签文字与状态层也用同一颜色。
    /// @param[in] view 输入快照。
    /// @return 图标与标签颜色。
    virtual Color contentColor(const FabView& view) const = 0;

    /// @brief 绘制 FAB：阴影、容器、状态层、水波纹、焦点环与标签都归实现。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const FabView& view) = 0;
};

/// @brief 当前设计语言包提供的 FAB 外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<FabVisual> createFabVisual(VisualHost& host);

/// @brief 徽标交给自己外观实现的输入快照。
struct BadgeView {
    const Theme& theme;    ///< 当前主题（配色、字号、形状、动效）。
    std::string_view text; ///< 徽标文字；空表示小徽标圆点。
    Rect bounds;           ///< 控件本地坐标下的边界矩形。
    float dpiScale = 1.0f; ///< 设备像素比，用于排版与像素对齐。
};

/// @brief 徽标的外观实现：容器形状与标签排版都归它画。
///
/// 徽标是纯状态显示：不参与命中与焦点，外观只随文字与主题变化。
class BadgeVisual {
public:
    /// @brief 析构；实现可以在析构时释放自己的资源。
    virtual ~BadgeVisual() = default;

    /// @brief 测量徽标期望的尺寸。
    ///
    /// 文字为空时是小徽标圆点；非空时是大徽标，宽度随文字增长并受上限约束。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，单位 DIP；宽高可能为无穷。
    /// @return 期望尺寸，单位 DIP。
    virtual Size measure(const BadgeView& view, Size available) = 0;

    /// @brief 绘制徽标：容器与标签都归实现。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const BadgeView& view) = 0;
};

/// @brief 当前设计语言包提供的徽标外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<BadgeVisual> createBadgeVisual(VisualHost& host);

/// @brief 标题栏上的系统按钮。
enum class TitleBarButton : std::uint8_t {
    None,     ///< 不在任何按钮上。
    Minimize, ///< 最小化按钮。
    Maximize, ///< 最大化/还原按钮；已最大化时显示还原图标。
    Close     ///< 关闭按钮。
};

/// @brief 标题栏交给自己外观实现的输入快照。
///
/// 标题栏铺满窗口顶部整行：背景、标题文字、底部分隔线与右侧系统按钮都归实现画。
/// 按钮矩形与命中（`buttonBounds()`/`buttonAt()`）由实现给出，控件据此派发点击与
/// 悬停状态；按钮之外的整条区域是窗口拖拽区。
struct TitleBarView {
    const Theme& theme;           ///< 当前主题（配色、字号、形状、动效）。
    std::string_view title;       ///< 标题文字；空表示不画标题。
    Rect bounds;                  ///< 控件本地坐标下的整条标题栏。
    float dpiScale = 1.0f;        ///< 设备像素比，用于排版与像素对齐。
    bool maximized = false;       ///< 窗口是否已最大化（决定最大化/还原图标）。
    bool showMinimize = true;     ///< 是否显示最小化按钮。
    bool showMaximize = true;     ///< 是否显示最大化/还原按钮。
    bool showClose = true;        ///< 是否显示关闭按钮。
    bool enabled = true;          ///< 标题栏是否可用。
    TitleBarButton hovered = TitleBarButton::None; ///< 指针悬停的按钮。
    TitleBarButton pressed = TitleBarButton::None; ///< 指针按下中的按钮。
    SvgDocument icon;             ///< 标题左侧的应用图标；空表示不画。
};

/// @brief 标题栏的外观实现：背景、标题、分隔线与系统按钮都归它画。
///
/// @par 线程安全
/// 仅限 UI 线程。
class TitleBarVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~TitleBarVisual() = default;

    /// @brief 测量标题栏期望的尺寸。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 期望尺寸；宽度按标题与按钮自然宽度计算，高度为设计包规定的标题栏高度。
    virtual Size measure(const TitleBarView& view, Size available) = 0;

    /// @brief 某个系统按钮在本控件本地坐标里的矩形。
    /// @param[in] view 输入快照。
    /// @param[in] button 按钮种类；`TitleBarButton::None` 或未显示的按钮返回空矩形。
    /// @return 按钮矩形；未显示时为空矩形。
    virtual Rect buttonBounds(const TitleBarView& view, TitleBarButton button) const = 0;

    /// @brief 本控件本地坐标下命中的系统按钮。
    /// @param[in] view 输入快照（几何以 `view.bounds` 为准）。
    /// @param[in] point 控件本地坐标。
    /// @return 命中的按钮；落在按钮外（拖拽区）时返回 `TitleBarButton::None`。
    virtual TitleBarButton buttonAt(const TitleBarView& view, Point point) const = 0;

    /// @brief 交互状态变化：实现在这里起自己的过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const TitleBarView& view) = 0;

    /// @brief 指针在按钮上按下。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void pressed(const TitleBarView& view, Point position) {
        (void)view;
        (void)position;
    }

    /// @brief 指针抬起或按下被取消。
    /// @param[in] view 输入快照。
    virtual void released(const TitleBarView& view) { (void)view; }

    /// @brief 绘制标题栏：背景、标题、分隔线与系统按钮都归实现。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const TitleBarView& view) = 0;
};

/// @brief 当前设计语言包提供的标题栏外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<TitleBarVisual> createTitleBarVisual(VisualHost& host);

/// @brief 拆分视图交给自己外观实现的输入快照。
///
/// 拆分视图的几何与可见性（面板宽度、内容区、遮罩）由控件算好，外观只负责画面板
/// 表面与遮罩两块，因此 `bounds` 是当前要画的那一块的本地矩形（面板宿主或遮罩宿主）。
struct SplitViewView {
    const Theme& theme;       ///< 当前主题（配色、形状、动效）。
    Rect bounds;              ///< 当前绘制区域（面板宿主或遮罩宿主）的本地矩形。
    float dpiScale = 1.0f;    ///< 设备像素比，用于像素对齐。
    bool paneOnRight = false; ///< 面板是否贴在右侧（决定分隔线画在哪一边）。
    bool overlay = false;     ///< 面板是否浮在内容区之上（决定有没有抬升阴影）。
    /// @brief 面板打开进度：0 收起、1 完全打开；开合动画期间连续变化。
    ///
    /// 遮罩的透明度与面板的滑动共用这一条进度：遮罩淡入淡出，面板宽度由控件插值。
    float reveal = 1.0f;
};

/// @brief 拆分视图的外观实现：面板表面与模态遮罩都归它画。
///
/// 控件只报告几何与状态；面板宽度、内容让位、开合动画进度与命中都由控件负责。
class SplitViewVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~SplitViewVisual() = default;

    /// @brief 交互状态变化：实现在这里起自己的过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const SplitViewView& view) { (void)view; }

    /// @brief 绘制面板表面：背景、内缘分隔线与悬浮时的抬升都归实现。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照；`bounds` 是面板宿主矩形。
    virtual void paintPane(PaintContext& context, const SplitViewView& view) = 0;

    /// @brief 绘制模态遮罩（浮层模式打开时盖在内容区上）。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照；`bounds` 是遮罩矩形。
    virtual void paintScrim(PaintContext& context, const SplitViewView& view) = 0;
};

/// @brief 当前设计语言包提供的拆分视图外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<SplitViewVisual> createSplitViewVisual(VisualHost& host);

/// @brief 导航视图交给自己外观实现的输入快照。
///
/// 与 `SplitViewView` 同一分工：控件算好内容区、面板与遮罩的几何，外观只画表面。
/// `bounds` 随绘制调用变化：`paintBackground()` 收到整个导航视图，`paintPane()` 收到
/// 面板矩形，`paintScrim()` 收到遮罩矩形。
struct NavigationViewView {
    const Theme& theme;       ///< 当前主题（配色、形状、动效）。
    Rect bounds;              ///< 当前绘制区域的本地矩形。
    float dpiScale = 1.0f;    ///< 设备像素比，用于像素对齐。
    bool overlay = false;     ///< 面板是否浮在内容区之上（决定有没有抬升阴影）。
    bool compact = false;     ///< 是否处于图标窄栏形态。
    float reveal = 1.0f;      ///< 面板打开进度：0 收起、1 完全打开。
    bool top = false;         ///< 面板是否为内容区顶部的横向导航条（内缘分隔线在底部）。
};

/// @brief 导航视图的外观实现：内容背景、面板表面与模态遮罩都归它画。
class NavigationViewVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~NavigationViewVisual() = default;

    /// @brief 绘制整个导航视图的底色（内容区与面板还没盖住的区域）。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照；`bounds` 是整个控件本地矩形。
    virtual void paintBackground(PaintContext& context, const NavigationViewView& view) = 0;

    /// @brief 绘制面板表面：背景、内缘分隔线与浮层抬升都归实现。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照；`bounds` 是面板矩形。
    virtual void paintPane(PaintContext& context, const NavigationViewView& view) = 0;

    /// @brief 绘制模态遮罩（浮层模式打开时盖在内容区上）。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照；`bounds` 是遮罩矩形。
    virtual void paintScrim(PaintContext& context, const NavigationViewView& view) = 0;
};

/// @brief 当前设计语言包提供的导航视图外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<NavigationViewVisual> createNavigationViewVisual(VisualHost& host);

/// @brief 展开器交给自己外观实现的输入快照。
///
/// 几何由控件算好：`bounds` 是整个容器的本地矩形，`headerExtent` 是标题栏高度；
/// 外观实现据此画容器、标题、箭头与状态反馈，内容区由控件挂载的页面承载件绘制。
struct ExpanderView {
    const Theme& theme;        ///< 当前主题（配色、形状、动效）。
    Rect bounds;               ///< 整个展开器的本地矩形。
    float dpiScale = 1.0f;     ///< 设备像素比，用于排版与像素对齐。
    std::string_view header;   ///< 标题文字；空表示不画标题。
    bool enabled = true;       ///< 是否可用。
    bool hovered = false;      ///< 指针是否悬停在标题栏上。
    bool pressed = false;      ///< 标题栏是否被按下。
    bool focused = false;      ///< 展开器是否持有键盘焦点。
    bool expanded = false;     ///< 目标展开状态。
    bool expandsUp = false;    ///< 内容是否向上展开。
    bool hasContent = false;   ///< 是否设置了内容元素（决定分隔线与圆角形态）。
    float reveal = 0.0f;       ///< 展开进度：0 收起、1 完全展开。
    float headerExtent = 0.0f; ///< 标题栏高度，由控件测量后填入。
};

/// @brief 展开器的外观实现：容器、标题、箭头、状态层/水波纹与焦点环都归它画。
class ExpanderVisual {
public:
    /// @brief 析构；实现可以在这里释放自己的动画状态。
    virtual ~ExpanderVisual() = default;

    /// @brief 测量标题栏期望的尺寸（至少包含标题、留白与尾部箭头）。
    /// @param[in] view 输入快照。
    /// @param[in] available 可用尺寸，宽高可能为无穷。
    /// @return 标题栏期望尺寸。
    virtual Size measureHeader(const ExpanderView& view, Size available) = 0;

    /// @brief 内容区的四边内边距；控件据此摆放内容宿主。
    /// @param[in] view 输入快照。
    /// @return 内边距。
    virtual Thickness contentPadding(const ExpanderView& view) const = 0;

    /// @brief 容器轮廓：命中范围与祖先裁剪要用它。
    /// @param[in] view 输入快照。
    /// @return 容器形状。
    virtual Shape surface(const ExpanderView& view) const = 0;

    /// @brief 交互或展开状态变化：实现在这里起自己的过渡。重复调用必须幂等。
    /// @param[in] view 输入快照。
    virtual void stateChanged(const ExpanderView& view) = 0;

    /// @brief 指针在标题栏上按下。
    /// @param[in] view 输入快照。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void pressed(const ExpanderView& view, Point position) {
        (void)view;
        (void)position;
    }

    /// @brief 指针抬起或按下被取消。
    /// @param[in] view 输入快照。
    virtual void released(const ExpanderView& view) { (void)view; }

    /// @brief 绘制展开器表面：容器、标题、箭头、状态层、水波纹、分隔线与焦点环。
    /// @param[in,out] context 绘制上下文。
    /// @param[in] view 输入快照。
    virtual void paint(PaintContext& context, const ExpanderView& view) = 0;
};

/// @brief 当前设计语言包提供的展开器外观实现。
/// @param[in] host 控件提供的运行环境。
/// @return 新建的实现；包必须返回非空。
std::unique_ptr<ExpanderVisual> createExpanderVisual(VisualHost& host);

} // namespace jewel::style
