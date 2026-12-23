#pragma once

/// @file
/// @brief 导航项控件 `NavigationItem`：展开/收起两态的导航行。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 承载导航项树的导航视图（前向声明）。
class NavigationView;

/// @brief 导航项在面板中的种类。
enum class NavigationItemKind : std::uint8_t {
    Item = 0,     ///< 可选中、可激活的普通导航项（可带子项）。
    Header = 1,   ///< 分组标题，只画标题文字，不可交互、不可选中。
    Separator = 2 ///< 分隔线，只画一条横线，不可交互、不可选中。
};

/// @brief 导航项（`NavigationView` 的面板条目）。
///
/// `NavigationItem` 继承 `ListItem` 的点击、焦点、选中与激活语义，但外观独立：
/// 展开形态是带图标的导航行，收起形态（`compact(true)`）只显示居中图标。条目还可以
/// 作为分组标题或分隔线（`kind()`），或者挂载子项（`items()`）形成可展开的二级导航；
/// 子项由 `NavigationView` 统一排布、缩进与回收，不应再单独挂到别的父控件上。
class JEWEL_API NavigationItem : public ListItem {
public:
    /// @brief 构造展开形态的空导航项。
    NavigationItem() noexcept;

    /// @brief 以标题构造展开形态的导航项。
    /// @param text 标题文本，按 UTF-8 保存。
    explicit NavigationItem(std::string text);

    /// @brief 在指定调度器上构造展开形态的导航项。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit NavigationItem(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `NavigationItem` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<NavigationItem>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(NavigationItem)

    /// @brief 设置收起/展开形态。
    /// @param value `true` 表示收起为只显示图标的窄栏形态。
    /// @return 自身引用，便于链式调用。
    NavigationItem& compact(bool value);

    /// @brief 当前是否为收起形态。
    /// @return 收起时为 `true`。
    bool compact() const noexcept { return compact_; }

    /// @brief 设置条目种类。
    ///
    /// 标题与分隔线不参与命中、焦点、选中与键盘漫游；从标题/分隔线切回普通项时恢复。
    /// @param value 条目种类；默认 `Item`。
    /// @return 自身引用，便于链式调用。
    NavigationItem& kind(NavigationItemKind value);

    /// @brief 当前条目种类。
    /// @return 条目种类。
    NavigationItemKind kind() const noexcept { return kind_; }

    /// @brief 设置二级导航子项。
    ///
    /// 子项由该条目持有引用，并由所属 `NavigationView` 在展开时挂到面板宿主里；
    /// 子项只对普通项生效，标题与分隔线忽略子项。
    /// @param value 子项列表。
    /// @return 自身引用，便于链式调用。
    NavigationItem& items(std::vector<Ref<NavigationItem>> value);

    /// @brief 当前二级导航子项。
    /// @return 子项列表引用。
    const std::vector<Ref<NavigationItem>>& items() const noexcept { return items_; }

    /// @brief 是否存在二级导航子项。
    /// @return 有子项时为 `true`。
    bool hasItems() const noexcept { return !items_.empty(); }

    /// @brief 设置二级导航是否展开。
    ///
    /// 子项变化会通知所属导航视图重新排列可见行；程序化写入同样触发
    /// `onExpandedChanged()`，布局变化在回调之后完成。
    /// @param value 展开时为 `true`。
    /// @return 自身引用，便于链式调用。
    NavigationItem& isExpanded(bool value);

    /// @brief 当前二级导航是否展开。
    /// @return 展开时为 `true`。
    bool isExpanded() const noexcept { return expanded_; }

    /// @brief 展开状态变化回调类型。
    using ExpandedHandler = std::function<void(bool)>;

    /// @brief 设置展开状态变化回调。
    /// @param handler 回调；传空函数清除。
    /// @return 自身引用，便于链式调用。
    NavigationItem& onExpandedChanged(ExpandedHandler handler);

private:
    void writeCompact(bool value);
    void writeKind(NavigationItemKind value);
    void writeItems(std::vector<Ref<NavigationItem>> value);
    void writeExpanded(bool value);
    bool compactValue() const noexcept { return compact_; }
    NavigationItemKind kindValue() const noexcept { return kind_; }
    std::vector<Ref<NavigationItem>> itemsValue() const { return items_; }
    bool expandedValue() const noexcept { return expanded_; }

public:
    /// @brief 属性标识：是否处于收起形态。
    static inline const PropertyDescriptor<bool> CompactProperty =
        detail::makeProperty<bool, NavigationItem, &NavigationItem::writeCompact,
                             &NavigationItem::compactValue>("NavigationItem.Compact",
                                                            Invalidation::Measure);

    /// @brief 属性标识：条目种类。
    static inline const PropertyDescriptor<NavigationItemKind> KindProperty =
        detail::makeProperty<NavigationItemKind, NavigationItem, &NavigationItem::writeKind,
                             &NavigationItem::kindValue>("NavigationItem.Kind",
                                                         Invalidation::Measure);

    /// @brief 属性标识：二级导航子项。
    static inline const PropertyDescriptor<std::vector<Ref<NavigationItem>>> ItemsProperty =
        detail::makeProperty<std::vector<Ref<NavigationItem>>, NavigationItem,
                             &NavigationItem::writeItems, &NavigationItem::itemsValue>(
            "NavigationItem.Items", Invalidation::Measure);

    /// @brief 属性标识：二级导航是否展开。
    static inline const PropertyDescriptor<bool> ExpandedProperty =
        detail::makeProperty<bool, NavigationItem, &NavigationItem::writeExpanded,
                             &NavigationItem::expandedValue>("NavigationItem.Expanded",
                                                             Invalidation::Measure);

protected:
    /// @brief 同时保存列表项点击和展开回调。
    /// @return 导航项事件载荷。
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;

    Size measureVisual(Size availableSize, std::optional<Size> content) override;
    void stateChangedVisual() override;
    void paintVisual(PaintContext& context) override;
    void pressedVisual(Point position) override;
    void releasedVisual() override;
    Rect leadingBoundsVisual() const override;
    Color contentColorVisual() const override;
    Shape surfaceGeometry() const override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    void performClick() override;
    void onPointerEvent(PointerEventArgs& args) override;
    void onKeyEvent(KeyEventArgs& args) override;
    void onFlyoutChanged(bool open) override;

private:
    style::NavigationItemView view() const;
    void setNavigationLevel(int level);
    int navigationLevel() const noexcept { return level_; }
    void setLayoutHook(std::function<void()> hook);
    void setFlyoutHook(std::function<void(bool)> hook);

    bool compact_ = false;
    NavigationItemKind kind_ = NavigationItemKind::Item;
    std::vector<Ref<NavigationItem>> items_;
    bool expanded_ = false;
    int level_ = 0;
    std::function<void()> layoutHook_;
    std::function<void(bool)> flyoutHook_;
    ExpandedHandler expandedChanged_;
    friend class NavigationView;
    detail::VisualSlot<style::createNavigationItemVisual> navigationVisual_{visualHost()};
};

} // namespace jewel
