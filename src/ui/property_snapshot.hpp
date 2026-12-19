#pragma once

/// @file
/// @brief 通过属性键采集控件声明值的内部接口。
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/ui/property_key.hpp>

#include <memory>
#include <tuple>
#include <vector>

/// @brief 声明式属性快照的内部实现。
namespace jewel::detail {

/// @brief 按声明顺序读取属性，沿用绑定和观察者使用的读取器。
///
/// 同组取值共享生命周期。持有控件或子元素的属性应单独追加，避免覆盖后仍被同组条目保留。
/// @tparam T 各属性键对应的值类型。
/// @param[in] widget 提供当前声明值的控件。
/// @param[in,out] properties 追加快照条目的属性表。
/// @param[in] keys 按写入顺序排列的声明属性键。
template <class... T>
void snapshotProperties(const Widget& widget, std::vector<PropertyEntry>& properties,
                        const PropertyKey<T>&... keys) {
    using Values = std::tuple<T...>;
    const auto snapshot = std::make_shared<const Values>(Values{keys.read(widget)...});
    std::apply([&](const auto&... values) {
        (properties.push_back(PropertyEntry{
             &keys, std::shared_ptr<const void>(snapshot, std::addressof(values)), nullptr}), ...);
    }, *snapshot);
}

} // namespace jewel::detail
