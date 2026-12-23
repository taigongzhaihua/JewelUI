#pragma once

/// @file
/// @brief 导航视图 `NavigationView`：自适应侧边导航面板 + 内容区。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/animation_handle.hpp>
#include <jewel/core/export.hpp>
#include <jewel/core/ref.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/controls/navigation_item.hpp>
#include <jewel/ui/controls/search_box.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace jewel {

/// @brief 导航面板显示方式。
///
/// 与 WinUI `NavigationView.PaneDisplayMode` 同一套骨架：
/// - `Left`：展开面板内嵌在左侧，收起时不占空间；
/// - `LeftCompact`：收起时保留一条图标窄栏，打开时展开并让内容区让位；
/// - `LeftMinimal`：收起时不占空间，打开时浮在内容区上并带遮罩；
/// - `Top`：横向导航条固定在内容区上方，条目从左到右排列，放不下的条目收进
///   右侧的“更多”溢出菜单；不显示开合按钮、面板标题、搜索与面板底栏；
/// - `Auto`：按可用宽度在三种左侧模式之间自动切换（宽 ≥ 1000 → `Left`，宽 ≥ 640 →
///   `LeftCompact`，更窄 → `LeftMinimal`）。
enum class NavigationViewPaneDisplayMode : std::uint8_t {
    Auto = 0,        ///< 按可用宽度自动选择。
    Left = 1,        ///< 展开面板（内嵌）。
    LeftCompact = 2, ///< 图标窄栏（内嵌）。
    LeftMinimal = 3, ///< 最小形态（浮层）。
    Top = 4,         ///< 顶部横向导航条（带溢出菜单）。
};

