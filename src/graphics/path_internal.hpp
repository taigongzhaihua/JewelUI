#pragma once

/// @file
/// @brief `Path` 背后的共享数据与构建期辅助。
///
/// 公开头文件只前向声明 `PathData`，具体定义在这里；构建器与解码器通过
/// `PathAccess` 交出数据，避免把可变结构暴露给使用方。
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <cstddef>
#include <memory>
#include <vector>

#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/path.hpp>
#include <jewel/graphics/shape.hpp>

namespace jewel::detail {

/// @brief 一段二次或三次曲线，统一表示为三次曲线。
///
/// 直线也走这条结构（`straight` 为真，控制点不使用），这样变换、哈希与拷贝只有
/// 一套代码。
struct PathSegment {
    Point start;    ///< 起点，单位 DIP。
    Point control1; ///< 第一个控制点，单位 DIP；直线不使用。
    Point control2; ///< 第二个控制点，单位 DIP；直线不使用。
    Point end;      ///< 终点，单位 DIP。
    bool straight = false; ///< 为真时按直线处理，忽略控制点。

    /// @brief 按全部字段比较两段。
    /// @param[in] other 待比较的一段。
    /// @return 字段完全相等时为 `true`。
    friend bool operator==(const PathSegment&, const PathSegment&) = default;
};

/// @brief 一条子路径：曲线源 + 扁平化后的多边形。
///
/// 两者都要保留：`transformed` 在控制点上做变换再重新扁平化，曲线放大后不会留下
/// 原始容差造成的折痕；而命中测试与包围盒只读扁平化结果。
struct PathContour {
    std::vector<PathSegment> segments; ///< 曲线源，按绘制顺序。
    std::vector<Point> points;         ///< 扁平化顶点；闭合子路径的首尾不重复。
    bool closed = false;               ///< 是否以 `close()` 结束。
};

/// @brief `Path` 的共享数据。
struct PathData {
    FillRule rule = FillRule::NonZero; ///< 填充规则。
    std::vector<PathContour> contours; ///< 子路径。
    Rect bounds;                       ///< 扁平化结果的包围盒，单位 DIP。
    std::size_t hash = 0;              ///< 内容哈希，供缓存键使用。
};

/// @brief 路径内部访问入口。
struct PathAccess {
    /// @brief 取得路径持有的数据。
    /// @param[in] path 目标路径。
    /// @return 数据指针；空路径返回 `nullptr`。
    static const PathData* get(const Path& path) noexcept;

    /// @brief 由一个数据块构造路径，接管所有权。
    /// @param[in] data 数据块。
    /// @return 共享该数据的路径。
    static Path adopt(std::shared_ptr<const PathData> data) noexcept;
};

/// @brief 扁平化容差，单位 DIP。
///
/// 0.02 DIP 远小于一个设备像素，因此折线化不会在 4x DPI 下可见；`transformed`
/// 重新扁平化保证放大后依旧如此。
inline constexpr float kPathFlattenTolerance = 0.02f;

/// @brief 把带曲线源的子路径收尾成不可变数据。
///
/// 负责规范化（丢弃零长度段与退化子路径）、扁平化、包围盒与哈希计算。构建器与
/// `Path::transformed` 共用它，所以两条路径的产物永远同构。
/// @param[in] contours 子路径，`points` 可以留空。
/// @param[in] rule 填充规则。
/// @return 收尾后的数据；所有子路径都退化时返回 `nullptr`。
std::shared_ptr<const PathData> finishPath(std::vector<PathContour> contours, FillRule rule);

/// @brief 把一段三次曲线追加到顶点列表。
/// @param[in,out] points 接收顶点的列表；起点必须已经存在。
/// @param[in] segment 待扁平化的曲线段。
void appendFlattenedSegment(std::vector<Point>& points, const PathSegment& segment);

} // namespace jewel::detail

namespace jewel {

/// @brief 把路径包装成可命中、可裁剪的形状。
///
/// 定义在 `shape.cpp`（那里能访问形状节点），由 `Path::operator Shape()` 调用。
/// 包装后的形状在渲染层是「任意轮廓」：没有闭式距离，绘制几何由 `toPath()` 提供。
/// @param[in] path 目标路径。
/// @return 包装该路径的形状。
Shape wrapPathShape(const Path& path);

} // namespace jewel
