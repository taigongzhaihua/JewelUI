#pragma once

/// @file
/// @brief 重复器 `Repeat`：把一列数据摆开，摆在哪种"项布局"里由 `itemsLayout` 决定。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/observable_collection.hpp>
#include <jewel/core/subscription.hpp>
#include <jewel/ui/component.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace jewel {

/// @brief 虚拟化行面板：`Repeat` 的虚拟化布局把行交给它实例化。
class VirtualRowsPanel;

/// @brief 行数据源：回答"有多少条"，并**按窗口**产出 `[first, last)` 的行。
///
/// 按窗口取数是刻意的：全量布局只会问一次 `[0, count)`，虚拟化布局每挪一次可见窗口就
/// 问一小段。同一个接口因此既能喂"一次摊开"的重复器，也能喂"只建可视范围"的重复器——
/// **换布局不必换数据源**（设计 05 §5.4、§7.1.8）。
///
/// 值语义——内部只共享函数对象与一枚身份令牌，因此可以随元素一起复制；真正的数据仍归
/// `ObservableCollection` 所有：`itemsSource()` 捕获的是它的**引用**，集合必须活得比重复器
/// 久（通常它是页面 state 的成员）。
///
/// 相等比较的是**身份**而不是内容：同一份数据源的副本相等，重新 `itemsSource()` 出来的
/// 是另一份。协调器据此区分"声明没变"（不重建行）与"重新声明了数据源"（重建行）。
class JEWEL_API ItemsSource {
public:
    /// @brief 回答当前有多少条目。
    using CountProvider = std::function<std::size_t()>;

    /// @brief 产出一段窗口内的行：`[first, last)`。
    using RowBuilder = std::function<std::vector<Element>(std::size_t first, std::size_t last)>;

    /// @brief 订阅结构变更，并把回调转成自己的通知。
    using Observer = std::function<Subscription(std::function<void()> onChange)>;

    /// @brief 构造空数据源：重复器什么都不画。
    ItemsSource() noexcept = default;

    /// @brief 用计数、取窗口与订阅入口构造数据源。
    /// @param[in] count 回答条目总数。
    /// @param[in] rows 产出 `[first, last)` 的行。
    /// @param[in] observe 订阅结构变更。
    ItemsSource(CountProvider count, RowBuilder rows, Observer observe);

    /// @brief 当前条目总数。
    /// @return 条目数；没有数据源时为 0。
    std::size_t count() const;

    /// @brief 产出一段窗口内的行。
    /// @param[in] first 起始下标，含。
    /// @param[in] last 结束下标，不含。
    /// @return 行元素；越界的部分被截掉，没有数据源时为空。
    std::vector<Element> buildRows(std::size_t first, std::size_t last) const;

    /// @brief 订阅结构变更。
    /// @param[in] onChange 变更处理函数，重复器拿来请求重建。
    /// @return 订阅句柄；没有数据源时为空句柄。
    Subscription observe(std::function<void()> onChange) const;

    /// @brief 是否可用。
    /// @return 有数据源时为 `true`。
    explicit operator bool() const noexcept { return rows_ != nullptr; }

    /// @brief 比较身份：同一份数据源的副本相等。
    friend bool operator==(const ItemsSource& lhs, const ItemsSource& rhs) noexcept {
        return lhs.token_ == rhs.token_;
    }

private:
    CountProvider count_;
    RowBuilder rows_;
    Observer observe_;
    // 身份令牌：只有复制会共享它，重新构造的数据源一定不同。
    std::shared_ptr<const int> token_;
};

