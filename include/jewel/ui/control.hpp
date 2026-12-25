#pragma once

/// @file
/// @brief 控件基类 `Control` 与可覆盖的外观属性。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/subscription.hpp>
#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/animation_handle.hpp>
#include <jewel/animation/options.hpp>
#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shadow_style.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/text/font.hpp>
#include <jewel/ui/behaviors/behavior.hpp>
#include <jewel/ui/behaviors/behavior_handle.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/templates/control_template.hpp>
#include <jewel/ui/templates/template_part.hpp>
#include <jewel/ui/widget.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace jewel {

/// @brief 控件基类的前向声明。
class Control;

/// @brief 控件内部访问入口。
namespace detail {
/// @brief 绕过 `protected` 读取控件行为的访问器。
class BehaviorAccess;

/// @brief 装配控件模板的访问器。
class TemplateAccess;

/// @brief 首次使用才创建外观，声明原型和被派生类替换的基类外观不占用动画资源。
/// @tparam Create 设计包提供的外观工厂。
template <auto Create>
class VisualSlot {
public:
    /// @brief 记录宿主，宿主的生命周期覆盖外观。
    /// @param[in] host 当前控件。
    explicit VisualSlot(style::VisualHost& host) noexcept : host_(host) {}

    /// @brief 命中测试也可能先于首次绘制访问外观。
    /// @return 同一控件独占的外观实例。
    auto operator->() const {
        if (!visual_) {
            visual_ = Create(host_);
        }
        return visual_.get();
    }

private:
    style::VisualHost& host_;
    mutable decltype(Create(host_)) visual_;
};
} // namespace detail

/// @brief 控件向模板汇报的交互状态（设计 05 §8.4）。
///
/// 这里只定义模板需要一次性判定的交互词汇。`Checked` 与 `Indeterminate`
/// 之所以在此声明，是因为模板按单个状态值分支；真正拥有它们的控件（例如
/// `ToggleSwitch`）另行暴露自己的属性，由状态管理器（S4.4）把两者合并成
/// 模板订阅的状态组。
enum class ControlState : std::uint8_t {
    Normal,        ///< 默认状态，无悬停、按下或焦点。
    PointerOver,   ///< 指针悬停在本控件或其子树之上。
    Pressed,       ///< 指针主键按下且尚未释放。
    Disabled,      ///< 控件已禁用，不参与命中测试与焦点。
    Focused,       ///< 控件持有键盘焦点。
    Checked,       ///< 两态或三态控件的选中状态。
    Indeterminate  ///< 三态控件的未定状态。
};

/// @brief 具备交互控件所需状态的控件基类。
///
/// 除 `Widget` 的外观与布局能力外，`Control` 还持有启停、Tab 顺序、焦点、
/// 提示元素以及模板与行为覆盖，并在属性变化时维持失效标记的正确性。
///
/// 外观是一组普通属性（设计 05 §8.3）：背景、前景、边框、四角圆角与字体。
/// 空值表示“不覆盖”，控件回退到根据自身属性与主题推导出的值；优先级全库
/// 一致：控件自有属性优先，其次这些外观属性，然后是控件默认值，最后是主题
/// token。内边距与不透明度直接复用 `Widget::padding()` 与
/// `Widget::opacity()`，控件不保留第二份副本。
///
/// @par 线程安全
/// 仅限 UI 线程。
/// @par 生命周期
/// 由 `Ref<T>` 持有；父容器持有子控件，行为与模板实例随控件销毁。
class JEWEL_API Control : public Widget, private style::VisualHost {
public:
    /// @brief 销毁控件、行为与模板实例。
    ~Control() override;

    /// @brief 禁止复制：控件身份与附加行为不可复制。
    Control(const Control&) = delete;

    /// @brief 禁止复制赋值：控件身份与附加行为不可复制。
    Control& operator=(const Control&) = delete;

    /// @brief 设置是否启用。
    /// @param[in] value 为 `false` 时控件跳过命中测试且不能获得焦点。
    /// @return 自身引用。
    Control& enabled(bool value);

    /// @brief 设置父级 Tab 作用域内的顺序。
    /// @param[in] value 序号，越小越靠前。
    /// @return 自身引用。
    Control& tabIndex(int value);

    /// @brief 设置是否可获得键盘焦点。
    /// @param[in] value 为 `true` 时焦点可以落到本控件。
    /// @return 自身引用。
    Control& focusable(bool value);