/// @brief 导航视图（设计 05 §7.1.24）：侧边导航面板 + 内容区。
///
/// 面板由四段结构组成：可选的 `paneHeader()`、`items()` 主导航、`footerItems()` 页脚导航、
/// 可选的独立 `settingsItem()`（设置入口）以及贴底的 `paneFooter()` 自定义内容。导航项
/// 拥有独立外观：展开时是带圆角指示器的图标 + 标签行，收起时只画居中图标；条目可以是
/// 普通项、分组标题或分隔线，普通项还可以挂子项形成可展开的二级导航。控件负责单选、
/// 树形展开、行漫游、开合动画、自适应显示方式、遮罩轻触与 `Esc` 收起。
///
/// @par 选中与激活
/// `selectedIndex()` 是所有条目的稳定统一下标：按先序依次展开主条目树、页脚条目树，最后
/// 是设置项；收起父项不会改变已有条目的下标。程序化写入只改选中，不回调；目标在折叠
/// 祖先里时会自动展开祖先。用户点击条目（或聚焦后按空格/回车）先更新选中并触发
/// `onSelectionChanged(index)`，再触发 `onItemInvoked(index)`；有子项的普通项同时切换
/// 展开状态。控件会接管每个条目的点击回调，条目自己的点击动作请放在上述回调里。
///
/// @par 面板
/// `paneDisplayMode()` 选择显示方式，`effectivePaneDisplayMode()` 报告当前实际生效的
/// 一种（`Auto` 解析后）。`isPaneOpen()` 控制打开状态；只有用户操作（点击开合按钮、
/// 点击遮罩、按 `Esc` 或浮层模式下选中条目自动收起）改变开合时才会调用
/// `onPaneOpenChanged(bool)`，程序化写入不回调。面板开合走与设计包一致的平滑动画。
///
/// @par 内容与插槽
/// `paneHeader()` 放在面板顶部开合按钮右侧；`paneFooter()` 贴在面板底部；`header()` 是
/// 内容区顶部的页面标题区；`content()` 是主内容。四个都是元素槽，内部以页面承载件挂载并
/// 保活：面板收起、切换显示方式或选中条目都不会卸载内容。`backButtonVisible(true)` 在内容
/// 标题区左侧显示返回按钮，`backButtonEnabled()` 控制其可用状态，点击或按 `Alt+Left`
/// 触发 `onBackRequested()`。
///
/// @par 搜索
/// `searchVisible(true)` 时展开的面板里出现一个 `SearchBox`；窄栏形态自动隐藏。用户输入
/// 触发 `onSearchTextChanged(text)`，提交触发 `onSearchSubmitted(text)`；程序化写入
/// `searchText()` 只改文本与 `SearchTextProperty` 观察者，不触发回调。
///
/// @par 禁用
/// `enabled(false)` 让整棵子树不参与命中，开合按钮、遮罩与条目都不再响应输入。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；条目控件由调用方创建并由导航视图持有引用。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API NavigationView : public Control {
public:
    /// @brief 选中变化回调：参数是统一下标。
    using SelectionHandler = std::function<void(int)>;

    /// @brief 条目激活回调：参数是统一下标。
    using InvokeHandler = std::function<void(int)>;

    /// @brief 面板开合变化回调：参数是新的开合状态。
    using PaneOpenHandler = std::function<void(bool)>;

    /// @brief 搜索文本回调类型。
    using TextHandler = SearchBox::TextHandler;

    /// @brief 构造空的导航视图：默认 `Auto`、面板打开、展开宽 320、窄栏宽 48。
    NavigationView();

    /// @brief 在指定调度器上构造空的导航视图。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit NavigationView(Dispatcher& dispatcher);

    /// @brief 销毁导航视图。
    ~NavigationView() override;

    /// @brief 该类型的运行时标识。
    /// @return `NavigationView` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<NavigationView>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(NavigationView)

    /// @brief 设置面板显示方式。
    /// @param value 显示方式；默认 `Auto`。
    /// @return 自身引用，便于链式调用。
    NavigationView& paneDisplayMode(NavigationViewPaneDisplayMode value);

    /// @brief 当前面板显示方式（可能是 `Auto`）。
    /// @return 显示方式。
    NavigationViewPaneDisplayMode paneDisplayMode() const noexcept { return displayMode_; }

    /// @brief 当前实际生效的显示方式（`Auto` 已按最近一次测量的宽度解析）。
    /// @return 解析后的显示方式。
    NavigationViewPaneDisplayMode effectivePaneDisplayMode() const noexcept;

    /// @brief 设置面板是否打开（程序化写入，不回调）。
    /// @param value 打开时为 `true`。
    /// @return 自身引用，便于链式调用。
    NavigationView& isPaneOpen(bool value);

    /// @brief 面板当前是否打开。
    /// @return 打开时为 `true`。
    bool isPaneOpen() const noexcept { return paneOpen_; }

    /// @brief 设置面板打开时的宽度。
    /// @param value 宽度，单位 DIP；负值按 0 处理。
    /// @return 自身引用，便于链式调用。
    NavigationView& openPaneLength(float value);

    /// @brief 面板打开时的宽度。
    /// @return 宽度，单位 DIP；默认 320。
    float openPaneLength() const noexcept { return openPaneLength_; }

    /// @brief 设置紧凑窄栏宽度。
    /// @param value 宽度，单位 DIP；负值按 0 处理。
    /// @return 自身引用，便于链式调用。
    NavigationView& compactPaneLength(float value);

    /// @brief 紧凑窄栏宽度。
    /// @return 宽度，单位 DIP；默认 48。
    float compactPaneLength() const noexcept { return compactPaneLength_; }

    /// @brief 设置是否显示面板开合按钮。
    /// @param value 默认 `true`。
    /// @return 自身引用，便于链式调用。
    NavigationView& paneToggleVisible(bool value);

    /// @brief 当前是否显示面板开合按钮。
    /// @return 显示时为 `true`。
    bool paneToggleVisible() const noexcept { return paneToggleVisible_; }

    /// @brief 设置面板顶部内容（开合按钮右侧）。
    /// @param value 元素；空元素表示没有。
    /// @return 自身引用，便于链式调用。
    NavigationView& paneHeader(Element value);

    /// @brief 当前面板顶部内容。
    /// @return 元素引用。
    const Element& paneHeader() const noexcept { return paneHeader_; }

    /// @brief 设置贴在面板底部的内容。
    /// @param value 元素；空元素表示没有。
    /// @return 自身引用，便于链式调用。
    NavigationView& paneFooter(Element value);

    /// @brief 当前面板底部内容。
    /// @return 元素引用。
    const Element& paneFooter() const noexcept { return paneFooter_; }

    /// @brief 设置内容区顶部的页面标题区（开合按钮出现在同一行）。
    /// @param value 元素；空元素表示没有。
    /// @return 自身引用，便于链式调用。
    NavigationView& header(Element value);

    /// @brief 当前内容区标题区。
    /// @return 元素引用。
    const Element& header() const noexcept { return header_; }

    /// @brief 设置主内容区元素。
    /// @param value 元素；空元素表示没有内容。
    /// @return 自身引用，便于链式调用。
    NavigationView& content(Element value);

    /// @brief 承载已有的控件实例（例如由窗口持有的 Frame），替换元素内容。
    /// @param value 同一调度器上尚未挂到其他父节点的控件。
    /// @return 自身引用。
    NavigationView& content(Ref<Widget> value);

    /// @brief 直接交给内容槽的控件。
    /// @return 已提供的实例；使用元素内容时为空。
    const Ref<Widget>& contentView() const noexcept { return contentView_; }

    /// @brief 当前主内容区元素。
    /// @return 元素引用。
    const Element& content() const noexcept { return content_; }

    /// @brief 设置主导航条目。
    /// @param value `NavigationItem` 列表；控件会接管点击、选中与展开/收起形态。
    /// @return 自身引用，便于链式调用。
    NavigationView& items(std::vector<Ref<NavigationItem>> value);

    /// @brief 当前主导航条目。
    /// @return 条目列表引用。
    const std::vector<Ref<NavigationItem>>& items() const noexcept { return items_; }

    /// @brief 设置页脚导航条目（贴在面板底部、设置项上方）。
    /// @param value `NavigationItem` 列表；同样可包含子项。
    /// @return 自身引用，便于链式调用。
    NavigationView& footerItems(std::vector<Ref<NavigationItem>> value);

    /// @brief 当前页脚导航条目。
    /// @return 条目列表引用。
    const std::vector<Ref<NavigationItem>>& footerItems() const noexcept { return footerItems_; }

    /// @brief 设置是否显示贴底设置项。
    ///
    /// 没有显式提供 `settingsItem()` 时自动创建带设置图标与“设置”标签的默认条目。
    /// @param value 显示时为 `true`。
    /// @return 自身引用，便于链式调用。
    NavigationView& settingsVisible(bool value);

    /// @brief 当前是否显示设置项。
    /// @return 显示时为 `true`。
    bool settingsVisible() const noexcept { return settingsVisible_; }

    /// @brief 设置自定义设置项。
    /// @param value 导航项；传空恢复默认设置项（若设置项可见）。
    /// @return 自身引用，便于链式调用。
    NavigationView& settingsItem(Ref<NavigationItem> value);

    /// @brief 当前设置项。
    /// @return 设置项引用；未创建时为空。
    const Ref<NavigationItem>& settingsItem() const noexcept { return settingsItem_; }

    /// @brief 全部条目数量（主条目及其子项、页脚条目及其子项、设置项）。
    /// @return 数量。
    std::size_t itemCount() const noexcept;

    /// @brief 按下标取条目（稳定先序：主条目树、页脚条目树、设置项）。
    /// @param index 下标。
    /// @return 条目指针；越界或空引用时为 `nullptr`。
    NavigationItem* itemAt(std::size_t index) const noexcept;

    /// @brief 设置选中的统一下标（程序化写入，不回调）。
    ///
    /// 负值、越界或指向标题/分隔线时表示不选中任何条目；目标位于折叠祖先中时会先展开
    /// 这些祖先。
    /// @param value 统一下标。
    /// @return 自身引用，便于链式调用。
    NavigationView& selectedIndex(int value);

    /// @brief 当前选中的统一下标。
    /// @return 下标；没有选中时为 `-1`。
    int selectedIndex() const noexcept { return selectedIndex_; }

    /// @brief 当前选中的条目。
    /// @return 条目指针；没有选中时为 `nullptr`。
    NavigationItem* selectedItem() const noexcept;

    /// @brief 设置选中变化回调（只在用户操作真正改变选中后调用）。
    /// @param handler 回调；传空函数清除。
    /// @return 自身引用，便于链式调用。
    NavigationView& onSelectionChanged(SelectionHandler handler);

    /// @brief 设置条目激活回调（用户点击或按回车/空格激活条目后调用）。
    /// @param handler 回调；传空函数清除。
    /// @return 自身引用，便于链式调用。
    NavigationView& onItemInvoked(InvokeHandler handler);

    /// @brief 设置面板开合变化回调（只在用户操作改变开合后调用）。
    /// @param handler 回调；传空函数清除。
    /// @return 自身引用，便于链式调用。
    NavigationView& onPaneOpenChanged(PaneOpenHandler handler);

    /// @brief 当前面板开合变化回调。
    /// @return 处理器引用。
    const PaneOpenHandler& paneOpenChanged() const noexcept { return paneOpenChanged_; }

    /// @brief 返回按钮回调类型。
    using BackHandler = std::function<void()>;

    /// @brief 设置内容标题区是否显示返回按钮。
    /// @param value 显示时为 `true`；默认 `false`。
    /// @return 自身引用，便于链式调用。
    NavigationView& backButtonVisible(bool value);

    /// @brief 当前是否显示返回按钮。
    /// @return 显示时为 `true`。
    bool backButtonVisible() const noexcept { return backButtonVisible_; }

    /// @brief 设置返回按钮是否可用。
    /// @param value 可用时为 `true`；默认 `true`。
    /// @return 自身引用，便于链式调用。
    NavigationView& backButtonEnabled(bool value);

    /// @brief 当前返回按钮是否可用。
    /// @return 可用时为 `true`。
    bool backButtonEnabled() const noexcept { return backButtonEnabled_; }

    /// @brief 设置返回请求回调（点击返回按钮或按 `Alt+Left` 时调用）。
    /// @param handler 回调；传空函数清除。
    /// @return 自身引用，便于链式调用。
    NavigationView& onBackRequested(BackHandler handler);

    /// @brief 当前返回请求回调。
    /// @return 处理器引用。
    const BackHandler& backRequested() const noexcept { return backRequested_; }

    /// @brief 设置是否在展开的面板里显示搜索框。
    /// @param value 默认 `false`。
    /// @return 自身引用，便于链式调用。
    NavigationView& searchVisible(bool value);

    /// @brief 当前是否显示搜索框。
    /// @return 显示时为 `true`。
    bool searchVisible() const noexcept { return searchVisible_; }

    /// @brief 设置搜索框占位文本。
    /// @param value 占位文本；默认空。
    /// @return 自身引用，便于链式调用。
    NavigationView& searchPlaceholder(std::string value);

    /// @brief 当前搜索框占位文本。
    /// @return 占位文本引用。
    const std::string& searchPlaceholder() const noexcept { return searchPlaceholder_; }

    /// @brief 设置搜索框文本（程序化写入，不触发 `onSearchTextChanged`）。
    /// @param value 新文本。
    /// @return 自身引用，便于链式调用。
    NavigationView& searchText(std::string value);

    /// @brief 当前搜索框文本。
    /// @return 文本引用。
    const std::string& searchText() const noexcept { return searchText_; }

    /// @brief 设置用户改变搜索文本后的回调。
    /// @param handler 回调；传空函数清除。
    /// @return 自身引用，便于链式调用。
    NavigationView& onSearchTextChanged(TextHandler handler);

    /// @brief 设置搜索提交回调（`Enter` 或小键盘 `Enter`）。
    /// @param handler 回调；传空函数清除。
    /// @return 自身引用，便于链式调用。
    NavigationView& onSearchSubmitted(TextHandler handler);