/// @brief 从一个可观察集合构造数据源。
///
/// `factory` 拿到元素副本与下标，返回这一行的元素。集合每次结构变更都会让重复器重建，
/// 而行元素带 `properties::Key << key` 时协调器按 key 复用控件，因此插入、删除与重排都不会把整列
/// 控件重建一遍。
/// @tparam T 元素类型。
/// @tparam Factory 行构建函数：`Element(const T&, std::size_t)`。
/// @param[in] items 数据集合；必须比重复器活得久。
/// @param[in] factory 行构建函数。
/// @return 数据源。
/// @par 线程安全
/// 仅限 UI 线程；集合本身可在任意线程被读取。
template <class T, class Factory>
ItemsSource itemsSource(ObservableCollection<T>& items, Factory factory) {
    return ItemsSource{
        [&items]() { return items.size(); },
        [&items, factory = std::move(factory)](std::size_t first,
                                               std::size_t last) -> std::vector<Element> {
            const std::vector<T> snapshot = items.snapshot();
            // 集合可能在两次询问之间变小：以快照为准，越界的部分直接截掉。
            const std::size_t end = (std::min)(last, snapshot.size());
            std::vector<Element> rows;
            if (first >= end) {
                return rows;
            }
            rows.reserve(end - first);
            for (std::size_t index = first; index < end; ++index) {
                rows.push_back(factory(snapshot[index], index));
            }
            return rows;
        },
        [&items](std::function<void()> onChange) {
            return items.subscribe(
                [handler = std::move(onChange)](const CollectionChange&) { handler(); });
        }};
}

/// @brief 用已有的一批行元素构造数据源（静态列表）。
///
/// 行被整体复制进数据源，之后没有结构变更通知；适合"页面里手写的几行"。
/// @param[in] rows 行元素。
/// @return 数据源。
inline ItemsSource rowsSource(std::vector<Element> rows) {
    auto stored = std::make_shared<const std::vector<Element>>(std::move(rows));
    return ItemsSource{
        [stored]() { return stored->size(); },
        [stored](std::size_t first, std::size_t last) -> std::vector<Element> {
            const std::size_t end = (std::min)(last, stored->size());
            if (first >= end) {
                return {};
            }
            return std::vector<Element>(stored->begin() + static_cast<std::ptrdiff_t>(first),
                                        stored->begin() + static_cast<std::ptrdiff_t>(end));
        },
        {}};
}

/// @brief 项布局：行摆在哪种容器里。
///
/// 这与 WPF 的 `ItemsPanel` 是同一个位置——**虚拟化是布局的性质，不是控件的性质**。
/// 区别只在于我们的协调器在布局之前就把元素变成控件，面板无法在布局期间按需生成第 i 项，
/// 因此"虚拟化布局"是构建期算窗口的策略，而不是一个能在布局里自己动手的面板类。
enum class ItemsLayout : std::uint8_t {
    /// @brief 有行距（`itemExtent`）且挂在可滚动视口里就虚拟化，否则退化成纵向堆叠。
    Auto,
    /// @brief 纵向（或横向）线性堆叠：全部行都实例化。
    Stack,
    /// @brief 折行排列：全部行都实例化，因此不可能虚拟化。
    Wrap,
    /// @brief 只实例化可见窗口内的行；必须挂在可滚动视口里。
    ///
    /// 设了 `itemExtent`（现性固定行高）时窗口按算术算；没设时行高按实测值缓存，
    /// 未知行先用 `estimatedItemExtent`（未设则 56 DIP）估计。
    Virtual,
};