    /// @brief 设置指针按下时是否取得焦点。
    ///
    /// 默认 `false`：焦点只由键盘（Tab）与程序化 `focus()` 给出，因此用鼠标点按钮不会
    /// 点亮焦点指示。输入型控件（例如 `TextBox`）把它设为 `true`，否则点击后无法输入。
    /// @param[in] value 为 `true` 时指针按下把焦点交给本控件。
    /// @return 自身引用。
    Control& focusOnPress(bool value);

    /// @brief 设置提示元素。
    /// @param[in] value 作为提示显示的元素；空表示没有提示。
    /// @return 自身引用。
    Control& toolTip(Element value);

    /// @brief 设置背景画刷覆盖。
    ///
    /// 空画刷表示不覆盖，控件回退到自身推导出的填充。
    /// @param[in] value 填充画刷。
    /// @return 自身引用。
    Control& background(Brush value);

    /// @brief 设置前景画刷覆盖。
    ///
    /// 空画刷表示不覆盖，控件回退到主题前景色。
    /// @param[in] value 前景画刷。
    /// @return 自身引用。
    Control& foreground(Brush value);

    /// @brief 设置阴影覆盖。
    ///
    /// 颜色全透明的样式表示不覆盖，控件回退到主题给的阴影（多数控件为空）。
    /// @param[in] value 阴影颜色、过渡半径与偏移，长度单位 DIP。
    /// @return 自身引用。
    Control& shadow(ShadowStyle value);

    /// @brief 设置高度层级。
    ///
    /// 层级决定主题给出的阴影与色调表面（设计 08 §5.4）。`shadow()` 的显式覆盖仍然
    /// 优先；`Level0` 没有阴影，是默认值。
    /// @param[in] value 高度层级。
    /// @return 自身引用。
    Control& elevation(style::ElevationLevel value);

    /// @brief 设置四角半径覆盖。
    ///
    /// 零半径是有效取值，因此“不覆盖”用 `std::nullopt` 表达。
    /// @param[in] value 四角半径，单位 DIP；空表示回退到控件默认圆角。
    /// @return 自身引用。
    Control& cornerRadii(std::optional<CornerRadii> value);

    /// @brief 以统一半径设置四角。
    ///
    /// 便捷写法，等价于 `cornerRadii(CornerRadii::uniform(value))`。
    /// @param[in] value 半径，单位 DIP；负值按 0 处理。
    /// @return 自身引用。
    Control& cornerRadius(float value);

    /// @brief 设置四角半径，保留原有平滑度。
    /// @param[in] value 四角半径，单位 DIP。
    /// @return 自身引用。
    Control& cornerRadius(CornerRadii value);

    /// @brief 一次设置四角半径与统一平滑度。
    ///
    /// 半径与平滑度仍是两个独立属性（可分别绑定、分别重置），本方法只是把两次
    /// 写入合成一次调用；后写入者生效，不保存第二份状态。
    /// @param[in] radii 四角半径，单位 DIP。
    /// @param[in] smoothing 四角平滑度，0 为圆弧、1 为连续曲率。
    /// @return 自身引用。
    Control& cornerRadius(CornerRadii radii, float smoothing);

    /// @brief 设置四角平滑度覆盖，用于连续圆角（squircle）。
    ///
    /// 0 是圆弧，1 是连续曲率；中间值把角逐渐“融合”成超椭圆。四角互相独立，
    /// 形状按 `rectShape(bounds, radii, smoothing)` 生成。
    /// @param[in] value 四角平滑度，取值 0 到 1；空表示回退到默认圆弧。
    /// @return 自身引用。
    Control& cornerSmoothing(std::optional<CornerSmoothing> value);

    /// @brief 设置字体覆盖。
    ///
    /// 无效字体（没有字体族）表示不覆盖，控件回退到主题排版 token。它同时是
    /// 细分字体属性的基准值：先取本属性（未设置时取 token），再叠加
    /// `fontFamily()`/`fontSize()`/`fontWeight()`/`fontStyle()` 的覆盖。
    /// @param[in] value 字体，含字号，单位 DIP。
    /// @return 自身引用。
    Control& font(Font value);

    /// @brief 设置主字族覆盖，保留字体原有的回退链。
    /// @param[in] value 字族；空表示不覆盖。
    /// @return 自身引用。
    Control& fontFamily(std::optional<FontFamily> value);

    /// @brief 设置字号覆盖。
    /// @param[in] value 字号，单位 DIP；空表示不覆盖。
    /// @return 自身引用。
    Control& fontSize(std::optional<float> value);

    /// @brief 设置字重覆盖。
    /// @param[in] value 字重；空表示不覆盖。
    /// @return 自身引用。
    Control& fontWeight(std::optional<FontWeight> value);

