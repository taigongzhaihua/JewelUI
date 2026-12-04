#pragma once

/// @file
/// @brief `Shape` 背后的内部节点类型。
///
/// 公开头文件只前向声明 `ShapeNode`，具体节点定义在 `shape.cpp`。
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <memory>

#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/path.hpp>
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

    /// @brief 把节点转成路径。
    ///
    /// 渲染层只对盒、椭圆与凸多边形走闭式距离，其余形状（布尔组合、凹路径）都通过
    /// 这条路径烘焙距离场；命中测试用的是同一份数据，因此两者不会分叉。
    /// @return 路径，单位 DIP。
    virtual Path toPath() const = 0;
};

/// @brief 渲染桥接访问节点图的内部入口。
struct ShapeAccess {
    /// @brief 取得形状持有的节点。
    /// @param[in] shape 目标形状。
    /// @return 节点指针；空形状返回 `nullptr`。
    static const ShapeNode* get(const Shape& shape) noexcept;

    /// @brief 用一个节点构造形状，接管所有权。
    ///
    /// 供路径等外部几何把自身包装成 `Shape` 使用；`Shape` 的构造函数是私有的，
    /// 只有本访问器与具体形状结构体可以创建实例。
    /// @param[in] node 新节点。
    /// @return 持有该节点的形状；节点为空时返回空形状。
    static Shape wrap(std::shared_ptr<const ShapeNode> node) noexcept;
};

} // namespace jewel::detail
