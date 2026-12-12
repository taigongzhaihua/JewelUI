#pragma once

/// @file
/// @brief 虚拟化列表 `VirtualList` 与它的按窗口取数的数据源 `VirtualItems`。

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
#include <jewel/ui/element.hpp>
#include <jewel/ui/property_key.hpp>

#include <cstddef>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace jewel {

/// @brief 虚拟化列表的数据源：按**窗口**取数，而不是一次给全部。
///
/// 与 `ItemsSource` 的区别只有一处，但这一处决定了两者的用途：`ItemsSource` 回答
/// "把全部行给我"（一次性摊开，适合几十行）；`VirtualItems` 回答"第 first 到 last-1 行
/// 给我"（按需取，适合几万行——一次摊开就等于没有虚拟化）。
///
/// 值语义——内部只共享函数对象与一枚身份令牌，因此可以随元素一起复制；真正的数据仍归
/// `ObservableCollection` 所有：`virtualItems()` 捕获的是它的**引用**，集合因此必须活得
/// 比列表久（通常它是页面 state 的成员）。
///
/// 相等比较的是**身份**而不是内容，与 `ItemsSource` 同理：同一份数据源的副本相等，
/// 重新 `virtualItems()` 出来的是另一份，协调器据此区分"声明没变"与"重新声明了数据源"。
class JEWEL_API VirtualItems {
public:
    /// @brief 回答当前有多少条目。
    using CountProvider = std::function<std::size_t()>;

    /// @brief 产出一段窗口内的行：`[first, last)`。
    ///
    /// 一次调用只取一次数据快照，因此批量取数不会变成 O(n²)。
    using RowBuilder = std::function<std::vector<Element>(std::size_t first, std::size_t last)>;

    /// @brief 订阅结构变更，并把回调转成自己的通知。
    using Observer = std::function<Subscription(std::function<void()> onChange)>;

    /// @brief 构造空数据源：列表什么都不画。
    VirtualItems() noexcept = default;

    /// @brief 用计数、取窗口与订阅入口构造数据源。
    /// @param[in] count 回答条目总数。
    /// @param[in] rows 产出 `[first, last)` 的行。
    /// @param[in] observe 订阅结构变更。
    VirtualItems(CountProvider count, RowBuilder rows, Observer observe);

    /// @brief 当前条目总数。
    /// @return 条目数；没有数据源时为 0。
    std::size_t count() const;

    /// @brief 产出一段窗口内的行。
    /// @param[in] first 起始下标，含。
    /// @param[in] last 结束下标，不含。
    /// @return 行元素；越界的部分被截掉，没有数据源时为空。
    std::vector<Element> buildRows(std::size_t first, std::size_t last) const;

    /// @brief 订阅结构变更。
    /// @param[in] onChange 变更处理函数，列表拿来请求重建。
    /// @return 订阅句柄；没有数据源时为空句柄。
    Subscription observe(std::function<void()> onChange) const;

    /// @brief 是否可用。
    /// @return 有数据源时为 `true`。
    explicit operator bool() const noexcept { return rows_ != nullptr; }

    /// @brief 比较身份：同一份数据源的副本相等。
    friend bool operator==(const VirtualItems& lhs, const VirtualItems& rhs) noexcept {
        return lhs.token_ == rhs.token_;
    }

private:
    CountProvider count_;
    RowBuilder rows_;
    Observer observe_;
    // 身份令牌：只有复制会共享它，重新构造的数据源一定不同。
    std::shared_ptr<const int> token_;
};

