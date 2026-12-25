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
