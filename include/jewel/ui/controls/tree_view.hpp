#pragma once

/// @file
/// @brief 树视图 `TreeView` 与树条目 `TreeViewItem`：可展开的层级选择控件。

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
#include <jewel/graphics/svg_document.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/controls/selection_mode.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 树视图控件的前向声明。
class TreeView;

/// @brief 树视图条目（设计 05 §7.1.26）：树中的一行标题 + 可折叠的子条目。
///
/// 每个条目是一行可聚焦、可选择的标题，加上一组子条目（`items()`）。标题行显示展开
/// 箭头（有子条目时）、可选图标、标题文字、辅助文本与尾部文本；深度由它在树中的位置
/// 决定，外观实现按深度缩进。子条目由条目自己的子树宿主承载，收起时只折叠宿主并清除
/// 其中焦点，不会卸载子条目——子树的展开状态与控件身份在再次展开时保留。
///
/// 条目通常由 `TreeView::roots()` 交给树管理：选中与键盘漫游归 `TreeView`，用户点击
/// 标题行（或聚焦后按空格/回车）会选中并激活条目，点击箭头只切换展开状态。条目自己
/// 仍保存展开状态与 `onExpandedChanged(bool)` 回调；程序化写入 `isExpanded()` 不回调，
/// 用户操作（点击箭头、键盘左右键、`toggle()`）才会回调。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；交给 `TreeView::roots()` 或父条目的 `items()` 后由它们持有引用。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API TreeViewItem : public Control {
public:
    /// @brief 展开状态变化回调：参数是新的展开状态。
    using ExpandedHandler = std::function<void(bool)>;

    /// @brief 构造空标题的叶子条目。
    TreeViewItem();

    /// @brief 以标题构造叶子条目。
    /// @param[in] header 标题文字，UTF-8 编码。
    explicit TreeViewItem(std::string header);

    /// @brief 以标题与子条目构造条目。
    /// @param[in] header 标题文字，UTF-8 编码。
    /// @param[in] items 子条目列表。
    TreeViewItem(std::string header, std::vector<Ref<TreeViewItem>> items);

    /// @brief 在指定调度器上构造叶子条目。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit TreeViewItem(Dispatcher& dispatcher);

    /// @brief 销毁条目并卸载子条目。
    ~TreeViewItem() override;

    /// @brief 该类型的运行时标识。
    /// @return `TreeViewItem` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<TreeViewItem>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(TreeViewItem)

    /// @brief 设置标题文字。
    /// @param[in] value 标题文字；空字符串表示不画标题。
    /// @return 自身引用，便于链式调用。
    TreeViewItem& header(std::string value);

    /// @brief 当前标题文字。
    /// @return 标题文字的引用。
    const std::string& header() const noexcept { return header_; }

    /// @brief 设置辅助文本（标题下方第二行）。
    /// @param[in] value 辅助文本；空字符串回到单行条目。
    /// @return 自身引用，便于链式调用。
    TreeViewItem& supportingText(std::string value);

    /// @brief 当前辅助文本。
    /// @return 辅助文本的引用。
    const std::string& supportingText() const noexcept { return supporting_; }

    /// @brief 设置尾部文本。
    /// @param[in] value 尾部文本；空字符串表示没有。
    /// @return 自身引用，便于链式调用。
    TreeViewItem& trailingText(std::string value);

    /// @brief 当前尾部文本。
    /// @return 尾部文本的引用。
    const std::string& trailingText() const noexcept { return trailing_; }

    /// @brief 设置行首图标。
    /// @param[in] value 24×24 的 SVG 文档；空文档表示没有图标。
    /// @return 自身引用，便于链式调用。
    TreeViewItem& icon(SvgDocument value);

    /// @brief 当前行首图标。
    /// @return 图标文档的引用。
    const SvgDocument& icon() const noexcept { return icon_; }

    /// @brief 设置子条目。
    /// @param[in] value 子条目列表；空列表让条目成为叶子。
    /// @return 自身引用，便于链式调用。
    TreeViewItem& items(std::vector<Ref<TreeViewItem>> value);

    /// @brief 当前子条目列表。
    /// @return 子条目列表的引用。
    const std::vector<Ref<TreeViewItem>>& items() const noexcept { return items_; }

    /// @brief 子条目数量。
    /// @return 条目个数。
    std::size_t itemCount() const noexcept { return items_.size(); }

    /// @brief 是否拥有子条目。
    /// @return 至少有一个子条目时为 `true`。
    bool hasItems() const noexcept { return !items_.empty(); }

    /// @brief 按下标读取子条目。
    /// @param[in] index 子条目下标。
    /// @return 子条目；越界或空引用时为 `nullptr`。
    TreeViewItem* itemAt(std::size_t index) const noexcept;

    /// @brief 设置展开状态（程序化写入，不回调）。
    /// @param[in] value `true` 表示展开子条目。
    /// @return 自身引用，便于链式调用。
    TreeViewItem& isExpanded(bool value);

    /// @brief 当前是否展开。
    /// @return 展开时为 `true`；默认收起。
    bool isExpanded() const noexcept { return expanded_; }

    /// @brief 切换展开状态并调用回调。
    ///
    /// 与用户点击箭头或键盘左右键等价；`isExpanded()` 是程序化写入，不回调。
    void toggle();

    /// @brief 设置展开状态变化回调。
    /// @param[in] handler 状态因用户操作改变后调用的处理器；传空函数清除。
    /// @return 自身引用，便于链式调用。
    TreeViewItem& onExpandedChanged(ExpandedHandler handler);

    /// @brief 当前展开状态变化回调。
    /// @return 处理器引用。
    const ExpandedHandler& expandedChanged() const noexcept { return expandedChanged_; }

    /// @brief 设置选中态（声明式写入，不回调）。
    ///
    /// 通常由 `TreeView` 按选中集合写入；条目单独使用时也可以直接设置。
    /// @param[in] value 选中时为 `true`。
    /// @return 自身引用，便于链式调用。
    TreeViewItem& selected(bool value);

    /// @brief 当前是否选中。
    /// @return 选中时为 `true`。
    bool isSelected() const noexcept { return selected_; }

    /// @brief 条目在树中的深度（根条目为 0）。
    /// @return 祖先 `TreeViewItem` 的数量。
    int depth() const noexcept;

    /// @brief 父条目。
    /// @return 父条目指针；根条目或未挂载时为 `nullptr`。
    TreeViewItem* parentItem() const noexcept;

