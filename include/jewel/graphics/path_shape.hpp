#pragma once

/// @file
/// @brief 声明式路径几何：`PathShape` / `PathFigure` / 各类 `*Segment`。
///
/// 这是本框架描述任意轮廓的**唯一公开写法**，与 `BoxShape`/`EllipseShape`/
/// `PolygonShape` 同属"值结构体 → `operator Shape()`"的几何家族。对齐 WPF 的
/// `System.Windows.Media.PathGeometry`：几何是一份可聚合初始化的值，由若干「图形」
/// 组成，每个图形从起点出发、串起若干「线段」。
///
/// 两种声明方式，产出同一种几何：
/// - 聚合初始化 `PathShape{.figures = {...}}`（等价 XAML 的 `PathGeometry`）；
/// - `PathShape::parse("M20,20 L108,20 Z")`（等价 `Geometry.Parse`）。
///
/// 转换得到的 `Path` 是不可变的扁平化结果，`Path` 本身不由使用方构造。

// MSVC 未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <optional>
#include <variant>
#include <vector>

#include <jewel/core/export.hpp>
#include <jewel/core/result.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/path.hpp>
#include <jewel/graphics/shape.hpp>

namespace jewel {

/// @brief 椭圆弧的绘制方向（对应 WPF 的 `SweepDirection`）。
enum class SweepDirection {
    Counterclockwise, ///< 逆时针。
    Clockwise         ///< 顺时针。
};

/// @brief 一段直线（`LineSegment`）。
struct LineSegment {
    Point point; ///< 终点，单位 DIP。

    friend bool operator==(const LineSegment&, const LineSegment&) = default;
};

/// @brief 一段折线：等价于连续的多段 `LineSegment`。
struct PolyLineSegment {
    std::vector<Point> points; ///< 依次经过的顶点，单位 DIP。

    friend bool operator==(const PolyLineSegment&, const PolyLineSegment&) = default;
};

/// @brief 一段二次贝塞尔曲线（`QuadraticBezierSegment`）。
struct QuadraticBezierSegment {
    Point control; ///< 控制点，单位 DIP。
    Point point;   ///< 终点，单位 DIP。

    friend bool operator==(const QuadraticBezierSegment&, const QuadraticBezierSegment&) = default;
};

/// @brief 多段二次贝塞尔曲线：`points` 按「控制点、终点」成对排列。
struct PolyQuadraticBezierSegment {
    /// @brief 控制点与终点交替排列
    ///
    /// 长度应为偶数；末尾落单的项被忽略。
    std::vector<Point> points;

    friend bool operator==(const PolyQuadraticBezierSegment&,
                           const PolyQuadraticBezierSegment&) = default;
};

/// @brief 一段三次贝塞尔曲线（`BezierSegment`）。
struct BezierSegment {
    Point control1; ///< 第一个控制点，单位 DIP。
    Point control2; ///< 第二个控制点，单位 DIP。
    Point point;    ///< 终点，单位 DIP。

    friend bool operator==(const BezierSegment&, const BezierSegment&) = default;
};

/// @brief 多段三次贝塞尔曲线：`points` 每三个一组（控制点、控制点、终点）。
struct PolyBezierSegment {
    /// @brief 控制点与终点交替排列
    ///
    /// 长度应为 3 的倍数；末尾不足一组的项被忽略。
    std::vector<Point> points;

    friend bool operator==(const PolyBezierSegment&, const PolyBezierSegment&) = default;
};

/// @brief 一段椭圆弧（`ArcSegment`）。
///
/// 与 SVG 的 `A` 命令同义：给定两轴半径、旋转角与两个标志，唯一确定从当前点到终点
/// 的弧。半径不足时按规范等比放大到刚好够用。
struct ArcSegment {
    Point point;                                  ///< 终点，单位 DIP。
    Size size;                                    ///< 两轴半径，单位 DIP。
    float rotationAngle = 0.0f;                   ///< 椭圆相对 x 轴的旋转角，单位**度**。
    bool isLargeArc = false;                      ///< 是否选择大于 180 度的那一段。
    SweepDirection sweepDirection = SweepDirection::Clockwise; ///< 绘制方向。

    friend bool operator==(const ArcSegment&, const ArcSegment&) = default;
};

/// @brief 一个图形里的线段：上述各段的联合。
using PathSegment =
    std::variant<LineSegment, PolyLineSegment, QuadraticBezierSegment,
                 PolyQuadraticBezierSegment, BezierSegment, PolyBezierSegment, ArcSegment>;

/// @brief 一条图形（对应 WPF 的 `PathFigure`）。
///
/// 从 `startPoint` 出发依次走完 `segments`；`isClosed` 时再补一条回到起点的边。与
/// WPF 一致，未指定任何线段的图形不产生几何。
struct PathFigure {
    Point startPoint;                 ///< 起点，单位 DIP。
    std::vector<PathSegment> segments; ///< 依次走过的线段。
    bool isClosed = false;            ///< 是否闭合（补上回到起点的边）。

    friend bool operator==(const PathFigure&, const PathFigure&) = default;
};

/// @brief 声明式路径几何（对应 WPF 的 `PathGeometry`）。
///
/// 聚合初始化即可写出声明式几何：
/// @code
/// const PathShape badge{
///     .figures = {PathFigure{.startPoint = {20, 20},
///                            .segments = {LineSegment{{108, 20}}, LineSegment{{20, 100}}},
///                            .isClosed = true}},
/// };
/// const Shape shape = badge;               // 直接当形状用
/// const Path path = badge.toPath();        // 或者先用不可变路径算哈希/布尔
/// @endcode
///
/// 也可以用 SVG/WPF 的迷你语言一次性写出：`PathShape::parse("M20,20L108,20L20,100Z")`。
///
/// @par 线程安全
/// 值类型，可复制；转换得到的 `Path` 不可变、可跨线程共享。
/// @par 生命周期
/// 自包含；转换时内部的累加器就地使用，不保留引用。
struct JEWEL_API PathShape {
    std::vector<PathFigure> figures;              ///< 图形列表，按绘制顺序。
    FillRule fillRule = FillRule::NonZero;        ///< 填充规则。

    /// @brief 判断几何是否没有任何图形。
    /// @return 没有图形、或所有图形都没有线段时为 `true`。
    bool isEmpty() const noexcept;

    /// @brief 转换成不可变的扁平化路径。
    ///
    /// 曲线按构建容差扁平化（0.02 DIP），因此它与逐条命令展开得到的结果完全一致。
    /// @return 不可变路径；没有有效几何时返回空路径。
    Path toPath() const;

    /// @brief 直接当形状用（命中测试、裁剪、绘制）。
    /// @return 包装该几何的形状；没有有效几何时返回空形状。
    operator Shape() const;

    /// @brief 解析 SVG/WPF 路径迷你语言。
    ///
    /// 支持 `M/m L/l H/h V/v C/c S/s Q/q T/t A/a Z/z`：逗号与空白都可作分隔符、
    /// 命令可省略重复、`M` 之后的坐标对按直线处理（与 SVG 一致）。相对命令以当前点
    /// 为原点；`S`/`T` 的隐含控制点是上一段控制点关于当前点的反射。
    /// @param[in] data 路径数据，例如 `"M20,20 L108,20 L20,100 Z"`。
    /// @return 解析出的几何；格式错误时返回 `ErrorCode::ParseError`。
    static Result<PathShape> parse(std::string_view data);

    friend bool operator==(const PathShape&, const PathShape&) = default;
};

} // namespace jewel
