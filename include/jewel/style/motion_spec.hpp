#pragma once

/// @file
/// @brief 动效时长 `Duration`、缓动曲线 `Easing` 与动效规格 `MotionSpec`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/color_role.hpp>

#include <chrono>

namespace jewel::style {

/// @brief 动画时长，单位毫秒。
using Duration = std::chrono::milliseconds;

/// @brief 隐式端点为 (0,0) 与 (1,1) 的三次贝塞尔缓动曲线。
struct Easing {
    float x1 = 0.0f; ///< 第一个控制点 x，范围 0–1。
    float y1 = 0.0f; ///< 第一个控制点 y。
    float x2 = 1.0f; ///< 第二个控制点 x，范围 0–1。
    float y2 = 1.0f; ///< 第二个控制点 y。

    /// @brief 线性缓动。
    /// @return 等同于 `Easing{0, 0, 1, 1}` 的曲线。
    static constexpr Easing linear() noexcept { return Easing{0.0f, 0.0f, 1.0f, 1.0f}; }

    /// @brief 判断是否为恒等曲线。
    ///
    /// 为 `true` 时动画系统可以跳过曲线求值。
    /// @return 是线性曲线时为 `true`。
    bool isLinear() const noexcept { return x1 == y1 && x2 == y2 && x1 == 0.0f && x2 == 1.0f; }

    /// @brief 比较两条缓动曲线。
    /// @param[in] other 待比较的曲线。
    /// @return 四个控制分量都相等时为 `true`。
    friend bool operator==(const Easing&, const Easing&) = default;
};

/// @brief 一个动效 token 的时长与曲线（设计 08 §4.2）。
struct MotionSpec {
    Duration duration{0};             ///< 动画时长。
    Easing easing = Easing::linear(); ///< 缓动曲线。

    /// @brief 比较两个动效规格。
    /// @param[in] other 待比较的规格。
    /// @return 时长与曲线都相等时为 `true`。
    friend bool operator==(const MotionSpec&, const MotionSpec&) = default;
};

} // namespace jewel::style