private:
    friend class TreeView;

    void init();
    std::string headerValue() const { return header_; }
    std::string supportingValue() const { return supporting_; }
    std::string trailingValue() const { return trailing_; }
    SvgDocument iconValue() const { return icon_; }
    std::vector<Ref<TreeViewItem>> itemsValue() const { return items_; }
    bool expandedValue() const noexcept { return expanded_; }
    bool selectedValue() const noexcept { return selected_; }
    void writeHeader(std::string value);
    void writeSupportingText(std::string value);
    void writeTrailingText(std::string value);
    void writeIcon(SvgDocument value);
    void writeItems(std::vector<Ref<TreeViewItem>> value);
    void writeExpanded(bool value);
    void writeSelected(bool value);

    TreeView* ownerTree() const noexcept;
    void performActivate();
    void ensureHost();
    void syncHostItems(bool quiet);
    void syncHostActivation();
    void animateReveal();
    void onRevealChanged();
    void refreshVisual();
    style::TreeViewItemView view() const;
    Shape rowSurface() const;

protected:
    /// @brief 测量标题行与（展开时的）子条目。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 排列标题行与子条目宿主。
    /// @param[in] finalRect 最终矩形，单位 DIP。
    void arrange(Rect finalRect) override;

    /// @brief 绘制标题行（子条目由宿主随后绘制）。
    /// @param[in,out] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 命中区域只覆盖标题行，不覆盖子条目区域。
    /// @return 标题行矩形形状。
    Shape surfaceGeometry() const override;

    /// @brief 指针：标题行悬停、按下、选中激活与箭头切换。
    /// @param[in,out] args 指针事件参数。
    void onPointerEvent(PointerEventArgs& args) override;

    /// @brief 键盘：空格与回车激活条目。
    /// @param[in,out] args 键盘事件参数。
    void onKeyEvent(KeyEventArgs& args) override;

    /// @brief 焦点变化时刷新外观。
    /// @param[in,out] args 焦点事件参数。
    void onFocusChanged(FocusEventArgs& args) override;

    /// @brief 禁用时清掉悬停、按下状态并清掉本子树焦点。
    /// @param[in] enabled 是否可用。
    void onEnabledChanged(bool enabled) override;

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

    /// @brief 让展开回调随元素快照往返。
    /// @return 声明式载荷。
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;

    /// @brief 接收元素快照里的展开回调。
    /// @param[in] payload 声明式载荷。
    void applyElement(const detail::ElementPayload& payload) override;

