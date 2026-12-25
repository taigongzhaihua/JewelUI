#pragma once

/// @file
/// @brief 列表控件 `List`：重复器 + 选中 + 行激活 + 方向键漫游。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/controls/repeat.hpp>
#include <jewel/ui/controls/selection_mode.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <cstddef>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

namespace jewel {

/// @brief 行激活处理器：`index` 是行在数据里的下标。
///
/// 函数对象没有相等语义，而它要进属性表、**随元素快照传给挂载出来的控件**，所以像
/// `ItemsSource` 一样带一枚身份令牌：同一份处理器的副本相等，重新给的回调永远不等。
class JEWEL_API RowActivateHandler {
public:
    /// @brief 构造空处理器。
    RowActivateHandler() noexcept = default;

    /// @brief 用回调构造。
    /// @tparam Fn `void(std::size_t)` 形式的可调用对象。
    /// @param[in] handler 回调。
    template <class Fn,
              class = std::enable_if_t<std::is_invocable_v<Fn&, std::size_t> &&
                                       !std::is_same_v<std::decay_t<Fn>, RowActivateHandler>>>
    RowActivateHandler(Fn handler) // NOLINT(google-explicit-constructor)
        : handler_(std::move(handler)), token_(std::make_shared<const int>(0)) {}

    /// @brief 是否设置了回调。
    /// @return 设置了回调时为 `true`。
    explicit operator bool() const noexcept { return handler_ != nullptr; }

    /// @brief 唤起回调。
    /// @param[in] index 行下标。
    void operator()(std::size_t index) const {
        if (handler_ != nullptr) {
            handler_(index);
        }
    }

