#pragma once

/// @file
/// @brief 通过属性键采集控件声明值的内部接口。
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/graphics/shape.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <memory>
#include <tuple>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

#include "ui/widget_internal.hpp"

/// @brief 声明式属性快照的内部实现。
namespace jewel::detail {

/// @brief 完整与稀疏快照共用的控件专有属性采集函数。
/// @tparam T 已启用稀疏采集的控件类型。
/// @param[in] widget 提供当前属性值的构建器。
/// @param[out] entries 按控件定义顺序追加的属性表。
template <SparseControl T>
void collectControlValues(const T& widget, std::vector<PropertyEntry>& entries);

/// @brief 切换按钮也需要采集按钮基类的文字与变体。
/// @param[in] widget 按钮构建器。
/// @param[out] entries 接收属性的声明表。
template <>
void collectControlValues(const Button& widget, std::vector<PropertyEntry>& entries);

template <SparseControl T>
PropertyPipe::PropertyPipe(const T& widget) {
    checkDetached(widget);
    // 基类右值引用仍可能指向派生实例，必须保留其虚函数采集路径。
    if (typeid(widget) != typeid(T)) {
        collectFull(widget);
        return;
    }
    const auto& table = ElementAccess::get(PropertyDefaults::seed<T>())->properties;
    WidgetAccess::collectControlProperties(widget, entries_, table->defaults);
    collectControlValues(widget, entries_);
    data_ = widget.snapshot(entries_);
    data_->properties = table;
}

/// @brief 将不可变元组中的每个值关联到对应的属性键。
/// @tparam T 各属性键的值类型。
/// @param[in,out] properties 追加条目的属性表。
/// @param[in] snapshot 与条目共享生命周期的取值元组。
/// @param[in] keys 按元组顺序排列的属性键。
template <class... T>
void appendSnapshot(std::vector<PropertyEntry>& properties,
                    const std::shared_ptr<const std::tuple<T...>>& snapshot,
                    const PropertyDescriptor<T>&... keys) {
    std::apply([&](const auto&... values) {
        (properties.push_back(PropertyEntry{
             &keys, std::shared_ptr<const void>(snapshot, std::addressof(values)), nullptr}), ...);
    }, *snapshot);
}

/// @brief 按声明顺序读取属性，沿用绑定和观察者使用的读取器。
///
/// 同组取值共享生命周期。持有控件或子元素的属性应单独追加，避免覆盖后仍被同组条目保留。
/// @tparam T 各属性键对应的值类型。
/// @param[in] widget 提供当前声明值的控件。
/// @param[in,out] properties 追加快照条目的属性表。
/// @param[in] keys 按写入顺序排列的声明属性键。
template <class... T>
void snapshotProperties(const Widget& widget, std::vector<PropertyEntry>& properties,
                        const PropertyDescriptor<T>&... keys) {
    using Values = std::tuple<T...>;
    const auto snapshot = std::make_shared<const Values>(Values{keys.read(widget)...});
    appendSnapshot(properties, snapshot, keys...);
}

/// @brief 只共享由基类空原型产生的默认组，不缓存用户提供的取值。
/// 每个调用点的初始化 lambda 类型独立，键类型相同的组也不会混用默认值。
/// @tparam Init 基类原型初始化函数类型。
/// @tparam T 各属性键的值类型。
/// @param[in] widget 待读取的控件。
/// @param[in,out] properties 追加条目的属性表。
/// @param[in] sparse 控件类型的默认表；完整采集时为空。
/// @param[in] passive 是否使用不参与命中或不可聚焦的基线。
/// @param[in] init 按交互模式构造空原型并调用读取器。
/// @param[in] keys 按写入顺序排列的基类属性键。
template <class Init, class... T>
void snapshotBaseProperties(const Widget& widget, std::vector<PropertyEntry>& properties,
                            const PropertyDefaults* sparse, bool passive, Init init,
                            const PropertyDescriptor<T>&... keys) {
    using Values = std::tuple<T...>;
    const auto makeDefaults = [&](bool passiveBase) {
        return init(passiveBase, [&](const Widget& base) {
            return std::make_shared<const Values>(keys.read(base)...);
        });
    };
    static const auto interactive = makeDefaults(false);
    static const auto passiveDefaults = makeDefaults(true);
    const auto& defaults = passive ? passiveDefaults : interactive;
    const auto matches = [](const auto& value, const auto& baseline) {
        if constexpr (std::is_same_v<std::decay_t<decltype(value)>, Shape>) {
            return value.isEmpty() && baseline.isEmpty();
        } else {
            return value == baseline;
        }
    };
    Values current{keys.read(widget)...};
    if (sparse) {
        // 组内描述符按完整快照的顺序连续存储。按键核对后才能读取类型擦除的默认值。
        const auto base = ElementAccess::properties(sparse->prototype);
        const auto& first = std::get<0>(std::tie(keys...));
        const auto slot = sparse->positions.find(base, &first);
        const auto matchesGroup = [&]<std::size_t... I>(std::index_sequence<I...>) {
            return ((base[slot - 1 + I].key == &keys &&
                     matches(std::get<I>(current), *static_cast<const T*>(base[slot - 1 + I].value.get()))) && ...);
        };
        if (slot && slot - 1 + sizeof...(T) <= base.size() && matchesGroup(std::index_sequence_for<T...>{})) {
            return;
        }
    }
    const auto isDefault = [&]<std::size_t... I>(std::index_sequence<I...>) {
        return (matches(std::get<I>(current), std::get<I>(*defaults)) && ...);
    };
    if (isDefault(std::index_sequence_for<T...>{})) {
        appendSnapshot(properties, defaults, keys...);
    } else {
        appendSnapshot(properties, std::make_shared<const Values>(std::move(current)), keys...);
    }
}

} // namespace jewel::detail
