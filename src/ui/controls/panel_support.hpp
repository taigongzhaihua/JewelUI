#pragma once

#include <jewel/core/geometry.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <cmath>

namespace jewel::detail {

/// Size a parent has to reserve for `child` in its own slot arithmetic: the size
/// the child asked for plus its margin. Every container uses this one definition,
/// so a child's margin means the same thing in all of them.
inline Size outerSize(const Widget& child) noexcept {
    return child.margin().grow(child.desiredSize());
}

/// Largest finite value of `value` and `limit`; a non-finite `value` is ignored so
/// a degenerate child cannot make a container ask for an infinite size.
inline float finiteMax(float value, float limit) noexcept {
    return std::isfinite(value) ? (std::max)(limit, value) : limit;
}

/// Clamps a computed extent to something a layout can use: non-finite becomes 0.
inline float finiteExtent(float value) noexcept {
    return std::isfinite(value) ? (std::max)(value, 0.0f) : 0.0f;
}

} // namespace jewel::detail