    /// @brief 设置字形样式覆盖。
    /// @param[in] value `Normal`/`Italic`/`Oblique`；空表示不覆盖。
    /// @return 自身引用。
    Control& fontStyle(std::optional<FontStyle> value);

    /// @brief 设置边框画刷覆盖，四边共用。
    ///
    /// 空画刷沿用主题；无主题边框且未指定宽度时，显式画刷使用 1 DIP。
    /// @param[in] value 画刷。
    /// @return 自身引用。
    Control& borderBrush(Brush value);

    /// @brief 设置四边各不相同的边框宽度。
    ///
    /// 空表示沿用主题，显式零宽度隐藏边框。自定义几何使用四边最大宽度。
    /// @param[in] value 左、上、右、下四边的宽度，单位 DIP。
    /// @return 自身引用。
    Control& borderThickness(std::optional<Thickness> value);

    /// @brief 以统一宽度设置四边边框。
    ///
    /// 便捷写法，等价于 `borderThickness(Thickness::all(value))`；逐边不同的宽度
    /// 仍用 `borderThickness(Thickness)`。
    /// @param[in] value 四边宽度，单位 DIP；负值按 0 处理。
    /// @return 自身引用。
    Control& borderWidth(float value);

    /// @brief 读取背景覆盖。
    /// @return 填充画刷；未覆盖时为空画刷。
    const Brush& background() const noexcept { return background_; }

    /// @brief 读取前景覆盖。
    /// @return 前景画刷；未覆盖时为空画刷。
    const Brush& foreground() const noexcept { return foreground_; }

    /// @brief 读取圆角覆盖。
    /// @return 四角半径；未覆盖时为空。
    const std::optional<CornerRadii>& cornerRadii() const noexcept { return cornerRadii_; }

    /// @brief 读取四角平滑度覆盖。
    /// @return 四角平滑度；未覆盖时为空。
    const std::optional<CornerSmoothing>& cornerSmoothing() const noexcept {
        return cornerSmoothing_;
    }

    /// @brief 读取字体覆盖。
    /// @return 字体；未覆盖时为无效字体。
    const Font& font() const noexcept { return font_; }

    /// @brief 读取主字族覆盖。
    /// @return 字族；未覆盖时为空。
    const std::optional<FontFamily>& fontFamily() const noexcept { return fontFamily_; }

    /// @brief 读取字号覆盖。
    /// @return 字号，单位 DIP；未覆盖时为空。
    const std::optional<float>& fontSize() const noexcept { return fontSize_; }

    /// @brief 读取字重覆盖。
    /// @return 字重；未覆盖时为空。
    const std::optional<FontWeight>& fontWeight() const noexcept { return fontWeight_; }

    /// @brief 读取字形样式覆盖。
    /// @return 字形样式；未覆盖时为空。
    const std::optional<FontStyle>& fontStyle() const noexcept { return fontStyle_; }

    /// @brief 读取边框画刷覆盖。
    /// @return 画刷；未覆盖时为空画刷。
    const Brush& borderBrush() const noexcept { return borderBrush_; }

    /// @brief 读取逐边边框宽度覆盖。
    /// @return 四边宽度；未覆盖时为空。
    const std::optional<Thickness>& borderThickness() const noexcept { return borderThickness_; }

    /// @brief 设置模板键。
    ///
    /// 键会在设计语言的模板注册表中查找。
    /// @param[in] value 模板键；空键表示类型默认模板。
    /// @return 自身引用。
    Control& templateKey(std::string_view value);

    /// @brief 替换控件本应使用的模板。
    /// @param[in] value 模板。
    /// @return 自身引用。
    Control& templateOverride(ControlTemplate value);

    /// @brief 设置控件的无障碍名称。
    ///
    /// 供屏幕阅读器或自动化树使用。它属于属性表，可声明式设置与绑定，但不
    /// 影响布局或绘制。
    /// @param[in] value 无障碍名称。
    /// @return 自身引用。
    Control& name(std::string value);

    /// @brief 读取无障碍名称。
    /// @return 名称引用。
    const std::string& name() const noexcept { return name_; }

    /// @brief 是否启用。
    /// @return 启用时为 `true`。
    bool isEnabled() const noexcept { return enabled_; }

    /// @brief Tab 顺序。
    /// @return Tab 序号。
    int tabIndex() const noexcept { return tabIndex_; }

    /// @brief 是否可获得焦点。
    /// @return 可获得焦点时为 `true`。
    bool isFocusable() const noexcept { return focusable_; }

    /// @brief 指针按下是否取得焦点。
    /// @return 指针按下会聚焦本控件时为 `true`。
    bool isFocusOnPress() const noexcept { return focusOnPress_; }