private:
    void writePaneDisplayMode(NavigationViewPaneDisplayMode value);
    void writePaneOpen(bool value);
    void writeOpenPaneLength(float value);
    void writeCompactPaneLength(float value);
    void writePaneToggleVisible(bool value);
    void writePaneHeader(Element value);
    void writePaneFooter(Element value);
    void writeHeader(Element value);
    void writeContent(Element value);
    void writeContentView(Ref<Widget> value);
    void writeSelectedIndex(int value);
    void writeSearchVisible(bool value);
    void writeSearchPlaceholder(std::string value);
    void writeSearchText(std::string value);
    void writeItems(std::vector<Ref<NavigationItem>> value);
    void writeFooterItems(std::vector<Ref<NavigationItem>> value);
    void writeSettingsVisible(bool value);
    void writeSettingsItem(Ref<NavigationItem> value);
    void writeBackButtonVisible(bool value);
    void writeBackButtonEnabled(bool value);

    NavigationViewPaneDisplayMode displayModeValue() const noexcept { return displayMode_; }
    bool paneOpenValue() const noexcept { return paneOpen_; }
    float openPaneLengthValue() const noexcept { return openPaneLength_; }
    float compactPaneLengthValue() const noexcept { return compactPaneLength_; }
    bool paneToggleVisibleValue() const noexcept { return paneToggleVisible_; }
    Element paneHeaderValue() const { return paneHeader_; }
    Element paneFooterValue() const { return paneFooter_; }
    Element headerValue() const { return header_; }
    Element contentValue() const { return content_; }
    Ref<Widget> contentViewValue() const { return contentView_; }
    int selectedIndexValue() const noexcept { return selectedIndex_; }
    bool searchVisibleValue() const noexcept { return searchVisible_; }
    std::string searchPlaceholderValue() const { return searchPlaceholder_; }
    std::string searchTextValue() const { return searchText_; }
    std::vector<Ref<NavigationItem>> itemsValue() const { return items_; }
    std::vector<Ref<NavigationItem>> footerItemsValue() const { return footerItems_; }
    bool settingsVisibleValue() const noexcept { return settingsVisible_; }
    Ref<NavigationItem> settingsItemValue() const { return settingsItem_; }
    bool backButtonVisibleValue() const noexcept { return backButtonVisible_; }
    bool backButtonEnabledValue() const noexcept { return backButtonEnabled_; }

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
    void onKeyEvent(KeyEventArgs& args) override;
    void onEnabledChanged(bool enabled) override;
    void onApplyTemplate() override;
    ControlTemplate buildDefaultTemplate() const override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    void applyCommand(const Command& command) override;
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;
    void applyElement(const detail::ElementPayload& payload) override;