/// @brief 重复器（设计 05 §5.4 / §7.1.8）。
///
/// 只负责"把行摆开"：没有选中、没有行激活、没有分隔线，那些是 `List` 的事。行怎么摆由
/// `itemsLayout` 决定，默认 `Auto`——**设了 `itemExtent` 又挂在可滚动视口里就自动虚拟化**，
/// 否则退化成堆叠。换成 `Wrap` 这类不虚拟化的布局时，行自然全部实例化。
///
/// @par 数据源是属性
/// `Element` 快照只携带属性，所以数据源必须是 `PropertyDescriptor<ItemsSource>`；比较的是身份，
/// 因此"同一份声明的副本"不会每帧重建行。
///
/// @par 虚拟化布局
/// - 设了 `itemExtent`：固定行高。窗口靠算术算出来，行自己量得更高会与下一行重叠——
///   `itemExtent` 是行距，不是"行高上限的提示"。
/// - 没设 `itemExtent`：变高虚拟化。行按实际测量高度排（支持不等高、不同类型），测过
///   的高度会缓存，未测过的行先用 `estimatedItemExtent`（默认 56 DIP）估计。
///
/// @par 什么时候重算窗口
/// 数据源结构变更、`itemsLayout`/`itemExtent`/`axis`/`spacing`/`overscan` 的写入、以及宿主
/// 视口的可见窗口变化（正文容器回调 `onViewportChanged()`）。三条都在**出帧之前**生效，
/// 因此重建、布局与绘制在同一帧完成。
///
/// @par 生命周期
/// 数据源捕获集合的引用，集合必须活得比重复器久；虚拟化模式下只有窗口内的行会被生产。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Repeat : public Component {
public:
    /// @brief 构造空的重复器：没有数据源，什么都不画。
    Repeat() noexcept = default;

    /// @brief 在指定调度器上构造空的重复器。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Repeat(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Repeat` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Repeat>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Repeat)

    /// @brief 设置数据源。
    /// @param value 数据源；空表示不画任何行。
    /// @return 自身引用，便于链式调用。
    Repeat& source(ItemsSource value);

    /// @brief 从可观察集合同步设置数据源，并用工厂函数为每项生成行元素。
    ///
    /// 这是 `Repeat`/`List` 的 ItemTemplate 入口：工厂可对同一集合里的不同类型返回
    /// 不同控件、任意高度，从而得到异构或不等高的行。
    /// @tparam T 元素类型。
    /// @tparam Factory 行构建函数：`Element(const T&, std::size_t)`。
    /// @param[in] items 数据集合；必须比重复器活得久。
    /// @param[in] factory 行构建函数。
    /// @return 自身引用，便于链式调用。
    template <class T, class Factory>
    Repeat& source(ObservableCollection<T>& items, Factory factory) {
        return source(itemsSource(items, std::move(factory)));
    }

    /// @brief 当前数据源。
    /// @return 数据源。
    const ItemsSource& source() const noexcept { return source_; }

    /// @brief 设置项布局。
    /// @param value 布局；默认 `Auto`。
    /// @return 自身引用，便于链式调用。
    Repeat& itemsLayout(ItemsLayout value);

    /// @brief 当前项布局（声明值，可能是 `Auto`）。
    /// @return 布局。
    ItemsLayout itemsLayout() const noexcept { return itemsLayout_; }

    /// @brief 实际生效的项布局。
    ///
    /// `Auto` 在这里落成 `Stack` 或 `Virtual`：设了行距、又量得到视口时才是 `Virtual`。
    /// @return `Stack`、`Wrap` 或 `Virtual`。
    ItemsLayout resolvedLayout() const;

    /// @brief 设置堆叠方向（只对 `Stack` 生效）。
    /// @param value `Vertical`（默认）或 `Horizontal`。
    /// @return 自身引用，便于链式调用。
    Repeat& axis(StackAxis value);

    /// @brief 当前堆叠方向。
    /// @return 方向。
    StackAxis axis() const noexcept { return axis_; }

    /// @brief 设置行间距（只对 `Stack` 生效）。
    /// @param value 间距，单位 DIP；负值按 0 处理。
    /// @return 自身引用，便于链式调用。
    Repeat& spacing(float value);

    /// @brief 当前行间距。
    /// @return 间距，单位 DIP。
    float spacing() const noexcept { return spacing_; }

    /// @brief 设置每行占的高度（行距）。
    ///
    /// `> 0` 且挂在可滚动视口里时，`Auto` 会选虚拟化布局。
    /// @param value 高度，单位 DIP；`<= 0` 按 0 处理。
    /// @return 自身引用，便于链式调用。
    Repeat& itemExtent(float value);

    /// @brief 当前行距。
    /// @return 高度，单位 DIP；`0` 表示固定行距未知。
    float itemExtent() const noexcept { return itemExtent_; }

    /// @brief 设置变高虚拟化的估计行高。
    ///
    /// 只在没有 `itemExtent` 的虚拟化布局里使用：还没实测过的行按这个高度估计滚动范围
    /// 与可见窗口，实测后换成真实高度。`Auto` 布局下设置它（大于 0）也会在挂进可滚动
    /// 视口时选择虚拟化。
    /// @param value 估计高度，单位 DIP；`<= 0` 表示不启用变高虚拟化（`Auto` 退回堆叠，
    /// 显式 `Virtual` 仍使用默认 56 DIP 估计）。
    /// @return 自身引用，便于链式调用。
    Repeat& estimatedItemExtent(float value);

    /// @brief 当前估计行高。
    /// @return 高度，单位 DIP；`0` 表示未设置。
    float estimatedItemExtent() const noexcept { return estimatedItemExtent_; }

    /// @brief 设置可见窗口上下各多实例化几行（只对虚拟化布局生效）。
    /// @param value 行数；0 表示不留缓存。
    /// @return 自身引用，便于链式调用。
    Repeat& overscan(std::size_t value);

    /// @brief 当前缓存行数。
    /// @return 行数。
    std::size_t overscan() const noexcept { return overscan_; }

    /// @brief 当前实例化窗口的起始下标（含）。
    /// @return 下标；不是虚拟化布局时为 0。
    std::size_t realizedFirst() const noexcept;

    /// @brief 当前实例化窗口的结束下标（不含）。
    /// @return 下标；不是虚拟化布局时为条目总数。
    std::size_t realizedLast() const noexcept;

    /// @brief 当前实例化的行数。
    /// @return 行数。
    std::size_t realizedCount() const noexcept;

    /// @brief 生产并装饰 `[first, last)` 的行元素。
    ///
    /// 虚拟化面板在测量时按窗口向本控件要行；`decorateRow()` 因此只在这里被调用一次，
    /// `List` 的选中态与激活命令也就跟着行下标走。
    /// @param[in] first 起始下标，含。
    /// @param[in] last 结束下标，不含。
    /// @return 行元素，可能比窗口短（数据源已经变小）。
    std::vector<Element> buildDecoratedRows(std::size_t first, std::size_t last);

