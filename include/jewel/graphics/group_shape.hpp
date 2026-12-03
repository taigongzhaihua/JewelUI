#pragma once

/// @file
/// @brief 布尔组合形状 `GroupShape`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/graphics/shape.hpp>

namespace jewel {

/// @brief 布尔表达式节点。
///
/// 直接用运算符组合形状（`a | b`、`a & b`、`a - b`、`a ^ b`）会构建同样的
/// 树。
///
/// 组合形状的距离只在结果边界附近精确，这已满足填充抗锯齿的需要；内部
/// 距离可能偏大。
struct GroupShape {
    Shape a;                        ///< 左操作数。
    Shape b;                        ///< 右操作数。
    BooleanOp op = BooleanOp::Union; ///< 布尔运算种类。

    /// @brief 转换为组合形状。
    /// @return 持有本表达式的 `Shape`。
    operator Shape() const;
};

} // namespace jewel
