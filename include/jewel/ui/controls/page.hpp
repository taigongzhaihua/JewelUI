#pragma once

/// @file
/// @brief 页面容器 `Page`：`Frame` 导航与 `TabItem` 页面共用的纯内容宿主。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <string>

namespace jewel {

/// @brief 持有页面和导航历史的宿主。
class Frame;

/// @brief 页面容器（设计 05 §7.2）：一个可设置标题的内容宿主。
///
/// `Page` 只是内容容器：内容、内边距与背景由它自己的继承属性提供，标题供 `Frame`、
/// `TabControl` 或窗口宿主读取；导航历史、Tab 选中与切换逻辑都不在这里。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；内容元素随元素树协调，页面由 `Frame`/`TabControl` 的页面承载件
/// 物化并保活。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Page : public ContentControl {
public:
    /// @brief 构造空页面。
    Page() noexcept;

    /// @brief 在指定调度器上构造空页面。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Page(Dispatcher& dispatcher);

    /// @brief 销毁页面。
    ~Page() override;

    /// @brief 该类型的运行时标识。
    /// @return `Page` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Page>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Page)

    /// @brief 设置页面标题。
    /// @param[in] value 标题文本；空字符串表示没有标题。
    /// @return 自身引用，便于链式调用。
    Page& title(std::string value);

    /// @brief 当前页面标题。
    /// @return 标题文本。
    const std::string& title() const noexcept { return title_; }

    /// @brief 查询当前页面所属的导航宿主。
    /// @return 最近一层 Frame；尚未挂载或不在 Frame 内时为空。
    Frame* frame() const noexcept;

private:
    void writeTitle(std::string value);
    std::string titleValue() const { return title_; }

public:
    /// @brief 属性标识：页面标题。
    /// @param Title 名称实参 `"Page.Title"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参：标题本身只在需要时被宿主读取，不参与本控件绘制。
    /// @return 以 `"Page.Title"` 为名的属性标识。
    static inline const PropertyDescriptor<std::string> TitleProperty =
        detail::makeProperty<std::string, Page, &Page::writeTitle, &Page::titleValue>(
            "Page.Title", Invalidation::Paint);

protected:
    /// @brief 绘制显式设置的背景（未设置时透明，由宿主背景透出）。
    /// @param[in,out] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 收集本类声明的属性。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    std::string title_;
};

} // namespace jewel
