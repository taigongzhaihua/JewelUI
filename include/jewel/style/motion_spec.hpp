#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/color_role.hpp>

#include <chrono>

namespace jewel::style {

/// Length of an animation, in milliseconds.
using Duration = std::chrono::milliseconds;

/// Cubic bezier timing function with implicit end points (0,0) and (1,1).
struct Easing {
    float x1 = 0.0f;
    float y1 = 0.0f;
    float x2 = 1.0f;
    float y2 = 1.0f;

    static constexpr Easing linear() noexcept { return Easing{0.0f, 0.0f, 1.0f, 1.0f}; }

    /// True for the identity curve, which the animation system can shortcut.
    bool isLinear() const noexcept { return x1 == y1 && x2 == y2 && x1 == 0.0f && x2 == 1.0f; }

    friend bool operator==(const Easing&, const Easing&) = default;
};

/// Duration plus curve of one motion token (design 08 §4.2).
struct MotionSpec {
    Duration duration{0};
    Easing easing = Easing::linear();

    friend bool operator==(const MotionSpec&, const MotionSpec&) = default;
};

} // namespace jewel::style