public:
    /// @brief 属性标识：面板显示方式。
    static inline const PropertyDescriptor<NavigationViewPaneDisplayMode> PaneDisplayModeProperty =
        detail::makeProperty<NavigationViewPaneDisplayMode, NavigationView,
                             &NavigationView::writePaneDisplayMode,
                             &NavigationView::displayModeValue>(
            "NavigationView.PaneDisplayMode", Invalidation::Measure);

    /// @brief 属性标识：面板是否打开。
    static inline const PropertyDescriptor<bool> IsPaneOpenProperty =
        detail::makeProperty<bool, NavigationView, &NavigationView::writePaneOpen,
                             &NavigationView::paneOpenValue>("NavigationView.IsPaneOpen",
                                                             Invalidation::Measure);

    /// @brief 属性标识：面板展开宽度。
    static inline const PropertyDescriptor<float> OpenPaneLengthProperty =
        detail::makeProperty<float, NavigationView, &NavigationView::writeOpenPaneLength,
                             &NavigationView::openPaneLengthValue>(
            "NavigationView.OpenPaneLength", Invalidation::Measure);

    /// @brief 属性标识：紧凑窄栏宽度。
    static inline const PropertyDescriptor<float> CompactPaneLengthProperty =
        detail::makeProperty<float, NavigationView, &NavigationView::writeCompactPaneLength,
                             &NavigationView::compactPaneLengthValue>(
            "NavigationView.CompactPaneLength", Invalidation::Measure);

    /// @brief 属性标识：是否显示开合按钮。
    static inline const PropertyDescriptor<bool> PaneToggleVisibleProperty =
        detail::makeProperty<bool, NavigationView, &NavigationView::writePaneToggleVisible,
                             &NavigationView::paneToggleVisibleValue>(
            "NavigationView.PaneToggleVisible", Invalidation::Measure);

    /// @brief 属性标识：面板顶部内容。
    static inline const PropertyDescriptor<Element> PaneHeaderProperty =
        detail::makeProperty<Element, NavigationView, &NavigationView::writePaneHeader,
                             &NavigationView::paneHeaderValue>("NavigationView.PaneHeader",
                                                               Invalidation::Measure);

    /// @brief 属性标识：面板底部内容。
    static inline const PropertyDescriptor<Element> PaneFooterProperty =
        detail::makeProperty<Element, NavigationView, &NavigationView::writePaneFooter,
                             &NavigationView::paneFooterValue>("NavigationView.PaneFooter",
                                                               Invalidation::Measure);

    /// @brief 属性标识：内容区标题区。
    static inline const PropertyDescriptor<Element> HeaderProperty =
        detail::makeProperty<Element, NavigationView, &NavigationView::writeHeader,
                             &NavigationView::headerValue>("NavigationView.Header",
                                                           Invalidation::Measure);

    /// @brief 属性标识：主内容区。
    static inline const PropertyDescriptor<Element> ContentProperty =
        detail::makeProperty<Element, NavigationView, &NavigationView::writeContent,
                             &NavigationView::contentValue>("NavigationView.Content",
                                                            Invalidation::Measure);

    /// @brief 主内容区的现有实例，与 ContentProperty 互斥。
    static inline const PropertyDescriptor<Ref<Widget>> ContentViewProperty =
        detail::makeProperty<Ref<Widget>, NavigationView, &NavigationView::writeContentView,
                             &NavigationView::contentViewValue>("NavigationView.ContentView",
                                                                Invalidation::Measure);

    /// @brief 属性标识：选中的统一下标。
    static inline const PropertyDescriptor<int> SelectedIndexProperty =
        detail::makeProperty<int, NavigationView, &NavigationView::writeSelectedIndex,
                             &NavigationView::selectedIndexValue>(
            "NavigationView.SelectedIndex", Invalidation::Paint);

    /// @brief 属性标识：是否显示搜索框。
    static inline const PropertyDescriptor<bool> SearchVisibleProperty =
        detail::makeProperty<bool, NavigationView, &NavigationView::writeSearchVisible,
                             &NavigationView::searchVisibleValue>(
            "NavigationView.SearchVisible", Invalidation::Measure);

    /// @brief 属性标识：搜索框占位文本。
    static inline const PropertyDescriptor<std::string> SearchPlaceholderProperty =
        detail::makeProperty<std::string, NavigationView,
                             &NavigationView::writeSearchPlaceholder,
                             &NavigationView::searchPlaceholderValue>(
            "NavigationView.SearchPlaceholder", Invalidation::Paint);

    /// @brief 属性标识：搜索框文本。
    static inline const PropertyDescriptor<std::string> SearchTextProperty =
        detail::makeProperty<std::string, NavigationView, &NavigationView::writeSearchText,
                             &NavigationView::searchTextValue>("NavigationView.SearchText",
                                                               Invalidation::Paint);

    /// @brief 属性标识：主导航条目。
    static inline const PropertyDescriptor<std::vector<Ref<NavigationItem>>> ItemsProperty =
        detail::makeProperty<std::vector<Ref<NavigationItem>>, NavigationView,
                             &NavigationView::writeItems, &NavigationView::itemsValue>(
            "NavigationView.Items", Invalidation::Measure);

    /// @brief 属性标识：页脚导航条目。
    static inline const PropertyDescriptor<std::vector<Ref<NavigationItem>>> FooterItemsProperty =
        detail::makeProperty<std::vector<Ref<NavigationItem>>, NavigationView,
                             &NavigationView::writeFooterItems,
                             &NavigationView::footerItemsValue>(
            "NavigationView.FooterItems", Invalidation::Measure);

    /// @brief 属性标识：是否显示设置项。
    static inline const PropertyDescriptor<bool> SettingsVisibleProperty =
        detail::makeProperty<bool, NavigationView, &NavigationView::writeSettingsVisible,
                             &NavigationView::settingsVisibleValue>(
            "NavigationView.SettingsVisible", Invalidation::Measure);

    /// @brief 属性标识：自定义设置项。
    static inline const PropertyDescriptor<Ref<NavigationItem>> SettingsItemProperty =
        detail::makeProperty<Ref<NavigationItem>, NavigationView,
                             &NavigationView::writeSettingsItem,
                             &NavigationView::settingsItemValue>(
            "NavigationView.SettingsItem", Invalidation::Measure);

    /// @brief 属性标识：是否显示返回按钮。
    static inline const PropertyDescriptor<bool> BackButtonVisibleProperty =
        detail::makeProperty<bool, NavigationView, &NavigationView::writeBackButtonVisible,
                             &NavigationView::backButtonVisibleValue>(
            "NavigationView.BackButtonVisible", Invalidation::Measure);

    /// @brief 属性标识：返回按钮是否可用。
    static inline const PropertyDescriptor<bool> BackButtonEnabledProperty =
        detail::makeProperty<bool, NavigationView, &NavigationView::writeBackButtonEnabled,
                             &NavigationView::backButtonEnabledValue>(
            "NavigationView.BackButtonEnabled", Invalidation::Measure);

