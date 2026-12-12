#pragma once

/// @file
/// @brief 重复器 `Repeat` 与它的数据源 `ItemsSource`：把一列数据摊成一列子元素。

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
#include <jewel/ui/property_key.hpp>

#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

namespace jewel {

/// @brief 重复器的数据源：一次产出一整批行元素，并给出结构变更的订阅。
///
/// 值语义——内部只共享两个函数对象与一枚身份令牌，因此可以随元素一起复制；真正的数据
/// 仍归 `ObservableCollection` 所有：`itemsSource()` 捕获的是它的**引用**，集合因此必须
/// 活得比重复器久（通常它是页面 state 的成员）。
///
/// 相等比较的是**身份**而不是内容：同一份数据源的副本相等，重新 `itemsSource()` 出来的
/// 是另一份。协调器据此区分"声明没变"（不重建行）与"重新声明了数据源"（重建行），
/// 函数对象本身没有可比较的内容，这也是唯一有意义的定义。
class JEWEL_API ItemsSource {
public:
    /// @brief 产出一整批行。
    using RowBuilder = std::function<std::vector<Element>()>;

    /// @brief 订阅结构变更，并把回调转成自己的行号无关的通知。
    using Observer = std::function<Subscription(std::function<void()> onChange)>;

    /// @brief 构造空数据源：重复器什么都不画。
    ItemsSource() noexcept = default;

    /// @brief 用行构建函数与订阅入口构造数据源。
    /// @param[in] rows 产出一整批行的函数。
    /// @param[in] observe 订阅结构变更的函数。
    ItemsSource(RowBuilder rows, Observer observe);

    /// @brief 产出当前的全部行。
    /// @return 行元素；没有数据源时为空。
    std::vector<Element> buildRows() const;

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
    RowBuilder rows_;
    Observer observe_;
    // 身份令牌：只有复制会共享它，重新构造的数据源一定不同。
    std::shared_ptr<const int> token_;
};

/// @brief 从一个可观察集合构造数据源。
///
/// `factory` 拿到元素副本与下标，返回这一行的元素；集合的每次结构变更（增、删、改、
/// 移动、清空）都会让重复器重建行，而行元素带 `withKey()` 时协调器按 key 复用控件，
/// 因此插入与重排不会把整列控件重建一遍。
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
        [&items, factory = std::move(factory)]() -> std::vector<Element> {
            const std::vector<T> snapshot = items.snapshot();
            std::vector<Element> rows;
            rows.reserve(snapshot.size());
            for (std::size_t index = 0; index < snapshot.size(); ++index) {
                rows.push_back(factory(snapshot[index], index));
            }
            return rows;
        },
        [&items](std::function<void()> onChange) {
            return items.subscribe(
                [handler = std::move(onChange)](const CollectionChange&) { handler(); });
        }};
}

/// @brief 把一列数据摊成一列子元素（设计 05 §7.1.8）。
///
/// `Repeat` 是一个组件：`build()` 返回一个 `Column`（或 `Row`）包着当前的全部行，
/// 因此它既参与布局，也能被当成普通元素摆进页面。数据源变了（`ObservableCollection`
/// 的结构变更）只请求自己重建，页面其余部分一动不动——这正是声明式列表想要的粒度。
///
/// @par 行的身份
/// 行元素带 `withKey()` 时按 key 复用：插入、删除、重排都不会重建没变的行。不带 key
/// 时按位置匹配，内容由属性写回，所以"同样数量的行换了内容"也是对的。
/// @par 生命周期
/// 数据源捕获的是集合的引用，集合必须活得比重复器久。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Repeat : public Component {
public:
    /// @brief 构造空的纵向重复器：没有数据源，什么都不画。
    Repeat() noexcept = default;

    /// @brief 在指定调度器上构造空的纵向重复器。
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

    /// @brief 当前数据源。
    /// @return 数据源。
    const ItemsSource& source() const noexcept { return source_; }

    /// @brief 设置行的排列方向。
    /// @param value `Vertical`（默认）逐行向下，`Horizontal` 逐行向右。
    /// @return 自身引用，便于链式调用。
    Repeat& axis(StackAxis value);

    /// @brief 当前排列方向。
    /// @return 排列方向。
    StackAxis axis() const noexcept { return axis_; }

    /// @brief 设置行间距。
    /// @param value 间距，单位 DIP；负值按 0 处理。
    /// @return 自身引用，便于链式调用。
    Repeat& spacing(float value);

    /// @brief 当前行间距。
    /// @return 间距，单位 DIP。
    float spacing() const noexcept { return spacing_; }

private:
    ItemsSource sourceValue() const { return source_; }
    void writeSource(ItemsSource value);
    StackAxis axisValue() const noexcept { return axis_; }
    void writeAxis(StackAxis value);
    float spacingValue() const noexcept { return spacing_; }
    void writeSpacing(float value);

public:
    /// @brief 属性标识：数据源。
    ///
    /// 写入会重新订阅并重建行；比较的是身份，因此写入同一份数据源的副本不重建，
    /// 重新 `itemsSource()` 出来的一定重建。
    static inline const PropertyKey<ItemsSource> SourceKey =
        detail::makeProperty<ItemsSource, Repeat, &Repeat::writeSource, &Repeat::sourceValue>(
            "Repeat.Source", Invalidation::Measure);

    /// @brief 属性标识：排列方向。
    static inline const PropertyKey<StackAxis> AxisKey =
        detail::makeProperty<StackAxis, Repeat, &Repeat::writeAxis, &Repeat::axisValue>(
            "Repeat.Axis", Invalidation::Measure);

    /// @brief 属性标识：行间距。
    static inline const PropertyKey<float> SpacingKey =
        detail::makeProperty<float, Repeat, &Repeat::writeSpacing, &Repeat::spacingValue>(
            "Repeat.Spacing", Invalidation::Measure);

protected:
    /// @brief 把当前的全部行包进一个线性面板。
    /// @return 包着行的 `Column` 或 `Row`。
    Element build() override;

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    ItemsSource source_;
    StackAxis axis_ = StackAxis::Vertical;
    float spacing_ = 0.0f;
    // 数据源的结构变更订阅；换源时先释放旧的，免得两路通知同时重建。
    Subscription change_;
};

} // namespace jewel