    /// @brief 当前是否持有键盘焦点。
    /// @return 在所属窗口中获得焦点时为 `true`。
    bool isFocused() const noexcept { return focused_; }

    /// @brief 指针是否悬停在本控件或其子树上（设计 05 §9.1）。
    /// @return 悬停时为 `true`。
    bool isPointerOver() const;

    /// @brief 指针主键是否在本控件上按下且尚未释放。
    /// @return 按下状态时为 `true`。
    bool isPressed() const;

    /// @brief 由实时输入状态派生的交互状态。
    ///
    /// 优先级从高到低为禁用、按下、悬停、焦点，模板只需依赖一个值。
    /// @return 当前交互状态。
    ControlState controlState() const;

    /// @brief 提示元素。
    /// @return 提示元素引用；没有时无效。
    const Element& toolTip() const noexcept { return toolTip_; }

    /// @brief 当前模板键。
    /// @return 模板键。
    std::string_view templateKey() const noexcept { return templateKey_; }

    /// @brief 当前模板覆盖。
    /// @return 模板引用。
    const ControlTemplate& templateOverride() const noexcept { return templateOverride_; }

    /// @brief 是否通过模板实例绘制自身。
    ///
    /// 为 `true` 时跳过控件自身的 `paint()`，用户看到的是模板树。
    /// @return 存在模板实例时为 `true`。
    bool hasTemplateInstance() const noexcept { return templateInstance_ != nullptr; }

    /// @brief 查找模板实例中挂载的部件控件。
    /// @tparam T 期望的控件类型。
    /// @param[in] name 部件名。
    /// @return 类型匹配的部件；模板未声明或类型不符时返回 `nullptr`。
    template <class T>
    T* part(std::string_view name) const {
        static_assert(std::is_base_of_v<Widget, T>, "a template part is a widget");
        return dynamic_cast<T*>(findPart(name));
    }

    /// @brief 构造并附加一个行为。
    ///
    /// 控件拥有该行为，分离或销毁控件时一并销毁。
    /// @tparam B 行为类型。
    /// @tparam Args 构造参数类型。
    /// @param[in] args 传给行为构造函数的参数。
    /// @return 附加句柄；同类型行为已存在或控件正在析构时返回空句柄。
    template <class B, class... Args>
    BehaviorHandle attach(Args&&... args) {
        static_assert(std::is_base_of_v<Behavior, B>, "attach<T> requires a Behavior type");
        // 每种行为只允许一个实例：两个相同手势处理器会看到同一批事件，
        // 且无法确定顺序。
        if (nextBehaviorId_ == 0 || hasBehaviorType(behaviorTypeOf<B>())) {
            return BehaviorHandle{};
        }
        auto behavior = std::make_shared<B>(std::forward<Args>(args)...);
        BehaviorHandle handle = adoptBehavior(behaviorTypeOf<B>(), behavior);
        behavior->onAttached(*this);
        return handle;
    }

    /// @brief 立即分离一个行为并调用其 `onDetached`。
    /// @param[in,out] handle 附加句柄；交出后其析构函数无需再处理。
    void detach(BehaviorHandle&& handle);

    /// @brief 按附加标识分离行为。
    /// @param[in] id 附加标识，用于已释放的句柄。
    void detachById(std::uint64_t id);

    /// @brief 判断指定类型的行为是否已附加。
    /// @param[in] type 行为类型标识。
    /// @return 已附加时为 `true`。
    bool hasBehaviorType(TypeId type) const;

    /// @brief 已附加行为数量。
    /// @return 行为数量；供诊断与测试使用。
    std::size_t behaviorCount() const noexcept { return behaviors_.size(); }

protected:
    /// @brief 基类默认组由管道统一采集，派生类型只追加自身属性。
    /// @param[in,out] entries 接收控件专有属性。
    void collectDeclaredValues(std::vector<PropertyEntry>& entries) const { (void)entries; }

    /// @brief 在指定调度器上构造控件。
    /// @param[in] dispatcher 所属调度器。
    explicit Control(Dispatcher& dispatcher);

    /// @brief 构造分离控件，供声明式构建器使用。
    Control() noexcept = default;

    /// @brief 新模板应用后调用。
    ///
    /// 协调器保证它与模板展开的顺序。
    virtual void onApplyTemplate() {}

    /// @brief 控件在代码中自带的模板。
    ///
    /// 注册表优先于它，因此设计语言或应用无需修改控件即可替换。
    /// @return 默认模板；默认实现返回空模板。
    virtual ControlTemplate buildDefaultTemplate() const { return {}; }

