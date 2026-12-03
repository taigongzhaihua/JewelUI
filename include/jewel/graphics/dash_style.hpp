#pragma once

/// @file
/// @brief 沿轮廓排布的虚线模式 `DashStyle`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>
#include <vector>

#include <jewel/graphics/geometry.hpp>

namespace jewel {

/// @brief 沿轮廓排布的虚线模式，长度单位 DIP。
///
/// `pattern` 按实线段、空隙交替的顺序解读，并以实线段开头，与 SVG 的
/// `stroke-dasharray` 相同。元素个数为奇数时整体重复一次，例如 `{6, 4, 2}` 等价于
/// `{6, 4, 2, 6, 4, 2}`。负值按 0 处理；空模式或总长为 0 的模式表示实线。
///
/// @par 线程安全
/// 值类型，可跨线程自由复制。
struct DashStyle {
    /// @brief 实线段与空隙的长度序列，单位 DIP。
    ///
    /// 偶数下标是实线段，奇数下标是空隙；负值按 0 处理，元素个数为奇数时重复一次。
    std::vector<float> pattern;

    /// @brief 沿轮廓的相位偏移，单位 DIP，默认 `0.0f`。
    ///
    /// 使用时对周期取模，因此动画推进相位不会改变几何。
    float offset = 0.0f;

    /// @brief 是否把模式缩放到整周长，默认 `false`。
    ///
    /// 开启后闭合轮廓正好在周期边界收尾，避免最后一段实线与第一段交接处出现接缝。
    bool adjustToPerimeter = false;

    /// @brief 模式是否无法产生虚线。
    ///
    /// 没有长度为正的实线段时为空，渲染结果是一条实线。
    /// @return 不绘制任何虚线时为 `true`。
    bool isEmpty() const noexcept;

    /// @brief 规范化后的模式序列。
    ///
    /// 负值按 0 处理，元素个数为奇数时重复一次，使实线与空隙成对出现。
    /// @return 规范化序列；其中没有正长度段时为空。
    std::vector<float> normalizedPattern() const;

    /// @brief 规范化模式的总长度，即一个周期的长度。
    /// @return 周期长度，单位 DIP；空虚线返回 `0`。
    float period() const noexcept;

    /// @brief 按轮廓周长缩放模式，使整周长覆盖整数个周期。
    /// @param[in] perimeter 轮廓总长，单位 DIP。
    /// @return 缩放后的副本；未开启 `adjustToPerimeter` 时原样返回。
    DashStyle adjustedForPerimeter(float perimeter) const;

    /// @brief 判断轮廓上某处是否落在实线段内。
    ///
    /// 命中测试与测试中的 CPU 参考实现都使用该判定。
    /// @param[in] arcLength 距起点的弧长，单位 DIP。
    /// @return 该处绘制实线时为 `true`。
    bool isOn(float arcLength) const;

    friend bool operator==(const DashStyle&, const DashStyle&) = default;
};

} // namespace jewel
