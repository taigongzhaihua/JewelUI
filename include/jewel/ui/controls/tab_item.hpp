#pragma once

/// @file
/// @brief 标签项 `TabItem`：标签条里的原子控件，携带对应页面的元素。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <functional>
#include <memory>
#include <string>

namespace jewel {

/// @brief 标签条里的一个原子标签项（设计 05 §7.2.2）。
///
/// `TabItem` 只负责自己的标签头（文字、选中态、悬停/按下/焦点与禁用）以及携带对应
/// 页面的 `Element`；它**不是**页面的视觉父控件，页面由 `TabControl` 的页面承载件
/// 挂载并铺满内容区域。选中逻辑、键盘漫游与页面切换归 `TabControl`。
///
/// 指针按下会把按下反馈画出来并把点击交给父 `TabControl`（事件不消费，继续冒泡）；
/// 禁用项不参与命中、焦点与选中。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；作为 `TabControl` 的子项时由协调器创建与回收。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API TabItem : public Control {
public:
    /// @brief 构造空标签项。
    TabItem() noexcept;

    /// @brief 在指定调度器上构造空标签项。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit TabItem(Dispatcher& dispatcher);

    /// @brief 以标签文字构造标签项。
    /// @param[in] header 标签文字，UTF-8 编码。
    explicit TabItem(std::string header);

    /// @brief 销毁标签项。
    ~TabItem() override;

    /// @brief 该类型的运行时标识。
    /// @return `TabItem` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<TabItem>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(TabItem)

    /// @brief 设置标签文字。
    /// @param[in] value 标签文字；空字符串表示空白标签。
    /// @return 自身引用，便于链式调用。
    TabItem& header(std::string value);

    /// @brief 当前标签文字。
    /// @return 标签文字。
    const std::string& header() const noexcept { return header_; }

    /// @brief 设置选中态（通常由 `TabControl` 写入）。
    /// @param[in] value 是否选中。
    /// @return 自身引用，便于链式调用。
    TabItem& selected(bool value);

    /// @brief 是否是当前选中的标签。
    /// @return 选中时为 `true`。
    bool isSelected() const noexcept { return selected_; }

    /// @brief 设置对应页面的根元素（通常以 `Page` 为根）。
    /// @param[in] value 页面元素；空元素表示没有页面。
    /// @return 自身引用，便于链式调用。
    TabItem& page(Element value);

    /// @brief 当前携带的页面元素。
    /// @return 页面元素；没有时为空元素。
    const Element& page() const noexcept { return page_; }

private:
    void writeHeader(std::string value);
    void writeSelected(bool value);
    void writePage(Element value);
    std::string headerValue() const { return header_; }
    bool selectedValue() const noexcept { return selected_; }
    Element pageValue() const { return page_; }
    style::TabItemView view() const;
    void syncVisual();

public:
    /// @brief 属性标识：标签文字。
    /// @param Header 名称实参 `"TabItem.Header"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后重新测量。
    /// @return 以 `"TabItem.Header"` 为名的属性标识。
    static inline const PropertyDescriptor<std::string> HeaderProperty =
        detail::makeProperty<std::string, TabItem, &TabItem::writeHeader, &TabItem::headerValue>(
            "TabItem.Header", Invalidation::Measure);

    /// @brief 属性标识：选中态。
    /// @param Selected 名称实参 `"TabItem.Selected"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后重绘。
    /// @return 以 `"TabItem.Selected"` 为名的属性标识。
    static inline const PropertyDescriptor<bool> SelectedProperty =
        detail::makeProperty<bool, TabItem, &TabItem::writeSelected, &TabItem::selectedValue>(
            "TabItem.Selected", Invalidation::Paint);

    /// @brief 属性标识：对应页面的根元素。
    /// @param Page 名称实参 `"TabItem.Page"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后重新测量（页面由 `TabControl` 协调）。
    /// @return 以 `"TabItem.Page"` 为名的属性标识。
    static inline const PropertyDescriptor<Element> PageProperty =
        detail::makeProperty<Element, TabItem, &TabItem::writePage, &TabItem::pageValue>(
            "TabItem.Page", Invalidation::Measure);

protected:
    /// @brief 让设计包按标签文字与可用宽度给出期望尺寸。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 绘制标签头（容器、文字、指示条、状态层与焦点环）。
    /// @param[in,out] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 指针：悬停/按下反馈；点击不消费，继续冒泡给 `TabControl`。
    /// @param[in,out] args 指针事件。
    void onPointerEvent(PointerEventArgs& args) override;

    /// @brief 焦点变化时更新标签项的焦点外观。
    /// @param[in,out] args 焦点事件。
    void onFocusChanged(FocusEventArgs& args) override;

    /// @brief 禁用时收掉悬停/按下态。
    /// @param[in] enabled 是否可用。
    void onEnabledChanged(bool enabled) override;

    /// @brief 收集本类声明的属性。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    std::string header_;
    Element page_;
    bool selected_ = false;
    bool hovered_ = false;
    bool pressed_ = false;
    detail::VisualSlot<style::createTabItemVisual> visual_{visualHost()};
};

} // namespace jewel