public:
    /// @brief 属性标识：标题文字。
    static inline const PropertyDescriptor<std::string> HeaderProperty =
        detail::makeProperty<std::string, TreeViewItem, &TreeViewItem::writeHeader,
                             &TreeViewItem::headerValue>("TreeViewItem.Header",
                                                         Invalidation::Measure);

    /// @brief 属性标识：辅助文本。
    static inline const PropertyDescriptor<std::string> SupportingTextProperty =
        detail::makeProperty<std::string, TreeViewItem,
                             &TreeViewItem::writeSupportingText,
                             &TreeViewItem::supportingValue>("TreeViewItem.SupportingText",
                                                             Invalidation::Measure);

    /// @brief 属性标识：尾部文本。
    static inline const PropertyDescriptor<std::string> TrailingTextProperty =
        detail::makeProperty<std::string, TreeViewItem, &TreeViewItem::writeTrailingText,
                             &TreeViewItem::trailingValue>("TreeViewItem.TrailingText",
                                                           Invalidation::Measure);

    /// @brief 属性标识：行首图标。
    static inline const PropertyDescriptor<SvgDocument> IconProperty =
        detail::makeProperty<SvgDocument, TreeViewItem, &TreeViewItem::writeIcon,
                             &TreeViewItem::iconValue>("TreeViewItem.Icon",
                                                       Invalidation::Measure);

    /// @brief 属性标识：子条目。
    static inline const PropertyDescriptor<std::vector<Ref<TreeViewItem>>> ItemsProperty =
        detail::makeProperty<std::vector<Ref<TreeViewItem>>, TreeViewItem,
                             &TreeViewItem::writeItems, &TreeViewItem::itemsValue>(
            "TreeViewItem.Items", Invalidation::Measure);

    /// @brief 属性标识：展开状态。
    static inline const PropertyDescriptor<bool> IsExpandedProperty =
        detail::makeProperty<bool, TreeViewItem, &TreeViewItem::writeExpanded,
                             &TreeViewItem::expandedValue>("TreeViewItem.IsExpanded",
                                                           Invalidation::Measure);

    /// @brief 属性标识：选中态。
    static inline const PropertyDescriptor<bool> SelectedProperty =
        detail::makeProperty<bool, TreeViewItem, &TreeViewItem::writeSelected,
                             &TreeViewItem::selectedValue>("TreeViewItem.Selected",
                                                           Invalidation::Paint);

private:
    std::string header_;
    std::string supporting_;
    std::string trailing_;
    SvgDocument icon_;
    std::vector<Ref<TreeViewItem>> items_;
    bool expanded_ = false;
    bool selected_ = false;
    bool hovered_ = false;
    bool pressed_ = false;
    bool pressedOnChevron_ = false;
    ExpandedHandler expandedChanged_;
    detail::VisualSlot<style::createTreeViewItemVisual> visual_{visualHost()};
    Ref<Widget> host_;
    // 展开进度：0 收起、1 完全展开；驱动子条目高度、裁剪与箭头旋转。
    anim::AnimatedValue<float> reveal_{0.0f};
    anim::AnimationHandle revealAnimation_;
    Rect rowRect_;
    float rowHeight_ = 0.0f;
    float childrenHeight_ = 0.0f;
};

