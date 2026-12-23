#pragma once

/// @file
/// @brief 分段按钮 `SegmentedButton`：一条控件拥有 N 个段，恰好一个选中。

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
#include <jewel/ui/control.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 单选分段按钮（设计 05 §7.1.5）。
///
/// 一条分段按钮是**一个控件**，它拥有 N 个段，任何时刻恰好有一段选中。段是包按标签
/// 画出来的，不是挂载的子控件：标签列表、选中下标与"指针在哪一段"都是控件的状态，
/// 段的宽度、容器色、共享边框与对勾的位置全归设计包（设计 08 §5.9）。
///
/// @par 选区
/// `items()` 给标签，`selectedIndex()` / `selectedIndex(int)` 读写选中下标。写入是
/// **程序化写入**：只改状态、不回调（与 `Chip::checked()`、`RadioButton::checked()`
/// 同一个语义），因此把模型同步进控件不会绕回来再触发一次。`onSelectionChanged()` 只在
/// **用户操作**（指针点击、空格、回车、方向键、Home / End）真的换了一段之后调用，参数是
/// 新的下标；换到同一段什么也不发生。标签列表为空时下标是 `-1`——没有段就没有"选中"。
///
/// @par 键盘与焦点
/// 整条控件只有一个焦点停靠点（不是每段一个）：左 / 右方向键把选中挪一格并把焦点留在
/// 控件上，到头回绕；Home / End 跳到第一段与最后一段；空格与回车把当前下标按用户操作
/// 再确认一次（通常已经在选中，因此不回调）。指针按下**不**取得焦点（`focusOnPress`
/// 只留给输入型控件），与 `Button`、`Chip`、`RadioButton` 一致。
///
/// @par 属性键与失效
/// `ItemsProperty` 与 `IsSelectedIndexProperty` 的失效通道都是**重新测量**：选中段多画一个
/// 16 DIP 的对勾，该段的宽度随之变化；标签列表变化同理。若像 `RadioButton::IsCheckedProperty`
/// 那样只重绘，挂载时按元素属性写入的选中下标会量出偏窄的宽度，对勾就会挤进相邻段。
///
/// @par 状态
/// 控件不用 `VisualStateManager`：同一时刻"第 2 段悬停、第 1 段按着"是一个**带下标的**
/// 状态，单个"当前状态"的枚举表达不了它。控件只记选中 / 悬停 / 按下的三个下标，交给
/// 外观实现的快照里也是下标；外观实现按这些下标自己起过渡（设计 08 §5.5）。
///
/// @par 自带工厂
/// 派生控件必须自己写一行 `JEWEL_INSTANCE_FACTORY(SegmentedButton)`：继承来的工厂造出来
/// 的是基类，元素快照按"工厂类型与元素类型不符"把它丢掉（见 `Widget::InstanceFactory`）。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；选中回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API SegmentedButton : public Control {
public:
    /// @brief 选中变化回调类型。
    ///
    /// 参数是换段之后的下标；只在用户操作改变选中时调用，程序化写入不调用。
    using SelectionHandler = std::function<void(int)>;

    /// @brief 构造没有段的分段按钮（选中下标为 `-1`）。
    SegmentedButton() noexcept = default;

    /// @brief 用一组标签构造分段按钮，默认选中第一段。
    /// @param labels 各段标签，按从左到右排列；空列表得到没有段、也没有选中的控件。
    explicit SegmentedButton(std::vector<std::string> labels);

    /// @brief 在指定调度器上构造没有段的分段按钮。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit SegmentedButton(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `SegmentedButton` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<SegmentedButton>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(SegmentedButton)

    /// @brief 设置各段标签。
    ///
    /// 段数变化后选中下标会被夹回合法范围（有段时至少是第 0 段），这一步与属性写入一样
    /// 不回调；标签变化会让每段宽度重算，因此触发重新测量。
    /// @param labels 各段标签，按从左到右排列。
    /// @return 自身引用，便于链式调用。
    SegmentedButton& items(std::vector<std::string> labels);

    /// @brief 各段标签。
    /// @return 标签列表的引用，按从左到右排列；没有段时为空。
    const std::vector<std::string>& items() const noexcept { return items_; }

    /// @brief 设置选中下标但不调用选中回调。
    ///
    /// 下标会被夹到 `[0, 段数 - 1]`；没有段时一律是 `-1`。与绑定属性的写入语义一致，
    /// 用于程序化同步。
    /// @param index 目标段下标。
    /// @return 自身引用，便于链式调用。
    SegmentedButton& selectedIndex(int index);

    /// @brief 当前选中的段下标。
    /// @return 选中段下标；没有段时为 `-1`。
    int selectedIndex() const noexcept { return selectedIndex_; }

    /// @brief 属性键背后的原始写入函数：夹范围后写状态，不调用选中回调。
    /// @param index 目标段下标。
    void writeSelectedIndex(int index);

    /// @brief 设置选中回调。
    /// @param handler 用户换段后调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    SegmentedButton& onSelectionChanged(SelectionHandler handler);

