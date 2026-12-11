#pragma once

/// @file
/// @brief 切换按钮 `ToggleButton`：带勾选状态的按钮，标签与样式名沿用 `Button`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_key.hpp>
#include <jewel/ui/visual_states.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 切换按钮（设计 05 §7.1）。
///
/// 语义是"按钮 + 一个勾选状态"：标签、外观样式名与内边距全部继承自 `Button`，声明式写法
/// 因此与按钮完全一样；点一下在选中与未选中之间切换。点击的判定与按钮同一条规则——按下在
/// 控件内、抬起也在控件内才算数。控件有焦点时，空格与回车同样切换。
///
/// @par 勾选与回调
/// `checked(bool)` 是程序化写入：只改状态、不回调（与 `CheckBox::checkState()` 同一个
/// 语义），因此把模型同步进控件不会绕回来再触发一次。`onToggled()` 只在**用户操作**
/// （点击、空格、回车，以及与之等价的 `performClick()`）改变状态之后调用，参数是新状态。
///
/// @par 焦点
/// 与 `Button` 一致：指针按下**不**取得焦点（`focusOnPress` 只留给文本框那类输入控件），
/// 焦点由 Tab 与程序化 `focus()` 给出。键盘切换状态时焦点留在原处，因此可以连着按空格
/// 来回切。
///
/// @par 自带工厂
/// 派生控件必须自己写一行 `JEWEL_INSTANCE_FACTORY(ToggleButton)`：继承来的工厂造出来的是
/// `Button`，元素快照按"工厂造的类型与元素类型不符"把它丢掉（见
/// `Widget::InstanceFactory`），少了这一行会静默挂上普通按钮。外观同理——它有自己的
/// `ToggleButtonVisual`，按钮的 `ButtonView` 因此不必为每种派生控件长一个新字段。
///
/// @par 状态与过渡
/// 状态分两处，并行且互不打断：悬停、按下与焦点沿用基类的状态组，勾选是这里的
/// `CheckStates` 组。状态一变就把快照交给外观实现，怎么动、动多久由实现决定
/// （设计 08 §5.9）。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；切换回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API ToggleButton : public Button {
public:
    /// @brief 勾选状态组：与基类的主状态组、焦点状态组并行。
    enum class CheckState : std::uint8_t {
        Unchecked, ///< 未选中。
        Checked,   ///< 已选中。
    };

    /// @brief 切换回调类型。
    ///
    /// 参数是切换之后的状态。
    using ToggleHandler = std::function<void(bool)>;

    /// @brief 构造未选中的空切换按钮。
    ToggleButton() noexcept = default;

    /// @brief 用标签文本构造未选中的切换按钮。
    /// @param text 标签文本，按 UTF-8 保存。
    explicit ToggleButton(std::string text);

    /// @brief 在指定调度器上构造未选中的切换按钮。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit ToggleButton(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `ToggleButton` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<ToggleButton>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(ToggleButton)

    /// @brief 设置选中状态但不调用切换回调。
    ///
    /// 与绑定属性的写入语义一致，用于程序化同步。
    /// @param value `true` 表示选中。
    /// @return 自身引用，便于链式调用。
    ToggleButton& checked(bool value);

    /// @brief 是否已选中。
    /// @return 选中时为 `true`；默认未选中。
    bool checked() const noexcept { return checked_; }

    /// @brief 程序化切换：写反状态并调用切换回调。
    ///
    /// 与用户点一下等价（`CheckBox::toggle()` 同一个语义），因此回调会收到新状态。
    void toggle();

    /// @brief 设置切换回调。
    /// @param handler 状态因用户操作改变后调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    ToggleButton& onToggled(ToggleHandler handler);

    /// @brief 触发一次点击：先切换状态，再跑点击回调。
    ///
    /// 指针与键盘输入都汇聚到基类的这个入口，因此"用户作用于它"只有一条路径。
    void performClick() override;

    /// @brief 当前勾选状态组里的状态。
    /// @return 与 `checked()` 同值，供状态组诊断使用。
    CheckState stateGroup() const { return checkStates_.currentState<CheckState>(); }

private:
    void writeChecked(bool value);
    // 属性键的读取函数只能按值返回；`checked` 有两个重载，取地址前得有一个单义的版本。
    bool checkedValue() const noexcept { return checked_; }

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：是否选中。
    ///
    /// 写入该键只触发重绘，不调用切换回调；`Element` 值与 `Binding` 都经由它写入。
    /// @param IsChecked 名称实参 `"ToggleButton.IsChecked"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"ToggleButton.IsChecked"` 为名的属性标识。
    static inline const PropertyKey<bool> IsCheckedKey =
        detail::makeProperty<bool,
                             ToggleButton,
                             &ToggleButton::writeChecked,
                             &ToggleButton::checkedValue>("ToggleButton.IsChecked",
                                                          Invalidation::Paint);

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    void applyCommand(const Command& command) override;
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;
    void applyElement(const detail::ElementPayload& payload) override;
    /// @brief 命中区域：由外观实现给出的容器轮廓，轮廓以外不吃指针事件。
    /// @return 外观实现给的容器形状。
    Shape surfaceGeometry() const override { return visual_->surface(view()); }
    /// @brief 状态变化后通知外观实现；基类的悬停/按下/焦点与这里的勾选共用它。
    void visualStateChanged() override;
    /// @brief 指针按下交给外观实现。
    /// @param[in] position 按压点，控件本地坐标。
    void visualPressed(Point position) override;
    /// @brief 指针抬起交给外观实现。
    void visualReleased() override;

private:
    // 交给外观实现的输入快照；每次需要时按当前状态现做。
    style::ToggleButtonView view() const;
    // 建立勾选状态组的组声明；成员初始化调用，所有构造路径都覆盖。
    VisualStateManager buildStates();

    ToggleHandler toggled_;
    bool checked_ = false;
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    std::unique_ptr<style::ToggleButtonVisual> visual_ =
        style::createToggleButtonVisual(visualHost());
    // 只有勾选这一组：悬停/按下/焦点跟着基类的状态组走，不必再来一份。
    VisualStateManager checkStates_ = buildStates();
};

} // namespace jewel