    /// @brief 比较身份：同一份处理器的副本相等。
    friend bool operator==(const RowActivateHandler& lhs, const RowActivateHandler& rhs) noexcept {
        return lhs.token_ == rhs.token_;
    }
    friend bool operator!=(const RowActivateHandler& lhs, const RowActivateHandler& rhs) noexcept {
        return !(lhs == rhs);
    }

private:
    std::function<void(std::size_t)> handler_;
    // 身份令牌：只有复制会共享它，重新构造的处理器一定不同。
    std::shared_ptr<const int> token_;
};

/// @brief 列表控件（设计 05 §7.1.10）。
///
/// `List` 就是 `Repeat` 加上"选择"：行怎么摆、虚拟化与否全归 `Repeat` 的 `itemsLayout`，
/// `List` 只多三件事——
///
/// - **选中**：`selectionMode` + `selectedIndices`，由控件自己保存并由它写进各行；
/// - **行激活**：点一行（或空格/回车）选中它，并通过 `onActivated(index)` 通知页面。
///   页面因此不必给每一行挂自己的点击回调：**行的激活归列表**；
/// - **方向键漫游**：`↑`/`↓`/`Home`/`End` 在行之间移交键盘焦点。
///
/// 与 `Repeat` 一样，行由 `ItemsSource` 生产；想摆静态的几行用 `rowsSource({...})`。
/// 行元素可以是 `ListItem`（或它的子类），也可以是任意其它元素：非 `ListItem` 的行会被
/// 包进一个使用整行自定义正文的 `ListItem` 里，因此同样参与选中、激活、键盘漫游与
/// 分隔线。工厂可以为不同条目返回不同控件与不同高度，配合
/// `source(items, factory)` 的模板重载使用。
///
/// @par 行上注入了什么
/// `List` 给每一行注入两样东西：`ListItem::SelectedProperty`（当前是否选中）与一条激活命令。
/// 页面在工厂里照常写行长什么样，但不要再给行挂 `onClick`——同一个 `std::function` 会被
/// 这里的激活命令替换掉。要在"被点"时做事，用 `onActivated()`。
///
/// @par 分隔线
/// `List` 让除最后一行之外的每一行画一条下边线（`ListItem::ShowDividerProperty`）。线画在行
/// 内部，因此**任何布局**（堆叠、折行、虚拟化）都不用为它预留高度。
///
/// @par 虚拟化
/// 完全继承 `Repeat`：设了 `itemExtent` 又挂在可滚动视口里就只实例化可视范围，选中态与
/// 分隔线对新滚进来的行同样成立；不设 `itemExtent` 时可用 `estimatedItemExtent` 启用
/// 变高虚拟化，包装后的任意行按实测高度排列。
///
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API List : public Repeat {
public:
    /// @brief 行激活回调。
    using ActivateHandler = RowActivateHandler;

    /// @brief 构造空列表。
    List() noexcept = default;

    /// @brief 在指定调度器上构造空列表。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit List(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `List` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<List>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(List)

    /// @brief 设置选择模式。
    /// @param value 模式；默认 `Single`。
    /// @return 自身引用，便于链式调用。
    List& selectionMode(SelectionMode value);

    /// @brief 当前选择模式。
    /// @return 模式。
    SelectionMode selectionMode() const noexcept { return selectionMode_; }

    /// @brief 设置选中的行下标（单选语义）。
    ///
    /// `-1` 表示不选；多选模式下写入单个下标会替换原来的集合。
    /// @param value 行下标。
    /// @return 自身引用，便于链式调用。
    List& selectedIndex(int value);

    /// @brief 当前选中的行下标（单选语义）。
    /// @return 恰好选中一行时返回它，否则返回 `-1`。
    int selectedIndex() const noexcept {
        return selectedIndices_.size() == 1 ? static_cast<int>(selectedIndices_.front()) : -1;
    }

    /// @brief 设置选中的行下标集合。
    /// @param value 下标集合；重复项会被忽略。
    /// @return 自身引用，便于链式调用。
    List& selectedIndices(std::vector<std::size_t> value);

    /// @brief 当前选中的行下标集合。
    /// @return 下标集合，升序。
    const std::vector<std::size_t>& selectedIndices() const noexcept { return selectedIndices_; }

    /// @brief 某一行是否选中。
    /// @param index 行下标。
    /// @return 选中时为 `true`。
    bool isSelected(std::size_t index) const;

    /// @brief 设置行激活回调。
    ///
    /// 选中之后调用，因此处理器看到的已经是新的选中状态。
    /// @param handler 激活处理器；传空处理器清除。
    /// @return 自身引用，便于链式调用。
    List& onActivated(ActivateHandler handler);

    /// @brief 当前行激活回调。
    /// @return 处理器。
    ActivateHandler activatedValue() const noexcept { return activated_; }

    /// @brief 选中并激活一行。
    ///
    /// 指针点击与键盘（空格/回车）最终都走到这里，行为因此只有一份。
    /// @param index 行下标。
    void activate(std::size_t index);

    /// @brief 链式设置行数据源（写在 `List` 上，返回类型因此是 `List&`）。
    /// @param value 数据源。
    /// @return 自身引用，便于链式调用。
    List& source(ItemsSource value);

    /// @brief 从可观察集合同步设置数据源，并用工厂函数为每项生成行元素。
    ///
    /// 工厂可返回任意 `Element`（不同条目甚至可以是不同类型/不同高度）；`List` 会为
    /// 非 `ListItem` 的行套上整行自定义正文的列表项外壳，使它们照常选中、激活与漫游。
    /// @tparam T 元素类型。
    /// @tparam Factory 行构建函数：`Element(const T&, std::size_t)`。
    /// @param[in] items 数据集合；必须比列表活得久。
    /// @param[in] factory 行构建函数。
    /// @return 自身引用，便于链式调用。
    template <class T, class Factory>
    List& source(ObservableCollection<T>& items, Factory factory) {
        Repeat::source(itemsSource(items, std::move(factory)));
        return *this;
    }

    /// @brief 链式设置项布局（写在 `List` 上，返回类型因此是 `List&`）。
    /// @param value 布局。
    /// @return 自身引用，便于链式调用。
    List& itemsLayout(ItemsLayout value);

    /// @brief 链式设置堆叠方向（写在 `List` 上，返回类型因此是 `List&`）。
    /// @param value 方向。
    /// @return 自身引用，便于链式调用。
    List& axis(StackAxis value);

    /// @brief 链式设置行间距（写在 `List` 上，返回类型因此是 `List&`）。
    /// @param value 间距，DIP。
    /// @return 自身引用，便于链式调用。
    List& spacing(float value);

    /// @brief 链式设置行距（写在 `List` 上，返回类型因此是 `List&`）。
    /// @param value 行距，DIP；`0` 表示未知。
    /// @return 自身引用，便于链式调用。
    List& itemExtent(float value);

    /// @brief 链式设置变高虚拟化的估计行高（写在 `List` 上，返回类型因此是 `List&`）。
    /// @param value 估计高度，DIP；`<= 0` 表示未设置。
    /// @return 自身引用，便于链式调用。
    List& estimatedItemExtent(float value);

    /// @brief 链式设置窗口外多建几行（写在 `List` 上，返回类型因此是 `List&`）。
    /// @param value 行数。
    /// @return 自身引用，便于链式调用。
    List& overscan(std::size_t value);

    // 上面六个是把基类设置函数"收窄"成返回 `List&`（否则 `List().source(...)` 之后就
    // 只能再写 `Repeat` 的设置）。同名的读取函数因此也转发一遍，免得被遮蔽。
    /// @brief 当前行数据源。
    /// @return 数据源。
    const ItemsSource& source() const noexcept { return Repeat::source(); }
    /// @brief 当前项布局设置。
    /// @return 布局；`Auto` 表示按行距与视口自己选。
    ItemsLayout itemsLayout() const noexcept { return Repeat::itemsLayout(); }
    /// @brief 当前堆叠方向。
    /// @return 方向。
    StackAxis axis() const noexcept { return Repeat::axis(); }
    /// @brief 当前行间距。
    /// @return 间距，DIP。
    float spacing() const noexcept { return Repeat::spacing(); }
    /// @brief 当前行距。
    /// @return 行距，DIP；`0` 表示未知。
    float itemExtent() const noexcept { return Repeat::itemExtent(); }
    /// @brief 当前变高虚拟化的估计行高。
    /// @return 高度，DIP；`0` 表示未设置。
    float estimatedItemExtent() const noexcept { return Repeat::estimatedItemExtent(); }
    /// @brief 当前窗口外的缓存行数。
    /// @return 行数。
    std::size_t overscan() const noexcept { return Repeat::overscan(); }

private:
    SelectionMode selectionModeValue() const noexcept { return selectionMode_; }
    std::vector<std::size_t> selectedValue() const { return selectedIndices_; }
    int selectedIndexValue() const noexcept { return selectedIndex(); }
    void writeSelectionMode(SelectionMode value);
    void writeSelectedIndex(int value);
    void writeSelectedIndices(std::vector<std::size_t> value);
    void writeActivated(ActivateHandler value);

public:
    /// @brief 属性标识：选择模式。
    static inline const PropertyDescriptor<SelectionMode> SelectionModeProperty =
        detail::makeProperty<SelectionMode, List, &List::writeSelectionMode,
                             &List::selectionModeValue>("List.SelectionMode",
                                                        Invalidation::Paint);

    /// @brief 属性标识：单选语义的选中行下标。
    static inline const PropertyDescriptor<int> SelectedIndexProperty =
        detail::makeProperty<int, List, &List::writeSelectedIndex, &List::selectedIndexValue>(
            "List.SelectedIndex", Invalidation::Paint);

    /// @brief 属性标识：选中的行下标集合。
    static inline const PropertyDescriptor<std::vector<std::size_t>> SelectedIndicesProperty =
        detail::makeProperty<std::vector<std::size_t>, List, &List::writeSelectedIndices,
                             &List::selectedValue>("List.SelectedIndices", Invalidation::Paint);

    /// @brief 属性标识：行激活回调。
    static inline const PropertyDescriptor<ActivateHandler> ActivatedProperty =
        detail::makeProperty<ActivateHandler, List, &List::writeActivated, &List::activatedValue>(
            "List.Activated", Invalidation::Paint);

protected:
    /// @brief 把选中态、分隔线与激活命令写进行元素。
    ///
    /// 非 `ListItem` 行先包进一个 `body()` 为原行的 `ListItem`（保留原键）。
    /// @param[in] row 数据源产出的行元素。
    /// @param[in] index 行在数据里的下标。
    /// @return 装饰后的行元素。
    Element decorateRow(Element row, std::size_t index) override;

    /// @brief 方向键漫游：焦点在列表里时才把焦点交给上/下一行。
    /// @param[in,out] args 键盘事件参数。
    void onKeyEvent(KeyEventArgs& args) override;

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    SelectionMode selectionMode_ = SelectionMode::Single;
    std::vector<std::size_t> selectedIndices_;
    ActivateHandler activated_;
};

} // namespace jewel
