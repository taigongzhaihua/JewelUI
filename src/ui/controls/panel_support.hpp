#pragma once

/// @file
/// @brief 容器控件共用的尺寸计算辅助。
///
/// 所有容器使用同一套定义，使子控件的边距在各容器中含义一致。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/core/geometry.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <cmath>

/// @brief 容器尺寸计算的内部实现细节
namespace jewel::detail {

/// @brief 父控件在槽位计算中必须为子控件预留的尺寸
///
/// 即子控件请求的尺寸加上它的边距。
/// @param[in] child 子控件。
/// @return 预留尺寸，单位 DIP。
inline Size outerSize(const Widget& child) noexcept {
    return child.margin().grow(child.desiredSize());
}

/// @brief `value` 与 `limit` 中较大的有限值
///
/// 非有限的 `value` 被忽略，避免退化的子控件让容器请求无限尺寸。
/// @param[in] value 候选值。
/// @param[in] limit 上限值。
/// @return `value` 有限时取两者较大值，否则返回 `limit`。
inline float finiteMax(float value, float limit) noexcept {
    return std::isfinite(value) ? (std::max)(limit, value) : limit;
}

/// @brief 把计算出的尺寸限制为布局可用的值
///
/// 非有限值按 0 处理。
/// @param[in] value 计算得到的尺寸，单位 DIP。
/// @return 非负的有限尺寸。
inline float finiteExtent(float value) noexcept {
    return std::isfinite(value) ? (std::max)(value, 0.0f) : 0.0f;
}

} // namespace jewel::detail