/// @brief 树视图（设计 05 §7.1.26）：层级条目、展开收起、选择与键盘漫游。
///
/// `TreeView` 把一组根 `TreeViewItem`（`roots()`）竖排成树：每个条目可以有任意层子条目，
/// 展开时子条目缩进排在标题行下方，收起时只折叠子条目宿主并清除其中焦点，不会卸载
/// 子条目。控件负责选中集合与方向键漫游，每个可见条目是一个焦点停靠点：
///
/// - **指针**：点击标题行选中并激活条目，点击箭头只切换展开状态；点击子条目不会误触发
///   父条目。禁用条目与禁用的树不响应输入。
/// - **键盘**：`↑`/`↓` 在可见条目间移动焦点（跳过折叠子树与禁用项），`Home`/`End` 跳到
///   首尾，`→` 展开条目或进入首个子条目，`←` 收起条目或回到父条目，空格/回车选中并激活
///   条目。跑出边界时不处理事件，外层滚动容器仍能收到按键。
/// - **选中**：`selectionMode()` 取 `None`/`Single`（默认）/`Multiple`；`selectedItem()`
///   与 `selectedItems()` 读写选中集合（程序化写入不回调）。用户操作改变选中后先更新
///   集合与条目的 `selected` 状态，再调用 `onSelectionChanged(item)`，随后调用
///   `onItemInvoked(item)`。回调随 `TreeViewPayload` 穿过元素快照。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；根条目由 `roots()` 持有的强引用保活。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API TreeView : public Control {
public:
    /// @brief 选中变化回调：参数是选中状态发生变化的条目。
    using SelectionHandler = std::function<void(TreeViewItem*)>;

    /// @brief 条目激活回调：参数是被激活的条目。
    using InvokeHandler = std::function<void(TreeViewItem*)>;

    /// @brief 构造空树。
    TreeView();

    /// @brief 在指定调度器上构造空树。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit TreeView(Dispatcher& dispatcher);

    /// @brief 销毁树并卸载全部条目。
    ~TreeView() override;

    /// @brief 该类型的运行时标识。
    /// @return `TreeView` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<TreeView>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(TreeView)

    /// @brief 设置根条目。
    /// @param[in] value 根条目列表。
    /// @return 自身引用，便于链式调用。
    TreeView& roots(std::vector<Ref<TreeViewItem>> value);

    /// @brief 当前根条目列表。
    /// @return 根条目列表的引用。
    const std::vector<Ref<TreeViewItem>>& roots() const noexcept { return roots_; }

    /// @brief 设置选择模式。
    /// @param[in] value 选择模式；默认 `Single`。
    /// @return 自身引用，便于链式调用。
    TreeView& selectionMode(SelectionMode value);

    /// @brief 当前选择模式。
    /// @return 选择模式。
    SelectionMode selectionMode() const noexcept { return selectionMode_; }

    /// @brief 设置选中的条目集合（程序化写入，不回调）。
    /// @param[in] value 选中条目集合；不在树中的条目会被忽略。
    /// @return 自身引用，便于链式调用。
    TreeView& selectedItems(std::vector<Ref<TreeViewItem>> value);

    /// @brief 当前选中的条目集合。
    /// @return 选中集合，按写入顺序排列。
    const std::vector<Ref<TreeViewItem>>& selectedItems() const noexcept {
        return selectedItems_;
    }

    /// @brief 设置唯一选中的条目（程序化写入，不回调）。
    ///
    /// 传入 `nullptr` 清空选中；多选模式下会替换为只含该条目的集合（条目本来就在
    /// 多选集合里时保持不变，便于双向绑定回写首个选中项）。
    /// @param[in] value 树中的条目；不在树中时忽略。
    /// @return 自身引用，便于链式调用。
    TreeView& selectedItem(TreeViewItem* value);

    /// @brief 当前选中的条目。
    /// @return 没有选中时为 `nullptr`；多选时返回首个选中条目。
    TreeViewItem* selectedItem() const noexcept;

    /// @brief 判断条目是否选中。
    /// @param[in] item 条目。
    /// @return 在选中集合中时为 `true`。
    bool isSelected(const TreeViewItem& item) const noexcept;

    /// @brief 设置选中变化回调。
    /// @param[in] handler 用户操作改变选中后调用的处理器；传空函数清除。
    /// @return 自身引用，便于链式调用。
    TreeView& onSelectionChanged(SelectionHandler handler);

    /// @brief 当前选中变化回调。
    /// @return 处理器引用。
    const SelectionHandler& selectionChanged() const noexcept { return selectionChanged_; }

    /// @brief 设置条目激活回调。
    /// @param[in] handler 用户激活条目时调用的处理器；传空函数清除。
    /// @return 自身引用，便于链式调用。
    TreeView& onItemInvoked(InvokeHandler handler);

    /// @brief 当前条目激活回调。
    /// @return 处理器引用。
    const InvokeHandler& itemInvoked() const noexcept { return itemInvoked_; }