/// @brief 从一个可观察集合构造虚拟化数据源。
///
/// `factory` 拿到元素副本与下标，返回这一行的元素。列表每次挪动可见窗口都会重新调用它，
/// 但只对窗口内的下标调用——这正是虚拟化的代价所在：行元素是"按需生产"的，页面不要
/// 在工厂里做重活。
/// @tparam T 元素类型。
/// @tparam Factory 行构建函数：`Element(const T&, std::size_t)`。
/// @param[in] items 数据集合；必须比列表活得久。
/// @param[in] factory 行构建函数。
/// @return 数据源。
/// @par 线程安全
/// 仅限 UI 线程。
template <class T, class Factory>
VirtualItems virtualItems(ObservableCollection<T>& items, Factory factory) {
    return VirtualItems{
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

/// @brief 虚拟化列表（设计 05 §5.4 / §7.1.11）。
///
/// 只实例化**可见窗口**内的行：把窗口算出来、从数据源取那一段、把它们绝对定位到一个
/// 足够高的画布上，画布的高度是全量高度——因此滚动条的长度、滚动的范围、scrollTo 的
/// 语义都与"全部行都建了"完全一致，区别只在内存与测量量。
///
/// @par 行高是固定的
/// 窗口要靠算术算出来，因此每行占的高度必须**事先知道**（`itemExtent`）。行自己量出来的
/// 高度比 `itemExtent` 大就会与下一行重叠：`itemExtent` 是"行距"，不是"行高上限的提示"。
/// 变高行（换行的辅助文本、图片缩略图）需要"估高 + 实测缓存"，那是下一步的事。
///
/// @par 什么时候重算窗口
/// 三件事会让窗口变：数据源的结构变更、`itemExtent`/`overscan` 的写入、以及宿主视口的
/// 可见窗口变化（正文容器在偏移或视口尺寸变化时回调 `onViewportChanged()`）。前两者走
/// 属性失效，第三者走重建请求——两者都在**下一次出帧前**生效，因此滚动与窗口里的行
/// 在同一帧更新，看不到空白带。
///
/// @par 行的复用
/// 窗口挪动时行元素带 `withKey()` 就按 key 复用：滚出去的行控件被卸下，滚进来的新建，
/// 中间重叠的那些**原样保留**（连同悬停、动画、选中态）。
///
/// @par 不做的事
/// 变高行、粘性分组头、以及"焦点走到窗口外时自动滚动"（`List` 的方向键漫游只在已实例化
/// 的行之间走）都不在这一版里。
///
/// @par 生命周期
/// 数据源捕获集合的引用，集合必须活得比列表久；行元素按需生产，不进快照。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API VirtualList : public Component {
public:
    /// @brief 构造空的虚拟化列表：没有数据源，什么都不画。
    VirtualList() noexcept = default;

    /// @brief 在指定调度器上构造空的虚拟化列表。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit VirtualList(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `VirtualList` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<VirtualList>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(VirtualList)

    /// @brief 设置数据源。
    /// @param value 数据源；空表示不画任何行。
    /// @return 自身引用，便于链式调用。
    VirtualList& source(VirtualItems value);

    /// @brief 当前数据源。
    /// @return 数据源。
    const VirtualItems& source() const noexcept { return source_; }

    /// @brief 设置每行占的高度（行距）。
    /// @param value 高度，单位 DIP；`<= 0` 按 0 处理，此时一行都不实例化。
    /// @return 自身引用，便于链式调用。
    VirtualList& itemExtent(float value);

    /// @brief 当前行距。
    /// @return 高度，单位 DIP。
    float itemExtent() const noexcept { return itemExtent_; }

    /// @brief 设置可见窗口上下各多实例化几行。
    ///
    /// 缓存行是"滚得快也不露白"的保险：一帧里滚动量超过缓存，就会出现空白带。
    /// @param value 行数；0 表示不留缓存。
    /// @return 自身引用，便于链式调用。
    VirtualList& overscan(std::size_t value);

    /// @brief 当前缓存行数。
    /// @return 行数。
    std::size_t overscan() const noexcept { return overscan_; }

    /// @brief 当前实例化窗口的起始下标（含）。
    /// @return 下标；没有数据源时为 0。
    std::size_t realizedFirst() const noexcept { return window_.first; }

    /// @brief 当前实例化窗口的结束下标（不含）。
    /// @return 下标；没有数据源时为 0。
    std::size_t realizedLast() const noexcept { return window_.last; }

    /// @brief 当前实例化的行数。
    /// @return 行数。
    std::size_t realizedCount() const noexcept { return window_.last - window_.first; }

private:
    float itemExtentValue() const noexcept { return itemExtent_; }
    std::size_t overscanValue() const noexcept { return overscan_; }
    VirtualItems sourceValue() const { return source_; }
    void writeSource(VirtualItems value);
    void writeItemExtent(float value);
    void writeOverscan(std::size_t value);

public:
    /// @brief 属性标识：数据源。
    ///
    /// 写入会重新订阅并重算窗口；比较的是身份，因此同一份数据源的副本不重建。
    static inline const PropertyKey<VirtualItems> SourceKey =
        detail::makeProperty<VirtualItems, VirtualList, &VirtualList::writeSource,
                             &VirtualList::sourceValue>("VirtualList.Source",
                                                        Invalidation::Measure);

    /// @brief 属性标识：行距。
    static inline const PropertyKey<float> ItemExtentKey =
        detail::makeProperty<float, VirtualList, &VirtualList::writeItemExtent,
                             &VirtualList::itemExtentValue>("VirtualList.ItemExtent",
                                                            Invalidation::Measure);

    /// @brief 属性标识：缓存行数。
    static inline const PropertyKey<std::size_t> OverscanKey =
        detail::makeProperty<std::size_t, VirtualList, &VirtualList::writeOverscan,
                             &VirtualList::overscanValue>("VirtualList.Overscan",
                                                          Invalidation::Measure);

protected:
    /// @brief 产出这一帧的子元素：一个按全量高度撑开的画布，里面只放窗口内的行。
    /// @return 画布元素。
    Element build() override;

    /// @brief 可见窗口变了：窗口真的变了才请求重建。
    void onViewportChanged() override;

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    // 实例化窗口 `[first, last)` 与行的宽度。
    struct Window {
        std::size_t first = 0;
        std::size_t last = 0;
        // 行要撑满的宽度（视口宽度）；0 表示还不知道，此时行按自己的内容宽度排。
        float crossExtent = 0.0f;
    };
    // 宿主视口的可见窗口；`known == false` 表示还没挂进可滚动视口。
    struct ViewportInfo {
        bool known = false;
        float offset = 0.0f;
        float height = 0.0f;
        float width = 0.0f;
    };
    // 按当前宿主视口算出的实例化窗口。
    Window computeWindow() const;
    // 找到宿主视口的可见窗口（祖先里的正文容器）。
    ViewportInfo viewportInfo() const;

    VirtualItems source_;
    float itemExtent_ = 0.0f;
    std::size_t overscan_ = 2;
    // 上一次构建实际实例化的窗口与当时的条目总数；视口通知据此判断"要不要重建"。
    Window window_;
    std::size_t total_ = 0;
    // 数据源的结构变更订阅；换源时先释放旧的，免得两路通知同时重建。
    Subscription change_;
};

} // namespace jewel