private:
    class Impl;

    void init();
    // 按可用宽度解析 Auto，并在自动切换时同步开合状态。
    void updateAdaptiveMode(float availableWidth);
    bool isOverlayMode() const noexcept;
    bool isCompactMode() const noexcept;
    bool isTopMode() const noexcept;
    float currentPaneWidth() const noexcept;
    void animatePaneProgress();
    void onPaneProgressChanged();
    void syncVisualState();
    void invalidatePresentation();
    void syncSlots();
    void syncItems(bool resetScroll = false);
    void applyItemPresentation();
    void applySelection();
    void syncOverflowPresentation();
    void rebuildOverflowMenu();
    void updateOverflowButtonState();
    void syncCompactFlyouts();
    void syncCompactFlyoutSelection();
    void syncCompactTooltips();
    void clearManagedItemState();
    Ref<Widget> buildCompactFlyoutMenu(const std::vector<Ref<NavigationItem>>& children);
    void onItemFlyoutChanged(NavigationItem* item, bool open);
    void togglePaneFromUser();
    void dismissPaneFromUser();
    void activateItem(NavigationItem* item);
    void focusItem(NavigationItem& item);
    void ensureItemVisible(NavigationItem& item);
    void requestBackFromUser();
    void onItemTreeChanged();
    void revealItem(NavigationItem& item);
    void syncPartState();
    style::NavigationViewView view() const;

    NavigationViewPaneDisplayMode displayMode_ = NavigationViewPaneDisplayMode::Auto;
    NavigationViewPaneDisplayMode resolvedMode_ = NavigationViewPaneDisplayMode::Left;
    bool paneOpen_ = true;
    float openPaneLength_ = 320.0f;
    float compactPaneLength_ = 48.0f;
    bool paneToggleVisible_ = true;
    bool searchVisible_ = false;
    std::string searchPlaceholder_;
    std::string searchText_;
    Element paneHeader_;
    Element paneFooter_;
    Element header_;
    Element content_;
    Ref<Widget> contentView_;
    std::vector<Ref<NavigationItem>> items_;
    std::vector<Ref<NavigationItem>> footerItems_;
    Ref<NavigationItem> settingsItem_;
    bool settingsVisible_ = false;
    bool backButtonVisible_ = false;
    bool backButtonEnabled_ = true;
    int selectedIndex_ = -1;
    bool compactPresentation_ = false;
    float lastAvailableWidth_ = 0.0f;
    bool hasMeasured_ = false;

    SelectionHandler selectionChanged_;
    InvokeHandler itemInvoked_;
    PaneOpenHandler paneOpenChanged_;
    TextHandler searchTextChanged_;
    TextHandler searchSubmitted_;
    BackHandler backRequested_;

    detail::VisualSlot<style::createNavigationViewVisual> visual_{visualHost()};
    std::unique_ptr<Impl> impl_;
    anim::AnimatedValue<float> paneProgress_{1.0f};
    anim::AnimationHandle paneAnimation_;
};

} // namespace jewel