    /// @brief 本控件作为外观实现的运行环境。
    ///
    /// 控件把它交给设计包的 `create*Visual()`；实现的动画、锚定变量与外观覆盖合并都经由
    /// 这个接口回到控件。
    /// @return 运行环境引用，生命周期与控件相同。
    style::VisualHost& visualHost() noexcept { return *this; }

    /// @brief 声明一个锚定变量：动画直接写它，写完让本控件失效重绘。
    ///
    /// 过渡值（蒙版强度、进度、透明度……）不是属性，也不该占属性表一格；有了它，
    /// 控件只要把返回值存成成员，`anim::tween(成员, ...)` 就能用，`paint()` 直接读值。
    /// @tparam T 值的类型。
    /// @param[in] initial 初始值。
    /// @return 锚定变量。
    template <class T>
    anim::AnimatedValue<T> animatedValue(T initial) {
        anim::AnimatedValue<T> value{std::move(initial)};
        value.onChanged([this] { invalidatePaint(); });
        return value;
    }

    /// @brief 在所属窗口的调度器上启动一段动画。
    ///
    /// 控件不自己持有时钟：调度器由窗口（控件树的根）提供，每帧推进。控件还没挂进窗口
    /// 时没有时钟可推进，此时直接落到动画终点，界面不会停在过渡中间。
    /// @param[in] animation 动画。
    /// @param[in] options 播放选项。
    /// @return 播放句柄；没有时钟时返回空句柄。
    anim::AnimationHandle animate(anim::Animation animation,
                                  anim::AnimationOptions options = {});

    /// @brief 是否绘制控件自身内容。
    ///
    /// 显示模板实例的控件不得再绘制自身主体；此时模板就是视觉树。
    /// @return 没有模板实例时为 `true`。
    bool paintsOwnVisual() const override { return !hasTemplateInstance(); }

    // 覆盖解析：每个函数接收控件根据自身属性与主题推导出的值，返回实际
    // 绘制值。控件在绘制方法中调用它们，而不是反复判断外观属性是否已设置。
    Brush resolveBackground(const Brush& tokenFill) const;
    Brush resolveForeground(const Brush& tokenForeground) const;
    StrokeStyle resolveBorder(const StrokeStyle& tokenBorder) const;
    ShadowStyle resolveShadow(const ShadowStyle& tokenShadow) const;
    /// @brief 当前高度层级对应的主题阴影。
    ///
    /// `shadow()` 没有覆盖时，控件把它作为 `resolveShadow()` 的令牌参数。
    /// @return 主题给的阴影；`Level0` 返回空样式。
    ShadowStyle elevationShadow() const;
    /// @brief 在各边的主题值上独立应用画刷、宽度和线型覆盖。
    /// @param[in] tokenBorder 设计语言或控件默认给的边框。
    /// @return 可直接交给 `PaintContext::drawBorder` 的逐边样式。
    BorderStyle resolveBorderStyle(const BorderStyle& tokenBorder) const;
    CornerRadii resolveCornerRadii(const CornerRadii& tokenCorners) const;
    CornerSmoothing resolveCornerSmoothing(const CornerSmoothing& tokenSmoothing) const;
    Font resolveFont(const Font& tokenFont) const;

    /// @brief 命中测试使用的形状。
    ///
    /// 显式的 `hitTestShape()` 优先；没有显式形状时用 `surfaceGeometry()`，因此圆角
    /// 容器的命中范围与画面一致。
    /// @return 用于命中的形状；两者都为空时沿用矩形边界。
    Shape hitGeometry() const override;

    /// @brief 控件表面在命中与描边中使用的形状。
    ///
    /// 默认返回空形状（沿用矩形）。画圆角或任意几何表面的控件覆盖它，并复用绘制时
    /// 的同一份几何。
    /// @return 表面形状。
    virtual Shape surfaceGeometry() const { return {}; }

    /// @brief 可用状态变化之后的回调。
    ///
    /// 组合型控件（例如内部挂着文本框的数字输入框）在这里把可用状态同步给子控件；
    /// 普通控件不需要覆盖。默认什么也不做。
    /// @param[in] enabled 新的可用状态。
    virtual void onEnabledChanged(bool enabled) { (void)enabled; }

    /// @brief 在 `Widget` 属性之上追加控件属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    friend class detail::InputAccess;
    friend class detail::WidgetAccess;

