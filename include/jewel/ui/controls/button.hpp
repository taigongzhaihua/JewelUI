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
/// 外观由当前设计语言包决定：控件只说"这是哪个样式名"，名字的含义（容器色、轮廓、高度、
/// 内边距）全归包（设计 08 §5.9）。样式名的词表由包定义，见该包自己的设计文档；空字符串
/// 表示"用包的默认样式"，因此框架本身不认识任何具体名字。
///
/// 按钮不持有绘制属性：填充、文字色、轮廓、字体与圆角都是 `Control` 的外观属性
/// （设计 05 §8.3）。显式属性会覆盖样式名给出的令牌，因此仍然可以逐项微调：
///
/// @code{.cpp}
/// Button("Save").variant("outlined");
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
class JEWEL_API Button : public ContentControl {
public:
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
    JEWEL_INSTANCE_FACTORY(Button)

    /// @brief 设置由按钮自绘的标签。
    /// @param value 标签文本；空字符串表示不绘制标签。
    /// @return 自身引用，便于链式调用。
    Button& text(std::string value);

    /// @brief 设置点击回调。
    /// @param handler 点击时调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    Button& onClick(ClickHandler handler);

    /// @brief 设置外观样式名。
    ///
    /// 名字由当前设计语言包解释，框架不认识任何具体名字，因此换包就换一套可用的名字。
    /// 写入同时置重绘与重测失效——样式名可能改内边距，也可能不改，多跑一次测量的代价
    /// 可以忽略。
    /// @param value 样式名；空字符串表示用设计包的默认样式。
    /// @return 自身引用，便于链式调用。
    Button& variant(std::string value);

    /// @brief 当前外观样式名。
    /// @return 样式名；未设置时为空，表示由设计包决定。
    const std::string& variant() const noexcept { return variant_; }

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
    std::string variantValue() const { return variant_; }
    void writeText(std::string value);
    void writeVariant(std::string value);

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

    /// @brief 属性标识：外观样式名。
    ///
    /// 样式名归设计包解释，因此键只比较字符串；写入一键同时置重绘与重测失效，
    /// 因为样式名可能改变内边距。
    /// @param Variant 名称实参 `"Button.Variant"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Button.Variant"` 为名的属性标识。
    static inline const PropertyKey<std::string> VariantKey =
        detail::makeProperty<std::string, Button, &Button::writeVariant, &Button::variantValue>(
            "Button.Variant", Invalidation::Measure);

    /// @brief 触发一次点击，效果与完成一次按压相同。
    ///
    /// 指针与键盘输入最终都汇聚到这里，处理器因此只有一条调用路径。派生控件可以覆盖它
    /// 来给"点击"加上自己的语义（`ToggleButton` 就是这样先切换状态、再跑点击处理器），
    /// 指针与键盘的分支不必各写一份。
    virtual void performClick();

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void onPointerEvent(PointerEventArgs& args) override;
    void onKeyEvent(KeyEventArgs& args) override;
    void onFocusChanged(FocusEventArgs& args) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    void applyCommand(const Command& command) override;
    /// @brief 命中区域：由外观实现给出的容器轮廓，轮廓以外不吃指针事件。
    /// @return 外观实现给的容器形状。
    Shape surfaceGeometry() const override { return visual_->surface(view()); }
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;
    void applyElement(const detail::ElementPayload& payload) override;

    // 外观转发点（设计 08 §5.9）。派生控件换一整套外观时只要覆盖这三个点：悬停、按下、
    // 焦点什么时候变、什么时候该重画都由这里决定，指针与键盘的语义仍然只有基类这一份。
    /// @brief 状态变化后通知外观实现。
    ///
    /// 覆盖它就把通知转给自己的实现；调用必须幂等，重复通知不能起第二条过渡。
    virtual void visualStateChanged() { visual_->stateChanged(view()); }
    /// @brief 指针按下交给外观实现（水波纹从按点长出来）。
    /// @param[in] position 按压点，控件本地坐标。
    virtual void visualPressed(Point position) { visual_->pressed(view(), position); }
    /// @brief 指针抬起交给外观实现。
    virtual void visualReleased() { visual_->released(view()); }

private:
    // 交给外观实现的输入快照；每次需要时按当前状态现做。
    style::ButtonView view() const;
    // 建立两组状态的组声明；成员初始化调用，所有构造路径（含默认构造）都覆盖。
    VisualStateManager buildStates();

    std::string text_;
    // 外观样式名：空表示由设计包决定，框架不认识任何具体名字。
    std::string variant_;
    ClickHandler click_;
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    std::unique_ptr<style::ButtonVisual> visual_ = style::createButtonVisual(visualHost());
    VisualStateManager states_ = buildStates();
};

} // namespace jewel
