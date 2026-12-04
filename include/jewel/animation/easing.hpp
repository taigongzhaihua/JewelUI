#pragma once

/// @file
/// @brief 缓动曲线 `Easing`：把线性进度映射成呈现进度。
///
/// 时间模型只产生 0..1 的线性进度，曲线的形状由 `Easing` 决定。曲线是纯函数，同一进度
/// 永远得到同一个值，因此可以自由拷贝、跨线程共享，采样时也不分配内存。

// MSVC 未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>

#include <jewel/core/export.hpp>

namespace jewel::anim {

/// @brief 缓动曲线：把 0..1 的线性进度映射成 0..1 的呈现进度。
///
/// 两种形状：
/// - 三次贝塞尔（`Kind::CubicBezier`）：端点固定为 (0,0) 与 (1,1)，两个控制点给出形状，
///   与 CSS `cubic-bezier()` 同义。两个控制点的 x 必须在 0..1 之内（否则曲线不再是函数），
///   y 可以越界以表达回弹。
/// - 阻尼弹簧（`Kind::Spring`）：欠阻尼振荡，按 t = 1 的落点归一化，因此动画结束时一定
///   停在目标值，中途可以越过目标再回落。
///
/// 非法参数（非有限取值、非正刚度）退化成线性曲线，不会产生 NaN。
///
/// 设计语言包里的 `jewel::style::Easing` 是同一组控制点的 token 形式，跨模块时直接
/// `Easing{token.x1, token.y1, token.x2, token.y2}` 即可，不需要第二套曲线类型。
///
/// @par 线程安全
/// 值类型且无内部状态，可在任意线程调用。
class JEWEL_API Easing {
public:
    /// @brief 曲线种类。
    enum class Kind : std::uint8_t {
        CubicBezier, ///< 三次贝塞尔曲线，端点为 (0,0) 与 (1,1)。
        Spring,      ///< 阻尼弹簧，按落点归一化。
    };

    /// @brief 构造线性曲线。
    ///
    /// 线性曲线是单位映射，调用方可以据此跳过曲线求值。
    constexpr Easing() noexcept = default;

    /// @brief 用两个控制点构造三次贝塞尔曲线。
    ///
    /// `x1`/`x2` 越界按 0/1 截断；任一分量非有限时退化成线性曲线。
    /// @param x1 第一个控制点的 x。
    /// @param y1 第一个控制点的 y，可以为负或大于 1。
    /// @param x2 第二个控制点的 x。
    /// @param y2 第二个控制点的 y，可以为负或大于 1。
    constexpr Easing(float x1, float y1, float x2, float y2) noexcept;

    /// @brief 用阻尼弹簧构造曲线。
    ///
    /// 质量固定为 1：`stiffness` 是刚度，`damping` 是阻尼系数；阻尼比小于 1 时越过目标
    /// 后回落，大于等于 1 时单调逼近。曲线按 `t = 1` 的落点归一化。
    /// @param stiffness 刚度，必须为正且有限；非法值退化成线性曲线。
    /// @param damping 阻尼系数，必须非负且有限；非法值退化成线性曲线。
    /// @return 弹簧曲线。
    static constexpr Easing spring(float stiffness, float damping) noexcept;

    /// @brief 曲线种类。
    /// @return 构造时选择的种类。
    constexpr Kind kind() const noexcept { return kind_; }

    /// @brief 是否为线性曲线。
    ///
    /// 为真时调用方可以跳过曲线求值，直接使用线性进度。
    /// @return 控制点落在对角线上（或弹簧参数非法而退化）时为 `true`。
    constexpr bool isLinear() const noexcept;

    /// @brief 读取贝塞尔控制点。
    ///
    /// 弹簧曲线返回退化的线性控制点，与弹簧参数无关。
    /// @param[out] x1 第一个控制点的 x。
    /// @param[out] y1 第一个控制点的 y。
    /// @param[out] x2 第二个控制点的 x。
    /// @param[out] y2 第二个控制点的 y。
    constexpr void bezierPoints(float& x1, float& y1, float& x2, float& y2) const noexcept;

    /// @brief 读取弹簧参数。
    /// @param[out] stiffness 刚度。
    /// @param[out] damping 阻尼系数。
    constexpr void springParameters(float& stiffness, float& damping) const noexcept;

