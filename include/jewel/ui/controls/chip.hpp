#pragma once

/// @file
/// @brief 芯片 `Chip`：一条紧凑的标签，带一个可选的选中状态。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_key.hpp>
#include <jewel/ui/visual_states.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 芯片（设计 05 §7.1）。
///
/// 语义是"按钮 + 一条紧凑的标签"：标签走 `Button::text()`，点击判定、空格与回车、
/// 焦点与禁用全部继承自 `Button`，因此声明式写法与按钮完全一样。两个样式名的**行为**
/// 不同，而这是包表达不了的：
///
/// - `"assist"`（默认，以及空字符串与不认识的名字）：只触发点击，不保存状态。
/// - `"filter"`：可以在选中与未选中之间切换，多出 `IsCheckedKey`、`checked()`、
///   `toggle()` 与 `onToggled()`。
///
/// 样式名归设计包解释（设计 08 §5.9），"能不能切换"却是行为，包没有地方表达它，因此
/// 控件自己认识 `"filter"` 这一个名字：`variant("filter")` 时点一下切换，其余名字一律
/// 只当点击。除此之外框架仍然不认识任何名字，外观、几何与配色全归包。
///
/// @par 勾选与回调
/// `checked(bool)` 是程序化写入：只改状态、不回调（与 `CheckBox::checkState()` 同一个
/// 语义），因此把模型同步进控件不会绕回来再触发一次。`onToggled()` 只在**用户操作**
/// （点击、空格、回车，以及与之等价的 `performClick()`）改变状态之后调用，参数是新状态。
/// 程序化写进 `"assist"` 芯片的勾选不会画出选中态——assist 芯片在 MD3 里没有这个状态，
/// 一个多余的值不该改掉外观（取舍见 `chip_visual.cpp`）。
///
/// @par 焦点
/// 与 `Button` 一致：指针按下**不**取得焦点（`focusOnPress` 只留给文本框那类输入控件），
/// 焦点由 Tab 与程序化 `focus()` 给出；有焦点时空格与回车同样切换。
///
/// @par 自带工厂
/// 派生控件必须自己写一行 `JEWEL_INSTANCE_FACTORY(Chip)`：继承来的工厂造出来的是
/// `Button`，元素快照按"工厂造的类型与元素类型不符"把它丢掉（见
/// `Widget::InstanceFactory`），少了这一行会静默挂上普通按钮。外观同理——它有自己的
/// `ChipVisual`，按钮的 `ButtonView` 因此不必为每种派生控件长一个新字段。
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
class JEWEL_API Chip : public Button {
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

    /// @brief 构造未选中的空芯片（默认 `"assist"`）。
    Chip() noexcept = default;

    /// @brief 用标签文本构造未选中的芯片。
    /// @param text 标签文本，按 UTF-8 保存。
    explicit Chip(std::string text);

    /// @brief 在指定调度器上构造未选中的芯片。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Chip(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Chip` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Chip>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Chip)

    /// @brief 当前样式名是否可切换。
    ///
    /// 只有 `"filter"` 会在用户操作后改变勾选状态；默认的 `"assist"` 只触发点击。
    /// @return 可切换时为 `true`。
    bool toggleable() const noexcept;

    /// @brief 设置选中状态但不调用切换回调。
    ///
    /// 与绑定属性的写入语义一致，用于程序化同步。
    /// @param value `true` 表示选中。
    /// @return 自身引用，便于链式调用。
    Chip& checked(bool value);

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
    Chip& onToggled(ToggleHandler handler);

    /// @brief 触发一次点击：可切换的样式先切换状态，再跑点击回调。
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
    /// 写入该键不调用切换回调；`Element` 值与 `Binding` 都经由它写入。选中会让包里
    /// 的对勾出现并占掉一段宽度，因此失效通道是重新测量而不是只重绘。
    /// @param IsChecked 名称实参 `"Chip.IsChecked"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Chip.IsChecked"` 为名的属性标识。
    static inline const PropertyKey<bool> IsCheckedKey =
        detail::makeProperty<bool, Chip, &Chip::writeChecked, &Chip::checkedValue>(
            "Chip.IsChecked", Invalidation::Measure);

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
    style::ChipView view() const;
    // 建立勾选状态组的组声明；成员初始化调用，所有构造路径都覆盖。
    VisualStateManager buildStates();

    ToggleHandler toggled_;
    bool checked_ = false;
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    std::unique_ptr<style::ChipVisual> visual_ = style::createChipVisual(visualHost());
    // 只有勾选这一组：悬停/按下/焦点跟着基类的状态组走，不必再来一份。
    VisualStateManager checkStates_ = buildStates();
};

} // namespace jewel