private:
    friend class TreeViewItem;

    void init();
    Ref<TreeViewItem> selectedItemValue() const;
    std::vector<Ref<TreeViewItem>> selectedItemsValue() const { return selectedItems_; }
    // 属性键读取函数要求按值返回；根条目访问器本身返回引用，这里转发一份副本。
    std::vector<Ref<TreeViewItem>> rootsView() const { return roots_; }
    void writeRoots(std::vector<Ref<TreeViewItem>> value);
    void writeSelectionMode(SelectionMode value);
    void writeSelectedItem(Ref<TreeViewItem> value);
    void writeSelectedItems(std::vector<Ref<TreeViewItem>> value);
    void ensureHost();
    void syncHostItems(bool quiet);
    void normalizeSelection(std::vector<Ref<TreeViewItem>>& selection) const;
    void applySelectionToItems() const;
    bool applySelection(std::vector<Ref<TreeViewItem>> next);
    void activateItem(TreeViewItem& item);
    void pruneSelection();
    bool containsItem(const TreeViewItem& item) const;
    Ref<TreeViewItem> findItemRef(const TreeViewItem& item) const;
    std::vector<TreeViewItem*> visibleItems() const;
    TreeViewItem* focusedItem() const;
    void notifySelectionKeys();

protected:
    /// @brief 测量全部根条目。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 把根条目宿主排进内容盒。
    /// @param[in] finalRect 最终矩形，单位 DIP。
    void arrange(Rect finalRect) override;

    /// @brief 键盘漫游、展开收起与进入子条目。
    /// @param[in,out] args 键盘事件参数。
    void onKeyEvent(KeyEventArgs& args) override;

    /// @brief 禁用时清掉本树焦点。
    /// @param[in] enabled 是否可用。
    void onEnabledChanged(bool enabled) override;

    /// @brief 空背景不接住指针事件。
    /// @param[in] localPoint 查询点。
    /// @param[in] options 命中测试开关。
    /// @param[in,out] result 命中结果。
    /// @return 恒为 `false`：点击落在条目上才由条目接收。
    bool hitTestCore(Point localPoint, const HitTestOptions& options,
                     HitTestResult& result) const override;

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

    /// @brief 把声明式命令接到条目激活上。
    /// @param[in] command 命令。
    void applyCommand(const Command& command) override;

    /// @brief 让选择与激活回调随元素快照往返。
    /// @return 声明式载荷。
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;

    /// @brief 接收元素快照里的选择与激活回调。
    /// @param[in] payload 声明式载荷。
    void applyElement(const detail::ElementPayload& payload) override;

public:
    /// @brief 属性标识：根条目。
    static inline const PropertyDescriptor<std::vector<Ref<TreeViewItem>>> RootsProperty =
        detail::makeProperty<std::vector<Ref<TreeViewItem>>, TreeView, &TreeView::writeRoots,
                             &TreeView::rootsView>("TreeView.Roots", Invalidation::Measure);

    /// @brief 属性标识：选择模式。
    static inline const PropertyDescriptor<SelectionMode> SelectionModeProperty =
        detail::makeProperty<SelectionMode, TreeView, &TreeView::writeSelectionMode,
                             &TreeView::selectionMode>("TreeView.SelectionMode",
                                                       Invalidation::Paint);

    /// @brief 属性标识：唯一选中的条目。
    static inline const PropertyDescriptor<Ref<TreeViewItem>> SelectedItemProperty =
        detail::makeProperty<Ref<TreeViewItem>, TreeView, &TreeView::writeSelectedItem,
                             &TreeView::selectedItemValue>("TreeView.SelectedItem",
                                                           Invalidation::Paint);

    /// @brief 属性标识：选中的条目集合。
    static inline const PropertyDescriptor<std::vector<Ref<TreeViewItem>>> SelectedItemsProperty =
        detail::makeProperty<std::vector<Ref<TreeViewItem>>, TreeView,
                             &TreeView::writeSelectedItems, &TreeView::selectedItemsValue>(
            "TreeView.SelectedItems", Invalidation::Paint);

private:
    std::vector<Ref<TreeViewItem>> roots_;
    std::vector<Ref<TreeViewItem>> selectedItems_;
    SelectionMode selectionMode_ = SelectionMode::Single;
    SelectionHandler selectionChanged_;
    InvokeHandler itemInvoked_;
    Ref<Widget> host_;
};

} // namespace jewel