    // --- 外观实现的运行环境（`style::VisualHost`）---
    //
    // 设计包的实现不能依赖 `jewel_ui`，所以这些能力都经由这个虚接口回给控件：动画照旧由
    // 控件登记播放句柄，外观覆盖也照旧由控件按令牌合并。放在 `Control` 里实现一次，所有
    // 控件（present 与将来）都自动可用，不会再出现"某个控件忘了转发某一项覆盖"。
    anim::AnimationHandle animateVisual(anim::Animation animation) override {
        return animate(std::move(animation));
    }
    anim::AnimatedValue<float> createAnimatedValue(float initial) override {
        return animatedValue(initial);
    }
    Brush resolveVisualBackground(const Brush& tokenFill) const override {
        return resolveBackground(tokenFill);
    }
    Brush resolveVisualForeground(const Brush& tokenForeground) const override {
        return resolveForeground(tokenForeground);
    }
    BorderStyle resolveVisualBorder(const BorderStyle& tokenBorder) const override {
        return resolveBorderStyle(tokenBorder);
    }
    ShadowStyle resolveVisualShadow(const ShadowStyle& tokenShadow) const override {
        return resolveShadow(tokenShadow);
    }
    CornerRadii resolveVisualCorners(const CornerRadii& tokenCorners) const override {
        return resolveCornerRadii(tokenCorners);
    }
    CornerSmoothing resolveVisualSmoothing(const CornerSmoothing& tokenSmoothing) const override {
        return resolveCornerSmoothing(tokenSmoothing);
    }
    Font resolveVisualFont(const Font& tokenFont) const override {
        return resolveFont(tokenFont);
    }

    struct AttachedBehavior {
        std::uint64_t id = 0;
        TypeId type;
        std::shared_ptr<Behavior> behavior;
        std::shared_ptr<const detail::BehaviorDeclaration> declaration;
    };

    BehaviorHandle adoptBehavior(TypeId type, std::shared_ptr<Behavior> behavior);

    // 下方属性键背后的原始写入函数。
    void writeEnabled(bool value);
    void writeFocusable(bool value);
    void writeFocusOnPress(bool value);
    void writeTabIndex(int value);
    void writeBackground(Brush value);
    void writeForeground(Brush value);
    void writeShadow(ShadowStyle value);
    void writeElevation(style::ElevationLevel value);
    void writeBorderBrush(Brush value);
    void writeBorderThickness(std::optional<Thickness> value);
    void writeCornerRadii(std::optional<CornerRadii> value);
    void writeCornerSmoothing(std::optional<CornerSmoothing> value);
    void writeFont(Font value);
    void writeFontFamily(std::optional<FontFamily> value);
    void writeFontSize(std::optional<float> value);
    void writeFontWeight(std::optional<FontWeight> value);
    void writeFontStyle(std::optional<FontStyle> value);
    void writeTemplateKey(std::string value);
    void writeName(std::string value);

    Brush backgroundValue() const { return background_; }

    Brush foregroundValue() const { return foreground_; }

    ShadowStyle shadowValue() const { return shadow_; }
    style::ElevationLevel elevationValue() const { return elevation_; }

    Brush borderBrushValue() const { return borderBrush_; }

    std::optional<Thickness> borderThicknessValue() const { return borderThickness_; }

    std::optional<CornerRadii> cornerRadiiValue() const { return cornerRadii_; }

    std::optional<CornerSmoothing> cornerSmoothingValue() const { return cornerSmoothing_; }

    Font fontValue() const { return font_; }

    std::optional<FontFamily> fontFamilyValue() const { return fontFamily_; }

    std::optional<float> fontSizeValue() const { return fontSize_; }

    std::optional<FontWeight> fontWeightValue() const { return fontWeight_; }

    std::optional<FontStyle> fontStyleValue() const { return fontStyle_; }

    std::string templateKeyValue() const { return templateKey_; }

    std::string nameValue() const { return name_; }

public:
    /// @brief 启用状态属性键（设计 05 §3.4）。
    static inline const PropertyDescriptor<bool> EnabledProperty =
        detail::makeProperty<bool, Control, &Control::writeEnabled, &Control::isEnabled>(
            "Control.Enabled", Invalidation::Paint);

    /// @brief 可获得焦点属性键。
    static inline const PropertyDescriptor<bool> FocusableProperty =
        detail::makeProperty<bool, Control, &Control::writeFocusable, &Control::isFocusable>(
            "Control.Focusable", Invalidation::None);

    /// @brief 指针按下是否取得焦点属性键。
    ///
    /// 默认 `false`，输入型控件把自己设为 `true`（设计 05 §9.2）。
    static inline const PropertyDescriptor<bool> FocusOnPressProperty =
        detail::makeProperty<bool, Control, &Control::writeFocusOnPress,
                              &Control::isFocusOnPress>("Control.FocusOnPress",
                                                        Invalidation::None);

