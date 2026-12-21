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
#include <jewel/ui/property_key.hpp>

#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 导航项（`NavigationView` 的面板条目）。
///
/// `NavigationItem` 继承 `ListItem` 的点击、焦点、选中与激活语义，但外观独立：
/// 展开形态是带图标的导航行，收起形态（`compact(true)`）只显示居中图标。`NavigationView`
/// 会随面板开合切换条目的形态，并把选中状态写回条目。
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

private:
    void writeCompact(bool value);
    bool compactValue() const noexcept { return compact_; }

public:
    /// @brief 属性标识：是否处于收起形态。
    static inline const PropertyKey<bool> CompactKey =
        detail::makeProperty<bool, NavigationItem, &NavigationItem::writeCompact,
                             &NavigationItem::compactValue>("NavigationItem.Compact",
                                                            Invalidation::Measure);

protected:
    Size measureVisual(Size availableSize, std::optional<Size> content) override;
    void stateChangedVisual() override;
    void paintVisual(PaintContext& context) override;
    void pressedVisual(Point position) override;
    void releasedVisual() override;
    Rect leadingBoundsVisual() const override;
    Color contentColorVisual() const override;
    Shape surfaceGeometry() const override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    style::NavigationItemView view() const;

    bool compact_ = false;
    detail::VisualSlot<style::createNavigationItemVisual> navigationVisual_{visualHost()};
};

} // namespace jewel
