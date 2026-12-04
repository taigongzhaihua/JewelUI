#pragma once

/// @file
/// @brief 不可变解析形状 `Shape` 与布尔组合。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <memory>
#include <utility>

#include <jewel/core/export.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/transform.hpp>

namespace jewel {

/// @brief 多边形填充规则。
enum class FillRule {
    NonZero, ///< 环绕数非零的区域为内部。
    EvenOdd  ///< 交叉次数为奇数的区域为内部。
};

/// @brief 两个形状的布尔运算。
enum class BooleanOp {
    Union,     ///< 并集。
    Intersect, ///< 交集。
    Subtract,  ///< 差集。
    Exclude    ///< 异或。
};

/// @brief 形状节点的内部访问入口。
namespace detail {
/// @brief 形状图的内部节点。
class ShapeNode;

/// @brief 构造与读取形状节点的访问器。
struct ShapeAccess;
} // namespace detail

/// @brief 盒形（圆角矩形）的前向声明。
struct BoxShape;

/// @brief 椭圆形状的前向声明。
struct EllipseShape;

/// @brief 多边形形状的前向声明。
struct PolygonShape;

/// @brief 布尔组合形状的前向声明。
struct GroupShape;

/// @brief 不可变矢量路径的前向声明（定义见 `jewel/graphics/path.hpp`）。
class Path;

/// @brief 不可变解析形状：无需光栅化即可回答“点是否在内部”与“到边界多远”。
///
/// 副本开销低并共享底层节点。
///
/// 距离为有符号值，内部为负。盒形、圆与多边形精确；椭圆为近似；非均匀
/// 变换后距离按保守因子缩放，此时只有符号保持精确。
///
/// @par 线程安全
/// 不可变，可跨线程共享。
/// @par 生命周期
/// 复制共享节点；最后一个句柄销毁时释放。
class JEWEL_API Shape {
public:
    /// @brief 构造空形状：不包含任何点，距离为 `+∞`。
    Shape() noexcept = default;

    /// @brief 判断形状是否为空。
    /// @return 没有节点时为 `true`。
    bool isEmpty() const noexcept { return node_ == nullptr; }

    /// @brief 形状的轴对齐包围盒。
    /// @return 包围盒，单位 DIP；空形状返回空矩形。
    Rect bounds() const noexcept;

    /// @brief 判断点是否在形状内部。
    /// @param[in] point 查询点，单位 DIP。
    /// @return 在内部时为 `true`。
    bool contains(Point point) const;

    /// @brief 点到形状边界的有符号距离。
    /// @param[in] point 查询点，单位 DIP。
    /// @return 内部为负、外部为正、边界为零。
    float distance(Point point) const;

    /// @brief 应用二维变换。
    /// @param[in] transform 待应用的变换。
    /// @return 变换后的形状；变换不可逆时返回空形状，命中测试因此不会除以
    /// 退化矩阵。
    Shape transformed(const Transform2D& transform) const;

    /// @brief 转换成路径：几何与 `contains`/`distance` 用的是同一份数据。
    ///
    /// 解析基元（盒、椭圆、多边形、路径）给出与自身一致的轮廓；布尔组合先在子形状
    /// 上转成路径再做布尔运算。渲染层的解析快路径只覆盖盒、椭圆与凸多边形，其余形状
    /// 一律以这条路径作为绘制几何，因此「能命中的形状」与「能画的形状」不会分叉。
    /// @return 路径；空形状返回空路径。
    Path toPath() const;

    /// @brief 并集。
    /// @param[in] other 另一个形状。
    /// @return 两个形状的并集。
    Shape operator|(const Shape& other) const;

    /// @brief 交集。
    /// @param[in] other 另一个形状。
    /// @return 两个形状的交集。
    Shape operator&(const Shape& other) const;

    /// @brief 差集。
    /// @param[in] other 另一个形状。
    /// @return 从本形状中减去另一个形状。
    Shape operator-(const Shape& other) const;

    /// @brief 异或。
    /// @param[in] other 另一个形状。
    /// @return 仅属于其中一个形状的区域。
    Shape operator^(const Shape& other) const;

private:
    explicit Shape(std::shared_ptr<const detail::ShapeNode> node) noexcept
        : node_(std::move(node)) {}

    std::shared_ptr<const detail::ShapeNode> node_;

    friend struct detail::ShapeAccess;
    friend struct BoxShape;
    friend struct EllipseShape;
    friend struct PolygonShape;
    friend struct GroupShape;
};

} // namespace jewel