private:
    float itemExtentValue() const noexcept { return itemExtent_; }
    float estimatedItemExtentValue() const noexcept { return estimatedItemExtent_; }
    std::uint64_t generationValue() const noexcept { return realizeGeneration_; }
    void writeGeneration(std::uint64_t value);
    std::size_t overscanValue() const noexcept { return overscan_; }
    StackAxis axisValue() const noexcept { return axis_; }
    float spacingValue() const noexcept { return spacing_; }
    ItemsLayout layoutValue() const noexcept { return itemsLayout_; }
    ItemsSource sourceValue() const { return source_; }
    void writeSource(ItemsSource value);
    void writeItemsLayout(ItemsLayout value);
    void writeAxis(StackAxis value);
    void writeSpacing(float value);
    void writeItemExtent(float value);
    void writeEstimatedItemExtent(float value);
    void writeOverscan(std::size_t value);

public:
    /// @brief 属性标识：数据源。
    static inline const PropertyDescriptor<ItemsSource> SourceProperty =
        detail::makeProperty<ItemsSource, Repeat, &Repeat::writeSource, &Repeat::sourceValue>(
            "Repeat.Source", Invalidation::Measure);

    /// @brief 属性标识：项布局。
    static inline const PropertyDescriptor<ItemsLayout> ItemsLayoutProperty =
        detail::makeProperty<ItemsLayout, Repeat, &Repeat::writeItemsLayout,
                             &Repeat::layoutValue>("Repeat.ItemsLayout", Invalidation::Measure);

    /// @brief 属性标识：堆叠方向。
    static inline const PropertyDescriptor<StackAxis> AxisProperty =
        detail::makeProperty<StackAxis, Repeat, &Repeat::writeAxis, &Repeat::axisValue>(
            "Repeat.Axis", Invalidation::Measure);

    /// @brief 属性标识：行间距。
    static inline const PropertyDescriptor<float> SpacingProperty =
        detail::makeProperty<float, Repeat, &Repeat::writeSpacing, &Repeat::spacingValue>(
            "Repeat.Spacing", Invalidation::Measure);

    /// @brief 属性标识：行距。
    static inline const PropertyDescriptor<float> ItemExtentProperty =
        detail::makeProperty<float, Repeat, &Repeat::writeItemExtent, &Repeat::itemExtentValue>(
            "Repeat.ItemExtent", Invalidation::Measure);

    /// @brief 属性标识：变高虚拟化的估计行高。
    static inline const PropertyDescriptor<float> EstimatedItemExtentProperty =
        detail::makeProperty<float, Repeat, &Repeat::writeEstimatedItemExtent,
                             &Repeat::estimatedItemExtentValue>("Repeat.EstimatedItemExtent",
                                                                Invalidation::Measure);

    /// @brief 属性标识：缓存行数。
    static inline const PropertyDescriptor<std::size_t> OverscanProperty =
        detail::makeProperty<std::size_t, Repeat, &Repeat::writeOverscan,
                             &Repeat::overscanValue>("Repeat.Overscan", Invalidation::Measure);

