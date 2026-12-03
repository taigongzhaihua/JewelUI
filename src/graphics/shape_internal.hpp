#pragma once

/// @file
/// @brief `Shape` 背后的内部节点类型。
///
/// 公开头文件只前向声明 `ShapeNode`，具体节点定义在 `shape.cpp`。
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>

namespace jewel::detail {

/// @brief 局部空间中的一个解析形状节点。
class ShapeNode {
public:
    /// @brief 构造节点。
    ShapeNode() = default;

    /// @brief 禁止复制：节点由 `Shape` 独占持有。
    ShapeNode(const ShapeNode&) = delete;

    /// @brief 禁止复制赋值：节点由 `Shape` 独占持有。
    ShapeNode& operator=(const ShapeNode&) = delete;

    /// @brief 销毁节点。
    virtual ~ShapeNode() = default;

    /// @brief 节点在局部空间的轴对齐包围盒。
    /// @return 包围盒，单位 DIP。
    virtual Rect bounds() const noexcept = 0;

    /// @brief 点到节点边界的有符号距离。
    /// @param[in] point 查询点，单位 DIP。
    /// @return 内部为负、外部为正、边界为零的距离。
    virtual float distance(Point point) const noexcept = 0;
};

/// @brief 渲染桥接访问节点图的内部入口。
struct ShapeAccess {
    /// @brief 取得形状持有的节点。
    /// @param[in] shape 目标形状。
    /// @return 节点指针；空形状返回 `nullptr`。
    static const ShapeNode* get(const Shape& shape) noexcept;
};

} // namespace jewel::detail