private:
    void writeItems(std::vector<std::string> labels);
    // 属性键的读取函数只能按值返回；公开 getter 返回引用。
    std::vector<std::string> itemsValue() const { return items_; }
    int selectedIndexValue() const noexcept { return selectedIndex_; }

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：各段标签。
    ///
    /// 写入该键会触发重新测量——段数或标签宽度变了，整条控件的期望尺寸随之变化。
    /// @param Items 名称实参 `"SegmentedButton.Items"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"SegmentedButton.Items"` 为名的属性标识。
    static inline const PropertyDescriptor<std::vector<std::string>> ItemsProperty =
        detail::makeProperty<std::vector<std::string>,
                             SegmentedButton,
                             &SegmentedButton::writeItems,
                             &SegmentedButton::itemsValue>("SegmentedButton.Items",
                                                            Invalidation::Measure);

    /// @brief 属性标识：选中段下标。
    ///
    /// 写入该键不调用选中回调；`Element` 值与 `Binding` 都经由它写入。对勾会在段之间
    /// 移动并占掉一段宽度，因此失效通道是重新测量而不是只重绘。
    /// @param IsSelectedIndex 名称实参 `"SegmentedButton.IsSelectedIndex"` 的末段，
    /// 仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"SegmentedButton.IsSelectedIndex"` 为名的属性标识。
    static inline const PropertyDescriptor<int> IsSelectedIndexProperty =
        detail::makeProperty<int,
                             SegmentedButton,
                             &SegmentedButton::writeSelectedIndex,
                             &SegmentedButton::selectedIndexValue>(
            "SegmentedButton.IsSelectedIndex", Invalidation::Measure);

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void onPointerEvent(PointerEventArgs& args) override;
    void onKeyEvent(KeyEventArgs& args) override;
    void onFocusChanged(FocusEventArgs& args) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    void applyCommand(const Command& command) override;
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;
    void applyElement(const detail::ElementPayload& payload) override;
    /// @brief 命中区域：两端圆、中间共享边的整条轮廓。
    /// @return 外观实现给的容器形状。
    Shape surfaceGeometry() const override { return visual_->surface(view()); }

private:
    // 交给外观实现的输入快照；每次需要时按当前状态现做。
    style::SegmentedButtonView view() const;
    // 用户操作换段：真的变了才回调，参数是新的下标。
    void selectFromUser(int index);
    // 悬停 / 按下落在哪一段：变了才重绘并通知外观实现。
    void setHoveredIndex(int index);
    void setPressedIndex(int index);

    SelectionHandler selection_;
    std::vector<std::string> items_;
    int selectedIndex_ = -1;
    int hoveredIndex_ = -1;
    int pressedIndex_ = -1;
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    detail::VisualSlot<style::createSegmentedButtonVisual> visual_{visualHost()};
};

} // namespace jewel