protected:
    /// @brief 产出这一帧的子树：按生效的项布局摆行。
    /// @return 容器元素（`Column`/`Row`/`Wrap`/`Canvas`）。
    Element build() override;

    /// @brief 可见窗口变了：窗口真的变了才请求重建。
    void onViewportChanged() override;

    /// @brief 每产出一行后的一次装饰机会。
    ///
    /// 派生控件（`List`）用它把选中态与激活命令写进行元素——"这一行是什么"归数据源，
    /// "这一行现在什么状态"归控件。
    /// @param[in] row 数据源产出的行元素。
    /// @param[in] index 行在数据里的下标。
    /// @return 装饰后的行元素。
    virtual Element decorateRow(Element row, std::size_t index);

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    // 宿主视口的可见窗口；`known == false` 表示还没挂进可滚动视口。
    struct ViewportInfo {
        bool known = false;
        float offset = 0.0f;
        float height = 0.0f;
        float width = 0.0f;
        // 这个滚动视口自己被放在无界约束里（例如 `Column > ScrollViewer`）：没有可见
        // 窗口可言，不能拿它的尺寸去算实例化窗口。
        bool unbounded = false;
    };
    // 找到宿主视口的可见窗口（祖先里的正文容器）。虚拟化面板也用它算窗口。
    ViewportInfo viewportInfo() const;
    // 视口无界时提醒一次：这个滚动视口被放在无界约束里，虚拟化只能退化成固定窗口。
    void logUnboundedViewport() const;
    // 当前实例化的行面板（非虚拟化布局时为 nullptr）。
    VirtualRowsPanel* panel() const;

    // 虚拟化行面板要读这里的可见窗口。
    friend class VirtualRowsPanel;

    ItemsSource source_;
    ItemsLayout itemsLayout_ = ItemsLayout::Auto;
    StackAxis axis_ = StackAxis::Vertical;
    float spacing_ = 0.0f;
    float itemExtent_ = 0.0f;
    float estimatedItemExtent_ = 0.0f;
    std::size_t overscan_ = 2;
    // 内容代数：数据源每次结构变更加一，行面板据此知道"窗口没变、内容变了"。
    std::uint64_t realizeGeneration_ = 0;
    // 视口无界的警告只说一次，否则每次重建都会刷屏。
    mutable bool warnedUnbounded_ = false;
    // 数据源的结构变更订阅；换源时先释放旧的，免得两路通知同时重建。
    Subscription change_;

public:
    /// @brief 属性标识：内容代数（数据源每次结构变更加一）。
    static inline const PropertyDescriptor<std::uint64_t> GenerationProperty =
        detail::makeProperty<std::uint64_t, Repeat, &Repeat::writeGeneration,
                             &Repeat::generationValue>("Repeat.Generation", Invalidation::Measure);
};

} // namespace jewel
