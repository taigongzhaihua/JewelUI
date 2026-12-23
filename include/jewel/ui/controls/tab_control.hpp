#pragma once

/// @file
/// @brief 标签控件 `TabControl`：标签条 + 单选切换 + 页面承载。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <cstddef>
#include <functional>
#include <memory>

namespace jewel {

/// @brief 标签条里的原子标签项（完整定义见 `tab_item.hpp`）。
class TabItem;

/// @brief 标签控件（设计 05 §7.2.2）：一列 `TabItem` 标签头，切换显示对应页面。
///
/// `TabControl` 的元素子节点是 `TabItem` 原子控件：它们被排在标签条里，每个标签项携带
/// 一个页面元素（通常是 `Page`）。控件负责单选、键盘漫游、指针切换与页面承载：
///
/// - 程序化写入 `selectedIndex()` / `SelectedIndexProperty` 只改选中，不回调；
/// - 切换标签后触发 `onSelectionChanged`，也可用 `properties::OnCommand << action` 处理；
/// - 有任何可用标签时始终恰好选中一个；没有标签或全部禁用时选中为 `-1`；
/// - 标签条只有一个 Tab 停靠点（当前选中的标签），`←`/`→`/`Home`/`End` 在可用标签之间
///   移动并切换选中，`Tab` 从选中的标签进入页面内容；
/// - 每个标签的页面首次选中时挂载，之后保活（隐藏但不卸载），标签被移除或页面元素变化时
///   再卸载/重新协调。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；`TabItem` 子项由元素协调器创建与回收，页面由内部页面承载件持有。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API TabControl : public Control {
public:
    /// @brief 选中变化处理器：参数是新选中的标签下标。
    using SelectionHandler = std::function<void(int)>;

    /// @brief 构造空标签控件。
    TabControl();

    /// @brief 在指定调度器上构造空标签控件。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit TabControl(Dispatcher& dispatcher);

    /// @brief 销毁标签控件。
    ~TabControl() override;

    /// @brief 该类型的运行时标识。
    /// @return `TabControl` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<TabControl>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(TabControl)

    /// @brief 当前选中的标签下标。
    /// @return 下标；没有标签或没有可用标签时为 `-1`。
    int selectedIndex() const;

    /// @brief 设置选中的标签下标（程序化写入，不回调）。
    /// @param[in] value 下标；不可用或越界时落到最近的可用标签。
    /// @return 自身引用，便于链式调用。
    TabControl& selectedIndex(int value);

    /// @brief 当前选中的标签项。
    /// @return 标签项指针；没有选中项时为 `nullptr`。
    TabItem* selectedItem() const;

    /// @brief 标签项数量（只计直接作为标签条子项的 `TabItem`）。
    /// @return 数量。
    std::size_t itemCount() const;

    /// @brief 按下标取标签项。
    /// @param[in] index 下标。
    /// @return 标签项指针；越界时为 `nullptr`。
    TabItem* itemAt(std::size_t index) const;

    /// @brief 设置选中变化回调（只在用户操作真正改变选中后调用）。
    /// @param[in] handler 回调；传空函数清除。
    /// @return 自身引用，便于链式调用。
    TabControl& onSelectionChanged(SelectionHandler handler);

private:
    void writeSelectedIndex(int value);
    int selectedIndexValue() const noexcept { return selectedIndex_; }
    void notifySelectedIndexChanged();

public:
    /// @brief 属性标识：选中的标签下标。
    /// @param SelectedIndex 名称实参 `"TabControl.SelectedIndex"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后切换页面并重新布局。
    /// @return 以 `"TabControl.SelectedIndex"` 为名的属性标识。
    static inline const PropertyDescriptor<int> SelectedIndexProperty =
        detail::makeProperty<int, TabControl, &TabControl::writeSelectedIndex,
                             &TabControl::selectedIndexValue>(
            "TabControl.SelectedIndex", Invalidation::Measure);

protected:
    /// @brief 让模板根（标签条 + 分隔线 + 页面承载件）给出期望尺寸。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 把模板根排进内容盒。
    /// @param[in] finalRect 最终矩形，单位 DIP。
    void arrange(Rect finalRect) override;

    /// @brief 键盘：聚焦在标签项上时左右/Home/End 切换，Enter/空格选中。
    /// @param[in,out] args 按键事件。
    void onKeyEvent(KeyEventArgs& args) override;

    /// @brief 指针：冒泡上来的标签按下即选中。
    /// @param[in,out] args 指针事件。
    void onPointerEvent(PointerEventArgs& args) override;

    /// @brief 模板实例化后取回标签条宿主与页面承载件部件。
    void onApplyTemplate() override;

    /// @brief 默认模板：标签条（`PART_Items`）+ 1 DIP 分隔线 + 页面承载件（`PART_PageHost`）。
    /// @return 控件模板。
    ControlTemplate buildDefaultTemplate() const override;

    /// @brief 收集本类声明的属性。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

    /// @brief 保存标签选中变化回调。
    /// @return 当前回调的行为快照。
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;

    /// @brief 恢复标签选中变化回调。
    /// @param[in] payload 标签控件的行为快照。
    void applyElement(const detail::ElementPayload& payload) override;

    /// @brief 把声明的命令接到选中变化上。
    /// @param[in] command 命令。
    void applyCommand(const Command& command) override;

private:
    class Impl;

    void ensureSynced();

    int selectedIndex_ = -1;
    SelectionHandler selectionChanged_;
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel
