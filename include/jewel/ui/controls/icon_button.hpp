#pragma once

/// @file
/// @brief 图标按钮 `IconButton`：内容是一个图标（任意元素），带 MD3 的四种样式名。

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
#include <jewel/ui/property_descriptor.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 图标按钮（设计 05 §7.1.6）。
///
/// 语义是"按钮 + 一个图标"：`IconButton` 派生自 `Button`，点击判定、空格与回车、焦点与
/// 禁用、`variant()` 与 `command` 全部继承，因此声明式写法与按钮一样。内容不是文本而是
/// **一个子元素**——通常是一个 `VectorImage`，但任何元素都可以：
///
/// @code{.cpp}
/// jewel::IconButton add;
/// add.variant("filled").content(jewel::Element(jewel::VectorImage(document)));
/// @endcode
///
/// 控件按**挂载的子控件**测量，再加上自己的内边距：MD3 的 24 DIP 图标配 8 DIP 内边距，
/// 容器因此是 40 DIP 见方；换成更大的图标时按钮跟着长大，不会把图标裁掉。子元素在容器
/// 里居中摆放（`arrange()` 用子元素自己的期望尺寸，而不是撑满内边距盒）。
///
/// @par 样式名
/// 样式名归设计包解释（设计 08 §5.9），MD3 包认识四个名字，每个都有未选中与选中两套
/// 令牌（见分册 05 §7.1.6）：
///
/// - `"standard"`（默认，以及空字符串与不认识的名字）：没有容器，图标色 `on-surface-variant`，
///   选中时升到 `primary`。
/// - `"filled"`：未选中 `surface-container-highest` 容器 + `primary` 图标，选中
///   `primary` + `on-primary`。
/// - `"tonal"`：未选中 `secondary-container` + `on-secondary-container`，选中 `secondary` +
///   `on-secondary`。
/// - `"outlined"`：未选中透明容器 + 1 DIP `outline` 轮廓，选中 `inverse-surface` +
///   `inverse-on-surface` 并去掉轮廓。
///
/// 容器、状态层、水波纹、按压缩放的形状变形与焦点环**全部来自按钮的外观实现**：图标按钮
/// 就是"没有标签、内容是图标的按钮"，因此这些反馈与普通按钮逐值相同，不会出现"按钮按下
/// 有波纹、图标按钮没有"这类分叉。上面那张令牌表通过 `ButtonView::palette` 交给按钮
/// 视觉，所以共用的只是绘制，配色仍是图标按钮自己的。
///
/// @par 动作与可选中形态
/// 默认 `toggleable(false)` 时它是普通动作按钮：用户点击、空格或回车只触发 `onClick()`
/// 与命令，不会改变 `checked()`；`checked()` / `IsCheckedProperty` 仍可由模型驱动，用于由
/// 外部确定"选中外观"。写入 `toggleable(true)`（`ToggleableProperty`）后成为可选中形态：
/// 用户操作先翻转状态并触发 `onToggled(bool)`，再走点击与命令。`checked(bool)` 是程序化
/// 写入（只改状态、不回调），`toggle()` 是显式程序化切换。
///
/// @par 图标颜色
/// 挂着的子控件若是 `VectorImage`，控件会把它的调色板 `currentColor` 写成当前样式的图标色
/// （含禁用时的 38%）。图标用 `fill="currentColor"` 就会跟着样式名与勾选状态换色，无需在
/// 页面里再抄一份令牌；写死的颜色仍然按写死的来。控件不改 `tint()`。
///
/// @par 自带工厂
/// 派生控件必须自己写一行 `JEWEL_INSTANCE_FACTORY(IconButton)`：继承来的工厂造出来的是
/// `Button`，元素快照按"工厂造的类型与元素类型不符"把它丢掉（见
/// `Widget::InstanceFactory`），少了这一行会静默挂上普通按钮。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；切换回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API IconButton : public Button {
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

    /// @brief 构造没有图标的空图标按钮（默认 `"standard"`）。
    IconButton() noexcept = default;

    /// @brief 用图标元素构造未选中的图标按钮。
    /// @param icon 图标元素，挂载后自绘。
    explicit IconButton(Element icon);

    /// @brief 在指定调度器上构造没有图标的图标按钮。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit IconButton(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `IconButton` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<IconButton>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(IconButton)

    /// @brief 设置是否为可选中形态。
    ///
    /// 默认 `false`：点击只执行动作，不改变 `checked()`。设为 `true` 后，用户点击、
    /// 空格或回车会在执行动作前翻转选中状态并调用 `onToggled()`。
    /// @param value 可选中时为 `true`。
    /// @return 自身引用，便于链式调用。
    IconButton& toggleable(bool value);

    /// @brief 当前是否为可选中形态。
    /// @return 可选中时为 `true`；默认 `false`。
    bool toggleable() const noexcept { return toggleable_; }

    /// @brief 设置选中状态但不调用切换回调。
    ///
    /// 与绑定属性的写入语义一致，用于程序化同步。
    /// @param value `true` 表示选中。
    /// @return 自身引用，便于链式调用。
    IconButton& checked(bool value);

    /// @brief 是否已选中。
    /// @return 选中时为 `true`；默认未选中。
    bool checked() const noexcept { return checked_; }

    /// @brief 程序化切换：写反状态并调用切换回调。
    ///
    /// 与用户点一下等价（`ToggleButton::toggle()` 同一个语义），因此回调会收到新状态。
    void toggle();

    /// @brief 设置切换回调。
    /// @param handler 状态因用户操作改变后调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    IconButton& onToggled(ToggleHandler handler);

    /// @brief 触发一次点击：可选中形态先切换状态，再跑点击回调。
    ///
    /// 指针与键盘输入都汇聚到基类的这个入口，因此"用户作用于它"只有一条路径。
    void performClick() override;

    /// @brief 当前勾选状态组里的状态。
    /// @return 与 `checked()` 同值，供状态组诊断使用。
    CheckState stateGroup() const { return checked_ ? CheckState::Checked : CheckState::Unchecked; }

private:
    void writeToggleable(bool value);
    void writeChecked(bool value);
    bool toggleableValue() const noexcept { return toggleable_; }
    // 属性键的读取函数只能按值返回；`checked` 有两个重载，取地址前得有一个单义的版本。
    bool checkedValue() const noexcept { return checked_; }

public:
    /// @brief 属性标识：是否为可选中形态。
    static inline const PropertyDescriptor<bool> ToggleableProperty =
        detail::makeProperty<bool, IconButton, &IconButton::writeToggleable,
                             &IconButton::toggleableValue>("IconButton.Toggleable",
                                                           Invalidation::Paint);

    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：是否选中。
    ///
    /// 写入该键不调用切换回调；`Element` 值与 `Binding` 都经由它写入。选中只换容器、
    /// 轮廓与图标色，不改变尺寸，因此失效通道是重绘。
    /// @param IsChecked 名称实参 `"IconButton.IsChecked"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"IconButton.IsChecked"` 为名的属性标识。
    static inline const PropertyDescriptor<bool> IsCheckedProperty =
        detail::makeProperty<bool, IconButton, &IconButton::writeChecked,
                             &IconButton::checkedValue>("IconButton.IsChecked",
                                                        Invalidation::Paint);

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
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
    style::IconButtonView view() const;
    // 把当前样式的图标色写给挂着的矢量图标（`currentColor`），让图标不用自带颜色。
    void applyIconColor();

    ToggleHandler toggled_;
    bool toggleable_ = false;
    bool checked_ = false;
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    detail::VisualSlot<style::createIconButtonVisual> visual_{visualHost()};
};

} // namespace jewel
