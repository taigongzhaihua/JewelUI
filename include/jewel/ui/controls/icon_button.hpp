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
#include <jewel/ui/property_key.hpp>
#include <jewel/ui/visual_states.hpp>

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
/// 样式名归设计包解释（设计 08 §5.9），MD3 包认识四个名字：
///
/// - `"standard"`（默认，以及空字符串与不认识的名字）：透明容器、`on-surface-variant` 图标。
/// - `"filled"`：`primary` 容器、`on-primary` 图标。
/// - `"tonal"`：`secondary-container` 容器、`on-secondary-container` 图标。
/// - `"outlined"`：透明容器、1 DIP `outline` 轮廓、`on-surface-variant` 图标。
///
/// @par 形状
/// `shape("round")`（默认，空字符串同值）是 `corner-full` 的 20 DIP 圆；`shape("square")`
/// 是 `corner-medium` 的 12 DIP。形状只影响绘制与命中轮廓，不改变 40 DIP 的方形容器。
///
/// @par 勾选
/// 与 `ToggleButton` 一样，控件自己保存一个勾选状态：`IsCheckedKey`、`checked()`、
/// `toggle()` 与 `onToggled()`。`checked(bool)` 是程序化写入（只改状态、不回调）；
/// `onToggled()` 只在**用户操作**（点击、空格、回车、`performClick()`）之后调用；声明式
/// `command` 接线到切换上，与 `ToggleButton` 同一条路径。
/// MD3 的选中映射：`"standard"`/`"outlined"` 换成 `secondary-container` +
/// `on-secondary-container`（outlined 同时去掉轮廓）；`"filled"` 与 `"tonal"` 的选中
/// 与未选中同色——MD3 的填充/色调图标按钮只有一套容器令牌，切换状态由回调表达。
///
/// @par 图标颜色
/// 挂着的子控件若是 `VectorImage`，控件会把它的调色板 `currentColor` 写成当前样式的图标色
/// （含禁用时的 38%）。图标用 `fill="currentColor"` 就会跟着样式名换色，无需在页面里再抄
/// 一份令牌；写死的颜色仍然按写死的来。控件不改 `tint()`。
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

    /// @brief 设置形状名。
    ///
    /// 名字由设计包解释；MD3 认识 `"round"`（默认）与 `"square"`，其余名字落到
    /// `"round"`。形状不影响测量，只影响绘制与命中轮廓。
    /// @param value 形状名；空字符串表示用设计包的默认形状。
    /// @return 自身引用，便于链式调用。
    IconButton& shape(std::string value);

    /// @brief 当前形状名。
    /// @return 形状名；未设置时为空，表示由设计包决定。
    const std::string& shape() const noexcept { return shape_; }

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

    /// @brief 触发一次点击：先切换状态，再跑点击回调。
    ///
    /// 指针与键盘输入都汇聚到基类的这个入口，因此"用户作用于它"只有一条路径。
    void performClick() override;

    /// @brief 当前勾选状态组里的状态。
    /// @return 与 `checked()` 同值，供状态组诊断使用。
    CheckState stateGroup() const { return checkStates_.currentState<CheckState>(); }

private:
    std::string shapeValue() const { return shape_; }
    void writeShape(std::string value);
    void writeChecked(bool value);
    // 属性键的读取函数只能按值返回；`checked` 有两个重载，取地址前得有一个单义的版本。
    bool checkedValue() const noexcept { return checked_; }

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：是否选中。
    ///
    /// 写入该键不调用切换回调；`Element` 值与 `Binding` 都经由它写入。选中只换容器、
    /// 轮廓与图标色，不改变尺寸，因此失效通道是重绘。
    /// @param IsChecked 名称实参 `"IconButton.IsChecked"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"IconButton.IsChecked"` 为名的属性标识。
    static inline const PropertyKey<bool> IsCheckedKey =
        detail::makeProperty<bool, IconButton, &IconButton::writeChecked,
                             &IconButton::checkedValue>("IconButton.IsChecked",
                                                        Invalidation::Paint);

    /// @brief 属性标识：形状名。
    ///
    /// 写入该键只换圆角令牌，不改变 40 DIP 的方形容器，因此只重绘。
    /// @param Shape 名称实参 `"IconButton.Shape"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"IconButton.Shape"` 为名的属性标识。
    static inline const PropertyKey<std::string> ShapeKey =
        detail::makeProperty<std::string, IconButton, &IconButton::writeShape,
                             &IconButton::shapeValue>("IconButton.Shape",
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
    // 建立勾选状态组的组声明；成员初始化调用，所有构造路径都覆盖。
    VisualStateManager buildStates();

    ToggleHandler toggled_;
    bool checked_ = false;
    // 形状名：空表示由设计包决定，框架不认识任何具体名字。
    std::string shape_;
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    std::unique_ptr<style::IconButtonVisual> visual_ =
        style::createIconButtonVisual(visualHost());
    // 只有勾选这一组：悬停/按下/焦点跟着基类的状态组走，不必再来一份。
    VisualStateManager checkStates_ = buildStates();
};

} // namespace jewel
