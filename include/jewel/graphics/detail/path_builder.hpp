#pragma once

/// @file
/// @brief `detail::PathBuilder`：累加直线与曲线，最后一次构建出不可变 `Path`。
///
/// 这是内部接口：路径的命令式累加器，供 `PathShape::toPath()`、迷你语言解析器与
/// 布尔运算使用。公开接口里描述一条轮廓只有 `PathShape`（图形 + 线段）与
/// `PathShape::parse()` 两种声明式写法，使用方无需构造器。
///
/// 构建器的语义与 SVG 路径数据一致：第一条命令隐式开始新子路径，`close()` 闭合当前
/// 子路径并把当前点移回它的起点，随后的绘制命令从那里开始新的子路径。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <memory>

#include <jewel/core/export.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/path.hpp>

namespace jewel::detail {

/// @brief 路径的命令式累加器。
///
/// 构建器是可变的普通值：可以复制（从一个基础轮廓派生多个变体），按需追加命令，
/// `build()` 之后仍可继续使用。同一份命令永远得到相同的路径。
///
/// @par 线程安全
/// 不做内部同步；构建期应在单线程内完成。
/// @par 生命周期
/// 自包含，不引用外部数据；`build()` 产出的路径与构建器完全解耦。
class JEWEL_API PathBuilder {
public:
    /// @brief 构造空构建器。
    PathBuilder();

    /// @brief 复制构建器：命令序列被完整复制，两者互不影响。
    /// @param[in] other 被复制的构建器。
    PathBuilder(const PathBuilder& other);

    /// @brief 移动构建器：命令序列随之转移，源构建器变为空。
    /// @param[in] other 被移动的构建器。
    PathBuilder(PathBuilder&& other) noexcept;

    /// @brief 复制赋值：命令序列被完整复制，原有命令被丢弃。
    /// @param[in] other 被复制的构建器。
    /// @return 自身引用。
    PathBuilder& operator=(const PathBuilder& other);

    /// @brief 移动赋值：命令序列随之转移，源构建器变为空。
    /// @param[in] other 被移动的构建器。
    /// @return 自身引用。
    PathBuilder& operator=(PathBuilder&& other) noexcept;

    /// @brief 销毁构建器。
    ~PathBuilder();

    /// @brief 从 `point` 开始一条新子路径。
    ///
    /// 正在追加的子路径会被收尾（保持开放）；相同点会开启一条退化子路径，构建时被
    /// 丢弃。
    /// @param[in] point 起点，单位 DIP。
    /// @return 自身引用，便于链式调用。
    PathBuilder& moveTo(Point point);

    /// @brief 向当前子路径追加一段直线。
    ///
    /// 尚未开始子路径时等价于 `moveTo(point)`；与当前点重合的点被忽略。
    /// @param[in] point 终点，单位 DIP。
    /// @return 自身引用，便于链式调用。
    PathBuilder& lineTo(Point point);

    /// @brief 向当前子路径追加一段二次曲线。
    ///
    /// 内部换算成等价的三次曲线保存，因此构建器只有一种曲线表示。
    /// @param[in] control 控制点，单位 DIP。
    /// @param[in] end 终点，单位 DIP。
    /// @return 自身引用，便于链式调用。
    PathBuilder& quadTo(Point control, Point end);

    /// @brief 向当前子路径追加一段三次曲线。
    /// @param[in] control1 第一个控制点，单位 DIP。
    /// @param[in] control2 第二个控制点，单位 DIP。
    /// @param[in] end 终点，单位 DIP。
    /// @return 自身引用，便于链式调用。
    PathBuilder& cubicTo(Point control1, Point control2, Point end);

    /// @brief 追加一段椭圆弧（SVG 端点参数化）。
    ///
    /// 与 SVG 的 `A` 命令同义：给定两轴半径、旋转角与两个标志，唯一确定从当前点到
    /// `end` 的弧。半径不足时按 SVG 规则等比放大到刚好够用；按不超过 90 度切分后
    /// 用三次曲线逼近。
    /// @param[in] radius 两轴半径，单位 DIP；负值按绝对值处理。
    /// @param[in] rotationRadians 椭圆相对 x 轴的旋转角，单位弧度。
    /// @param[in] largeArc 是否选择大于 180 度的那一段。
    /// @param[in] sweep 是否沿正角方向（顺时针）绘制。
    /// @param[in] end 弧的终点，单位 DIP。
    /// @return 自身引用，便于链式调用。
    PathBuilder& arcTo(Size radius, float rotationRadians, bool largeArc, bool sweep, Point end);

    /// @brief 闭合当前子路径。
    ///
    /// 之后绘制的命令从本子路径的起点开始一条新的子路径；没有正在追加的子路径时
    /// 什么也不做。
    /// @return 自身引用，便于链式调用。
    PathBuilder& close();

    /// @brief 追加一个矩形轮廓（闭合子路径）。
    /// @param[in] bounds 矩形，单位 DIP；空矩形不产生任何几何。
    /// @return 自身引用，便于链式调用。
    PathBuilder& addRect(Rect bounds);

    /// @brief 追加一个四角独立的圆角矩形轮廓。
    ///
    /// 半径超过一半短边时按比例收缩，与 `BoxShape` 的夹取规则一致。
    /// @param[in] bounds 矩形，单位 DIP；空矩形不产生任何几何。
    /// @param[in] radii 四角半径，单位 DIP。
    /// @return 自身引用，便于链式调用。
    PathBuilder& addRoundedRect(Rect bounds, CornerRadii radii);

    /// @brief 追加一个椭圆轮廓（闭合子路径）。
    /// @param[in] bounds 椭圆的外接矩形，单位 DIP；空矩形不产生任何几何。
    /// @return 自身引用，便于链式调用。
    PathBuilder& addEllipse(Rect bounds);

    /// @brief 构建不可变路径。
    ///
    /// 命令保持不变，构建器可以继续追加，因此可以先构建再扩展。
    /// @param[in] rule 填充规则，决定 `contains` 如何解读重叠与孔洞。
    /// @return 不可变路径；没有有效几何时返回空路径。
    Path build(FillRule rule = FillRule::NonZero) const;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel::detail
