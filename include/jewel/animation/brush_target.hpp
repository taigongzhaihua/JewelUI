#pragma once

/// @file
/// @brief `BrushTarget`：把整个画刷属性拆成类型安全的子通道。
///
/// 子通道只改画刷的一个字段（变换、不透明度、某个停靠点……），因此流动光效之类的动画
/// 不需要重建画刷或控件，也不会与其它子通道互相覆盖：每次写入都先读回当前画刷、打补丁、
/// 再整体写回。

// MSVC 未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstddef>
#include <cstdint>
#include <utility>

#include <jewel/animation/channel.hpp>
#include <jewel/animation/property_target.hpp>
#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/transform.hpp>

namespace jewel::anim {

/// @brief 画刷属性的子通道工厂（设计 05 §11.5）。
///
/// 每个子通道都是独立的 `PropertyTarget`，拥有自己的通道身份（子通道序号），因此
/// "同一通道上的新动画替换旧动画"对子通道同样成立。
///
/// 当前画刷类型不支持某个子通道时，该子通道的写入是 no-op，并在第一次写入时记录一条
/// 警告——不会写出错误的值，也不会每帧刷屏。
///
/// @par 线程安全
/// 只持有读写回调，线程约束与目标本身相同。
/// @par 生命周期
/// 目标来自控件；控件销毁后工厂与派生出的子通道都必须一并丢弃。
class JEWEL_API BrushTarget {
public:
    /// @brief 用整个画刷属性的目标构造。
    /// @param target 画刷属性目标。
    explicit BrushTarget(PropertyTarget<Brush> target);

    /// @brief 整个画刷属性的目标。
    /// @return 构造时给出的目标。
    const PropertyTarget<Brush>& base() const noexcept { return target_; }

    /// @brief 画刷变换子通道。
    ///
    /// 支持渐变与图像画刷；纯色与背景效果没有独立坐标空间。
    /// @return 子通道目标。
    PropertyTarget<Transform2D> transform() const;

    /// @brief 不透明度子通道。
    ///
    /// 写入的是绝对值（不是乘数），因此从 0 到 1 的动画不会被累积误差吃掉。
    /// @return 子通道目标。
    PropertyTarget<float> opacity() const;

    /// @brief 纯色子通道。
    ///
    /// 只对纯色画刷有效。
    /// @return 子通道目标。
    PropertyTarget<Color> color() const;

    /// @brief 色调子通道。
    ///
    /// 图像画刷改 `tint`，亚克力材质改 `tint`；其余类型 no-op。
    /// @return 子通道目标。
    PropertyTarget<Color> tint() const;

    /// @brief 线性渐变起点子通道。
    /// @return 子通道目标；非线性渐变 no-op。
    PropertyTarget<Point> gradientStart() const;

    /// @brief 线性渐变终点子通道。
    /// @return 子通道目标；非线性渐变 no-op。
    PropertyTarget<Point> gradientEnd() const;

    /// @brief 停靠点颜色子通道。
    /// @param index 停靠点序号；超出当前停靠点数量时 no-op。
    /// @return 子通道目标。
    PropertyTarget<Color> stopColor(std::size_t index) const;

    /// @brief 停靠点偏移子通道。
    /// @param index 停靠点序号；超出当前停靠点数量时 no-op。
    /// @return 子通道目标。
    PropertyTarget<float> stopOffset(std::size_t index) const;

    /// @brief 背景模糊半径子通道。
    ///
    /// 模糊与亚克力画刷有效；半径按 0 到 1 之间的负值截断为 0。
    /// @return 子通道目标。
    PropertyTarget<float> blurRadius() const;

    /// @brief 亚克力噪点不透明度子通道。
    /// @return 子通道目标；非亚克力材质 no-op。
    PropertyTarget<float> noiseOpacity() const;

private:
    PropertyTarget<Brush> target_;
};

/// @brief 用画刷属性目标构造子通道工厂。
/// @param[in] target 画刷属性目标。
/// @return 工厂。
inline BrushTarget brushTarget(PropertyTarget<Brush> target) {
    return BrushTarget{std::move(target)};
}

} // namespace jewel::anim