    /// @brief 求值：把线性进度映射成呈现进度。
    ///
    /// 进度小于等于 0 时返回 0，大于等于 1 时返回 1；不抛异常。
    /// @param[in] progress 线性进度，取值 0..1，越界按 0/1 截断。
    /// @return 呈现进度；回弹类曲线可以短暂越出 0..1。
    float operator()(float progress) const noexcept;

    /// @brief 比较两条曲线。
    /// @param[in] other 待比较的曲线。
    /// @return 种类与全部参数都相同时为 `true`。
    friend constexpr bool operator==(const Easing&, const Easing&) = default;

private:
    static constexpr bool isFinite(float value) noexcept {
        return value > -1.0e6f && value < 1.0e6f;
    }

    Kind kind_ = Kind::CubicBezier;
    float x1_ = 0.0f;
    float y1_ = 0.0f;
    float x2_ = 1.0f;
    float y2_ = 1.0f;
    float stiffness_ = 180.0f;
    float damping_ = 18.0f;
};

constexpr Easing::Easing(float x1, float y1, float x2, float y2) noexcept : y1_(y1), y2_(y2) {
    if (!isFinite(x1) || !isFinite(y1) || !isFinite(x2) || !isFinite(y2)) {
        return;
    }
    x1_ = x1 < 0.0f ? 0.0f : (x1 > 1.0f ? 1.0f : x1);
    x2_ = x2 < 0.0f ? 0.0f : (x2 > 1.0f ? 1.0f : x2);
}

constexpr Easing Easing::spring(float stiffness, float damping) noexcept {
    if (!(stiffness > 0.0f) || !(stiffness < 1.0e6f) || !(damping >= 0.0f) ||
        !(damping < 1.0e6f)) {
        return Easing{};
    }
    Easing curve;
    curve.kind_ = Kind::Spring;
    curve.stiffness_ = stiffness;
    curve.damping_ = damping;
    return curve;
}

constexpr bool Easing::isLinear() const noexcept {
    return kind_ == Kind::CubicBezier && x1_ == y1_ && x2_ == y2_;
}

constexpr void Easing::bezierPoints(float& x1, float& y1, float& x2, float& y2) const noexcept {
    x1 = x1_;
    y1 = y1_;
    x2 = x2_;
    y2 = y2_;
}

constexpr void Easing::springParameters(float& stiffness, float& damping) const noexcept {
    stiffness = stiffness_;
    damping = damping_;
}

/// @brief 线性曲线：呈现进度等于线性进度。
inline constexpr Easing Linear{};

/// @brief 慢起（二次方近似）。
inline constexpr Easing InQuad{0.55f, 0.085f, 0.68f, 0.53f};

/// @brief 缓停（二次方近似）。
inline constexpr Easing OutQuad{0.25f, 0.46f, 0.45f, 0.94f};

/// @brief 两头慢（二次方近似）。
inline constexpr Easing InOutQuad{0.455f, 0.03f, 0.515f, 0.955f};

/// @brief 慢起（三次方近似）。
inline constexpr Easing InCubic{0.55f, 0.055f, 0.675f, 0.19f};

/// @brief 缓停（三次方近似）。
inline constexpr Easing OutCubic{0.215f, 0.61f, 0.355f, 1.0f};

/// @brief 两头慢（三次方近似）。
inline constexpr Easing InOutCubic{0.645f, 0.045f, 0.355f, 1.0f};

/// @brief 慢起（五次方近似）。
inline constexpr Easing InQuint{0.755f, 0.05f, 0.855f, 0.06f};

/// @brief 缓停（五次方近似）。
inline constexpr Easing OutQuint{0.23f, 1.0f, 0.32f, 1.0f};

/// @brief 两头慢（五次方近似）。
inline constexpr Easing InOutQuint{0.86f, 0.0f, 0.07f, 1.0f};

/// @brief 先回撤再前进。
inline constexpr Easing InBack{0.6f, -0.28f, 0.735f, 0.045f};

/// @brief 越过目标再回落。
inline constexpr Easing OutBack{0.175f, 0.885f, 0.32f, 1.275f};

/// @brief 两头都带一次回弹。
inline constexpr Easing InOutBack{0.68f, -0.55f, 0.265f, 1.55f};

} // namespace jewel::anim
