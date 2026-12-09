#pragma once

/// @file
/// @brief 按钮控件 `Button`：主题驱动的填充按钮与点击回调。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/property_key.hpp>
#include <jewel/ui/visual_states.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace jewel {

/// @brief 推式按钮（设计 05 §7.1）。
///
/// 外观有五种 MD3 变体（`Variant`），默认是填充按钮：`Primary` 表面、`OnPrimary`
/// 文字、全圆角（40 DIP 高、24 DIP 水平内边距、`LabelLarge` 字号），外加悬停/按下
/// 状态蒙版与键盘焦点指示。颜色、圆角与高度全部来自主题，模式切换无需改动控件代码，
/// 控件也不保存任何字面量。
///
/// 按钮不持有绘制属性：填充、文字色、轮廓、字体与圆角都是 `Control` 的外观属性
/// （设计 05 §8.3）。显式属性会覆盖变体的令牌，因此仍然可以逐项微调：
///
/// @code{.cpp}
/// Button("Save").variant(Button::Variant::Outlined);
/// Button("Save").border(StrokeStyle{.width = 2.0f, .brush = outline});
/// @endcode
///
/// 内容有两种形式：`text()` 让按钮用主题的 `LabelLarge` 字号自绘标签；
/// `content()` 挂载普通子元素并由子元素自绘（模板绑定在 S4.4 落地前，画刷归
/// 子元素自己所有）。
///
/// @par 状态与过渡
/// 外观状态有两组并行：`CommonState`（普通 / 悬停 / 按下）与 `FocusState`。控件在输入
/// 到达时主动 `goToState()`，状态进入动作把三个**锚定变量**（`hover_`/`press_`/`focus_`）
/// 动到目标值；这三个值不是属性，只在 `paint()` 里被读成蒙版强度与焦点环透明度。
/// 因此状态可以同时成立，过渡可以互相打断而不会打架（同一锚变量上的新动画自动替换旧的）。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；点击回调在控件存活期间有效，替换后旧的 `std::function`
/// 随之释放。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Button : public ContentControl {
public:
    /// @brief MD3 的常用按钮类型（`md.comp.*-button` 的五个种类）。
    ///
    /// 变体只决定令牌：容器色、标签色、状态层色、轮廓与高度层级都按它取主题，
    /// 交互与点击行为完全一致。
    enum class Variant : std::uint8_t {
        Filled,   ///< `primary` 容器、`on-primary` 标签，无轮廓。
        Tonal,    ///< `secondary-container` 容器、`on-secondary-container` 标签。
        Outlined, ///< 透明容器、`primary` 标签、1 DIP `outline` 轮廓（聚焦转 `primary`）。
        Text,     ///< 透明容器、`primary` 标签、无轮廓，水平内边距收窄到 12 DIP。
        Elevated, ///< `surface-container-low` 容器、`primary` 标签、高度 1（悬停 2）。
    };

    /// @brief 主状态组：同一时刻只有一个是当前状态。
    enum class CommonState : std::uint8_t {
        Normal,      ///< 指针不在按钮上，也没有按下。
        PointerOver, ///< 指针悬停在按钮上。
        Pressed,     ///< 指针主键在按钮上按下且尚未释放。
    };

    /// @brief 焦点状态组：与主状态组并行，互不影响。
    enum class FocusState : std::uint8_t {
        Unfocused, ///< 没有键盘焦点。
        Focused,   ///< 持有键盘焦点。
    };

    /// @brief 点击回调类型。
    ///
    /// `args` 携带来源控件，因此一个处理器可以为一组按钮服务。
    using ClickHandler = std::function<void(const RoutedEventArgs&)>;

    /// @brief 构造空按钮，既无文本也无内容。
    Button() noexcept = default;

    /// @brief 以纯文本构造按钮。
    /// @param text 标签文本，按 UTF-8 保存。
    explicit Button(std::string text);

    /// @brief 以声明式子元素构造按钮。
    /// @param content 子元素，挂载后自绘。
    explicit Button(Element content);

    /// @brief 在指定调度器上构造空按钮。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Button(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Button` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Button>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }

    /// @brief 设置由按钮自绘的标签。
    /// @param value 标签文本；空字符串表示不绘制标签。
    /// @return 自身引用，便于链式调用。
    Button& text(std::string value);

    /// @brief 设置点击回调。
    /// @param handler 点击时调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    Button& onClick(ClickHandler handler);

    /// @brief 设置按钮变体。
    ///
    /// 只换令牌，不改行为与尺寸（`Text` 变体的水平内边距按 MD3 收窄到 12 DIP）。
    /// @param value 变体。
    /// @return 自身引用，便于链式调用。
    Button& variant(Variant value);

    /// @brief 当前变体。
    /// @return 变体；默认 `Variant::Filled`。
    Variant variant() const noexcept { return variant_; }

    /// @brief 当前标签文本。
    /// @return 标签文本的引用；未设置时为空。
    const std::string& text() const noexcept { return text_; }

    /// @brief 当前主状态。
    /// @return 组内当前状态；用于模板分支与诊断。
    CommonState commonState() const { return states_.currentState<CommonState>(); }

    /// @brief 当前焦点状态。
    /// @return 组内当前状态；与主状态并行成立。
    FocusState focusState() const { return states_.currentState<FocusState>(); }

