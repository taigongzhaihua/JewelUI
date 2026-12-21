#pragma once

/// @file
/// @brief 不可变矢量路径 `Path`：多子路径、曲线、填充规则与基础几何判定。
///
/// 路径是**派生几何**，不是给使用方手写的几何类型：它只由 `PathShape` 的声明式
/// 图形、`Shape::toPath()`、布尔运算（3.6）与描边展开（3.4）产生，产出后不可变。
/// 需要自己描述一条轮廓时用 `jewel/graphics/path_shape.hpp` 的 `PathShape`，或把
/// 形状交给 `Shape::toPath()`。
///
/// 之所以把扁平化结果单独做成类型：`bounds`/`contains`/`distance` 与将来的 SDF
/// 烘焙都作用在同一份顶点上，命中与绘制不会各算一套几何。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstddef>
#include <memory>
#include <span>
#include <utility>

#include <jewel/core/export.hpp>
#include <jewel/graphics/dash_style.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/graphics/transform.hpp>

namespace jewel {

/// @brief 路径的各子路径，以及路径与渲染桥接的内部访问入口。
namespace detail {
/// @brief 路径背后的共享数据。
struct PathData;

/// @brief 构造与读取路径数据的访问器。
struct PathAccess;

/// @brief 路径累加器；定义见 `jewel/graphics/detail/path_builder.hpp`。
class PathBuilder;
} // namespace detail

/// @brief 不可变矢量路径。
///
/// 内部保留曲线源与扁平化顶点两份数据：变换在控制点上完成后重新扁平化，放大后的
/// 路径不会留下原始容差造成的折痕；命中测试与包围盒则只读扁平化顶点。多条子路径
/// 天然支持孔洞（配合 `FillRule::EvenOdd` 或反向绕数），开放子路径只影响描边，
/// 不影响填充。
///
/// 副本开销低并共享底层数据。
///
/// @par 线程安全
/// 不可变，可跨线程共享。
/// @par 生命周期
/// 复制共享底层数据；最后一个句柄销毁时释放。`subpath()` 返回的视图指向底层数据，
/// 只要路径（或它的副本）还在就有效。
class JEWEL_API Path {
public:
    /// @brief 构造空路径：没有子路径，包围盒为空，任何点都不在内部。
    Path() noexcept = default;

    /// @brief 判断路径是否没有几何。
    /// @return 没有任何子路径时为 `true`。
    bool isEmpty() const noexcept { return data_ == nullptr; }

    /// @brief 路径的轴对齐包围盒。
    ///
    /// 由扁平化后的顶点算出，因此控制点位于包围盒之外的三次曲线也不会被裁掉。
    /// @return 包围盒，单位 DIP；空路径返回空矩形。
    Rect bounds() const noexcept;

    /// @brief 路径构建时选定的填充规则。
    /// @return 构建时传入的规则；空路径返回 `FillRule::NonZero`。
    FillRule fillRule() const noexcept;

    /// @brief 判断点是否在填充区域内（使用构建时的填充规则）。
    /// @param[in] point 查询点，单位 DIP。
    /// @return 在内部时为 `true`；边界上的结果不作保证。
    bool contains(Point point) const noexcept;

    /// @brief 判断点是否在填充区域内，并覆盖填充规则。
    ///
    /// 同一条路径可以按两种规则解读：挖空的星形在 `NonZero` 下是实心、在 `EvenOdd`
    /// 下带孔。命中测试按控件的规则调用，诊断工具则可以两种都看。
    /// @param[in] point 查询点，单位 DIP。
    /// @param[in] rule 使用的填充规则。
    /// @return 在内部时为 `true`。
    bool contains(Point point, FillRule rule) const noexcept;

    /// @brief 点到路径边界的有符号距离。
    ///
    /// 内部为负、外部为正、边界为零；多子路径取最近的一段轮廓距离，孔洞内部因此是
    /// “在孔里”而不是“在轮廓里”。
    /// @param[in] point 查询点，单位 DIP。
    /// @return 距离，单位 DIP；空路径返回正无穷。
    float distance(Point point) const noexcept;

    /// @brief 应用二维变换。
    ///
    /// 变换作用在曲线控制点上再重新扁平化，因此放大后的路径不会保留原始容差造成的
    /// 折线痕迹。
    /// @param[in] transform 待应用的变换。
    /// @return 变换后的路径；变换不可逆时返回空路径。
    Path transformed(const Transform2D& transform) const;