    /// @brief Tab 顺序属性键。
    static inline const PropertyDescriptor<int> TabIndexProperty =
        detail::makeProperty<int, Control, &Control::writeTabIndex, &Control::tabIndex>(
            "Control.TabIndex", Invalidation::None);

    /// @brief 无障碍名称属性键。
    static inline const PropertyDescriptor<std::string> NameProperty =
        detail::makeProperty<std::string, Control, &Control::writeName, &Control::nameValue>(
            "Control.Name", Invalidation::None);

    /// @brief 模板键属性键。
    static inline const PropertyDescriptor<std::string> TemplateKeyProperty = detail::
        makeProperty<std::string, Control, &Control::writeTemplateKey, &Control::templateKeyValue>(
            "Control.TemplateKey", Invalidation::Measure);

    /// @brief 背景属性键。
    ///
    /// 背景只影响绘制，写入后只使绘制失效。
    static inline const PropertyDescriptor<Brush> BackgroundProperty =
        detail::makeProperty<Brush, Control, &Control::writeBackground, &Control::backgroundValue>(
            "Control.Background", Invalidation::Paint);

    /// @brief 前景属性键。
    ///
    /// 前景只影响绘制，写入后只使绘制失效。
    static inline const PropertyDescriptor<Brush> ForegroundProperty =
        detail::makeProperty<Brush, Control, &Control::writeForeground, &Control::foregroundValue>(
            "Control.Foreground", Invalidation::Paint);

    /// @brief 阴影属性键。
    ///
    /// 阴影只影响绘制，写入后只使绘制失效。
    static inline const PropertyDescriptor<ShadowStyle> ShadowProperty =
        detail::makeProperty<ShadowStyle, Control, &Control::writeShadow, &Control::shadowValue>(
            "Control.Shadow", Invalidation::Paint);

    /// @brief 高度层级属性键。
    ///
    /// 层级只影响绘制（阴影与色调表面），写入后只使绘制失效。
    static inline const PropertyDescriptor<style::ElevationLevel> ElevationProperty =
        detail::makeProperty<style::ElevationLevel, Control, &Control::writeElevation,
                              &Control::elevationValue>("Control.Elevation", Invalidation::Paint);

    /// @brief 边框虚线覆盖；显式空模式表示实线。
    static inline const AttachedProperty<DashStyle> BorderDashProperty{
        "Control.BorderDash", {}, Invalidation::Paint};
    /// @brief 边框端点覆盖。
    static inline const AttachedProperty<LineCap> BorderLineCapProperty{
        "Control.BorderLineCap", LineCap::Butt, Invalidation::Paint};
    /// @brief 边框连接方式覆盖。
    static inline const AttachedProperty<LineJoin> BorderLineJoinProperty{
        "Control.BorderLineJoin", LineJoin::Miter, Invalidation::Paint};
    /// @brief 斜接长度限制覆盖。
    static inline const AttachedProperty<float> BorderMiterLimitProperty{
        "Control.BorderMiterLimit", 4.0f, Invalidation::Paint};
    /// @brief 自定义几何的描边中线偏移，单位 DIP。
    static inline const AttachedProperty<float> BorderOffsetProperty{
        "Control.BorderOffset", 0.0f, Invalidation::Paint};
    /// @brief 边框随几何缩放的方式。
    static inline const AttachedProperty<StrokeScaling> BorderScalingProperty{
        "Control.BorderScaling", StrokeScaling::ScaleWithShape, Invalidation::Paint};

    /// @brief 逐边边框画刷属性键。
    ///
    /// 只影响绘制。
    static inline const PropertyDescriptor<Brush> BorderBrushProperty = detail::makeProperty<
        Brush,
        Control,
        &Control::writeBorderBrush,
        &Control::borderBrushValue>("Control.BorderBrush", Invalidation::Paint);

    /// @brief 逐边边框宽度属性键。
    ///
    /// 四边宽度互不相同，拐角按 CSS 规则填充；影响绘制与命中形状。
    static inline const PropertyDescriptor<std::optional<Thickness>> BorderThicknessProperty =
        detail::makeProperty<std::optional<Thickness>,
                             Control,
                             &Control::writeBorderThickness,
                             &Control::borderThicknessValue>("Control.BorderThickness",
                                                             Invalidation::Paint);

    /// @brief 四角圆角属性键。
    ///
    /// 圆角只改变绘制形状；命中测试用同一形状实时判断，不需要重新排列。
    static inline const PropertyDescriptor<std::optional<CornerRadii>> CornerRadiiProperty =
        detail::makeProperty<std::optional<CornerRadii>,
                             Control,
                             &Control::writeCornerRadii,
                             &Control::cornerRadiiValue>("Control.CornerRadii",
                                                         Invalidation::Paint);

