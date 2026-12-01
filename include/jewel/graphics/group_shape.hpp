#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/graphics/shape.hpp>

namespace jewel {

/// Boolean expression node. Combining shapes directly (a | b, a & b, a - b,
/// a ^ b) builds the same tree.
///
/// The distance of a combination is exact only near the resulting boundary, which
/// is all fill antialiasing needs; interior distances can be too large.
struct GroupShape {
    Shape a;
    Shape b;
    BooleanOp op = BooleanOp::Union;

    operator Shape() const;
};

} // namespace jewel