    /// @brief 子路径数量。
    /// @return 子路径条数；空路径返回 0。
    std::size_t subpathCount() const noexcept;

    /// @brief 一条子路径的扁平化顶点。
    ///
    /// 闭合子路径的首尾顶点不重复，最后一段由 `isSubpathClosed()` 补上。
    /// @param[in] index 子路径下标。
    /// @return 顶点视图；下标越界时返回空视图。
    std::span<const Point> subpath(std::size_t index) const noexcept;

    /// @brief 一条子路径是否闭合。
    /// @param[in] index 子路径下标。
    /// @return 闭合时为 `true`；下标越界时为 `false`。
    bool isSubpathClosed(std::size_t index) const noexcept;

    /// @brief 转换为可命中、可裁剪的 `Shape`。
    ///
    /// 转换后的形状用路径自身的填充规则回答 `contains`/`distance`；渲染层把这条形状
    /// 当作任意轮廓处理，因此画出来的轮廓与点中的轮廓是同一份扁平化几何。
    /// @return 包装本路径的形状；空路径返回空形状。
    operator Shape() const;

    /// @brief 按虚线模式切分为只含实线段的新路径。
    ///
    /// 与 SVG 的 `stroke-dasharray` 一致：模式以实线段开头，`offset` 平移相位；闭合
    /// 子路径上跨越起点的实线段被合并成一条环绕的子路径，因此接缝处不会出现断口。
    /// 结果中的子路径都是开放的，`stroked()` 因此在每段两端加上端点形状。
    /// @param[in] dash 虚线模式；空模式返回原路径。
    /// @return 只含实线段的新路径；没有实线段时返回空路径。
    Path dashed(const DashStyle& dash) const;

    /// @brief 描边转填充：按线宽、端点与连接生成轮廓多边形。
    ///
    /// 线宽以中心线对称展开：外侧遵守 `cap`/`join`/`miterLimit`，内侧取两条偏移线的
    /// 交点，因此单条轮廓没有重叠的内边界。开放子路径在两端加上端点形状，闭合子路径
    /// 形成内外两环、方向相反，配合 `NonZero` 挖空。多条子路径展开后若互相重叠，结果
    /// 会做并集消掉内部边界（距离场不会看到假边而画出接缝）。样式带虚线时先按虚线
    /// 切分再逐段加端点——与 SVG 给每一段虚线加端点一致。
    /// @param[in] style 描边样式；线宽为 0 时返回空路径。
    /// @return 轮廓多边形组成的路径；填充规则为 `NonZero`。
    Path stroked(const StrokeStyle& style) const;

    /// @brief 与相等性一致的内容哈希。
    ///
    /// 按规范化后的曲线控制点、闭合标志与填充规则计算，可直接作为缓存键。
    /// @return 哈希值；空路径返回 `0`。
    std::size_t hash() const noexcept;

    /// @brief 判断两条路径是否完全相同。
    /// 比较左右两个操作数，不依赖路径对象的身份。
    /// @return 填充规则、子路径与全部控制点都相同（按精确浮点比较）时为 `true`。
    friend bool operator==(const Path&, const Path&) noexcept;

    /// @brief 判断两条路径是否不同。
    /// @param[in] lhs 左侧路径。
    /// @param[in] rhs 右侧路径。
    /// @return 不完全相同为 `true`。
    friend bool operator!=(const Path& lhs, const Path& rhs) noexcept { return !(lhs == rhs); }

private:
    explicit Path(std::shared_ptr<const detail::PathData> data) noexcept
        : data_(std::move(data)) {}

    std::shared_ptr<const detail::PathData> data_;

    friend class detail::PathBuilder;
    friend struct detail::PathAccess;
};

/// @brief 两条路径的布尔运算。
///
/// 两个输入按各自的填充规则解读，结果按 `NonZero` 重构：外轮廓与孔洞取得相反绕向，
/// 因此孔洞天然成立。曲线在构建期已扁平化，结果由直线段组成；精度就是扁平化容差
/// （0.02 DIP）。
///
/// 重叠、共线与顶点相接都按几何处理：结果不含重复边，也不含零面积轮廓。同一组输入
/// 与运算的结果会被缓存，重复调用不会重算。
/// @param[in] a 左操作数。
/// @param[in] b 右操作数。
/// @param[in] op 运算种类。
/// @return 运算结果；结果为空集时返回空路径。
/// @par 线程安全
/// 可在任意线程调用；内部缓存自带锁。
Path booleanOp(const Path& a, const Path& b, BooleanOp op);

} // namespace jewel