    /// @brief 四角平滑度属性键。
    ///
    /// 平滑度只改变形状的 SDF 轮廓，属于绘制。
    static inline const PropertyDescriptor<std::optional<CornerSmoothing>> CornerSmoothingProperty =
        detail::makeProperty<std::optional<CornerSmoothing>,
                             Control,
                             &Control::writeCornerSmoothing,
                             &Control::cornerSmoothingValue>("Control.CornerSmoothing",
                                                             Invalidation::Paint);

    /// @brief 字体属性键。
    ///
    /// 字体是排版输入，写入后使测量失效；细分字体属性以它为基准。
    static inline const PropertyDescriptor<Font> FontProperty =
        detail::makeProperty<Font, Control, &Control::writeFont, &Control::fontValue>(
            "Control.Font", Invalidation::Measure);

    /// @brief 主字族属性键。
    ///
    /// 只替换主字族，回退链保持不变；是排版输入。
    static inline const PropertyDescriptor<std::optional<FontFamily>> FontFamilyProperty =
        detail::makeProperty<std::optional<FontFamily>,
                             Control,
                             &Control::writeFontFamily,
                             &Control::fontFamilyValue>("Control.FontFamily",
                                                        Invalidation::Measure);

    /// @brief 字号属性键。
    ///
    /// 是排版输入，写入后使测量失效。
    static inline const PropertyDescriptor<std::optional<float>> FontSizeProperty =
        detail::makeProperty<std::optional<float>,
                             Control,
                             &Control::writeFontSize,
                             &Control::fontSizeValue>("Control.FontSize", Invalidation::Measure);

    /// @brief 字重属性键。
    ///
    /// 是排版输入，写入后使测量失效。
    static inline const PropertyDescriptor<std::optional<FontWeight>> FontWeightProperty =
        detail::makeProperty<std::optional<FontWeight>,
                             Control,
                             &Control::writeFontWeight,
                             &Control::fontWeightValue>("Control.FontWeight",
                                                        Invalidation::Measure);

    /// @brief 字形样式属性键。
    ///
    /// 是排版输入，写入后使测量失效。
    static inline const PropertyDescriptor<std::optional<FontStyle>> FontStyleProperty =
        detail::makeProperty<std::optional<FontStyle>,
                             Control,
                             &Control::writeFontStyle,
                             &Control::fontStyleValue>("Control.FontStyle",
                                                       Invalidation::Measure);

private:
    // 当前模板实例化时记录的一个部件。
    struct TemplatePartEntry {
        std::string name;
        Widget* widget = nullptr;
    };

    Widget* findPart(std::string_view name) const;

    friend class detail::BehaviorAccess;
    friend class detail::TemplateAccess;

    std::string templateKey_;
    std::string name_;
    Element toolTip_;
    ControlTemplate templateOverride_;
    Brush background_;
    Brush foreground_;
    ShadowStyle shadow_;
    style::ElevationLevel elevation_ = style::ElevationLevel::Level0;
    Brush borderBrush_;
    std::optional<Thickness> borderThickness_;
    std::optional<CornerRadii> cornerRadii_;
    std::optional<CornerSmoothing> cornerSmoothing_;
    Font font_;
    std::optional<FontFamily> fontFamily_;
    std::optional<float> fontSize_;
    std::optional<FontWeight> fontWeight_;
    std::optional<FontStyle> fontStyle_;
    std::vector<AttachedBehavior> behaviors_;
    // 控件自己发起的动画：句柄是播放状态的所有者，丢掉就停，因此留在这里直到播完。
    std::vector<anim::AnimationHandle> animations_;
    std::uint64_t nextBehaviorId_ = 1;
    int tabIndex_ = 0;
    bool enabled_ = true;
    bool focusable_ = true;
    bool focusOnPress_ = false;
    bool focused_ = false;

    // 仅通过校验的模板需要运行时状态。订阅先于部件和模板销毁。
    struct TemplateInstance {
        Ref<Widget> root;
        ControlTemplate applied;
        std::vector<TemplatePartEntry> parts;
        std::vector<Subscription> bindings;
    };
    std::unique_ptr<TemplateInstance> templateInstance_;
    // 全表修订号决定是否重新查找，命中项修订号决定是否重建。0 表示未命中。
    std::uint64_t checkedRegistryRevision_ = 0;
    std::uint64_t resolvedEntryRevision_ = 0;
    bool templateApplied_ = false;
};

} // namespace jewel