private:
    std::string textValue() const { return text_; }
    Variant variantValue() const noexcept { return variant_; }
    void writeText(std::string value);
    void writeVariant(Variant value);

public:
    // 属性标识（设计 05 §3.4）。点击处理器留在载荷中：键无法比较
    // `std::function`，且行为不是可观察的值。
    /// @brief 属性标识：按钮文本。
    ///
    /// 写入该键会触发重新测量；`Element` 值与 `Binding` 都经由它写入。
    /// @param Text 名称实参 `"Button.Text"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Button.Text"` 为名的属性标识。
    static inline const PropertyKey<std::string> TextKey =
        detail::makeProperty<std::string, Button, &Button::writeText, &Button::textValue>(
            "Button.Text", Invalidation::Measure);

    /// @brief 属性标识：按钮变体。
    ///
    /// 写入该键只触发重绘；`Text` 变体的内边距不同，因此同时置测量失效。
    /// @param Variant 名称实参 `"Button.Variant"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Button.Variant"` 为名的属性标识。
    static inline const PropertyKey<Variant> VariantKey =
        detail::makeProperty<Variant, Button, &Button::writeVariant, &Button::variantValue>(
            "Button.Variant", Invalidation::Measure);

    /// @brief 触发一次点击，效果与完成一次按压相同。
    ///
    /// 指针与键盘输入最终都汇聚到这里，处理器因此只有一条调用路径。
    void performClick();

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void onPointerEvent(PointerEventArgs& args) override;
    void onKeyEvent(KeyEventArgs& args) override;
    void onFocusChanged(FocusEventArgs& args) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    void applyCommand(const Command& command) override;
    /// @brief 药丸表面：命中范围与画面一致，圆角以外不吃指针事件。
    /// @return 按钮表面的形状。
    Shape surfaceGeometry() const override { return surface(); }
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;
    void applyElement(const detail::ElementPayload& payload) override;

private:
    Shape surface() const;
    Brush resolvedBackground() const;
    Brush resolvedForeground() const;
    // 状态层（悬停蒙版）的颜色角色：与标签同色，MD3 如此。
    style::ColorRole stateLayerRole() const;
    // 变体给的轮廓令牌；空表示没有轮廓。
    BorderStyle tokenBorder() const;
    // 变体与状态决定的高度层级，按悬停/按下进度在两级之间过渡。
    ShadowStyle tokenShadow() const;
    // 水平内边距：`Text` 变体 12 DIP，其余 24 DIP（MD3 的 leading/trailing space）。
    float horizontalPadding() const noexcept;
    // 主题 `LabelLarge` 字号下的标签布局，按 `width` 换行。
    TextLayout labelLayout(float width) const;
    // 按下时的水波纹：从按压点扩散到覆盖整个按钮，再随松开淡出。
    void startRipple(Point origin);
    void fadeRipple();
    // 把水波纹画在容器内部：径向渐变的软边由药丸轮廓自己裁掉。
    void paintRipple(PaintContext& context, const Shape& bounds) const;
    // MD3 焦点环：在容器外 2 DIP 处画一圈，宽度按脉冲曲线在 8 DIP 与 3 DIP 之间回落。
    void paintFocusRingMd3(PaintContext& context) const;

    // 建立两组状态与各自的进入动作；成员初始化调用，所有构造路径（含默认构造）都覆盖。
    VisualStateManager buildStates();
    // 主状态进入动作：把锚定变量动到该状态的目标值。
    void applyCommonState(CommonState state);
    // 焦点状态进入动作。
    void applyFocusState(FocusState state);
    // 状态蒙版的叠加色；前景不是纯色时退回 `OnSurface`。
    std::optional<Color> overlayColor() const;

    std::string text_;
    Variant variant_ = Variant::Filled;
    ClickHandler click_;
    VisualStateManager states_ = buildStates();
    // 过渡进度：不是属性，只被 `paint()` 读成蒙版强度与焦点环透明度。
    anim::AnimatedValue<float> hover_ = animatedValue(0.0f);
    anim::AnimatedValue<float> press_ = animatedValue(0.0f);
    anim::AnimatedValue<float> focus_ = animatedValue(0.0f);
    // MD3 按压反馈是水波纹而不是整块蒙版：按住时从按压点长满整个按钮（450 ms），
    // 松开后 375 ms 淡出。两个进度分开，因为淡入淡出的时长不同。
    anim::AnimatedValue<float> rippleProgress_ = animatedValue(0.0f);
    anim::AnimatedValue<float> rippleFade_ = animatedValue(0.0f);
    Point rippleOrigin_{};
    // 形状变形：按下时圆角从 `full` 收到 `medium`（M3 Expressive 的 shape morph）。
    anim::AnimatedValue<float> morph_ = animatedValue(0.0f);
    // 焦点环的脉冲进度：0 → 1 走过"涨到 8 DIP 再回落到 3 DIP"的整条曲线。
    anim::AnimatedValue<float> focusRing_ = animatedValue(0.0f);
};

} // namespace jewel
