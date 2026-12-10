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
#include <jewel/style/control_visual.hpp>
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
/// 状态蒙版与键盘焦点指示。这些外观全部由当前设计语言包的视觉实现给出，控件不保存
/// 任何字面量，也不保存绘制代码。
///
/// 按钮不持有绘制属性：填充、文字色、轮廓、字体与圆角都是 `Control` 的外观属性
/// （设计 05 §8.3）。显式属性会覆盖变体的令牌，因此仍然可以逐项微调：
///
/// @code{.cpp}
/// Button("Save").variant(Button::Variant::Outlined);
/// Button("Save").border(StrokeStyle{.width = 2.0f, .brush = outline});
/// @endcode
///
/// 内容有两种形式：`text()` 让外观实现按主题字号自绘标签；
/// `content()` 挂载普通子元素并由子元素自绘（模板绑定在 S4.4 落地前，画刷归
/// 子元素自己所有）。
///
/// @par 状态与过渡
/// 外观状态有两组并行：`CommonState`（普通 / 悬停 / 按下）与 `FocusState`。控件在输入
/// 到达时主动 `goToState()`，状态一变就把快照交给外观实现；怎么动、动多久都由实现
/// 决定（设计 08 §5）。因此状态可以同时成立，两组过渡互不打断。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；点击回调在控件存活期间有效，替换后旧的 `std::function`
/// 随之释放。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Button : public ContentControl, private style::VisualHost {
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
    /// @return 外观实现给的容器形状。
    Shape surfaceGeometry() const override { return visual_->surface(view()); }
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;
    void applyElement(const detail::ElementPayload& payload) override;

private:
    // 交给外观实现的输入快照；每次需要时按当前状态现做。
    style::ButtonView view() const;
    // 建立两组状态的组声明；成员初始化调用，所有构造路径（含默认构造）都覆盖。
    VisualStateManager buildStates();

    // --- 外观实现的运行环境（`style::VisualHost`）---
    //
    // 包的实现不能依赖 `jewel_ui`，所以这些能力都经由虚接口回给控件：动画照旧由控件
    // 登记播放句柄，外观覆盖也照旧由控件按令牌合并。
    anim::AnimationHandle animate(anim::Animation animation) override {
        return Control::animate(std::move(animation));
    }
    anim::AnimatedValue<float> animatedValue(float initial) override {
        return Control::animatedValue(initial);
    }
    Brush resolveBackground(const Brush& tokenFill) const override {
        return Control::resolveBackground(tokenFill);
    }
    Brush resolveForeground(const Brush& tokenForeground) const override {
        return Control::resolveForeground(tokenForeground);
    }
    BorderStyle resolveBorderStyle(const BorderStyle& tokenBorder) const override {
        return Control::resolveBorderStyle(tokenBorder);
    }
    ShadowStyle resolveShadow(const ShadowStyle& tokenShadow) const override {
        return Control::resolveShadow(tokenShadow);
    }
    CornerRadii resolveCornerRadii(const CornerRadii& tokenCorners) const override {
        return Control::resolveCornerRadii(tokenCorners);
    }
    CornerSmoothing resolveCornerSmoothing(const CornerSmoothing& tokenSmoothing) const override {
        return Control::resolveCornerSmoothing(tokenSmoothing);
    }
    Font resolveFont(const Font& tokenFont) const override {
        return Control::resolveFont(tokenFont);
    }

    std::string text_;
    Variant variant_ = Variant::Filled;
    ClickHandler click_;
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    std::unique_ptr<style::ButtonVisual> visual_ = style::createButtonVisual(*this);
    VisualStateManager states_ = buildStates();
};

} // namespace jewel
