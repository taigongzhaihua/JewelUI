#pragma once

/// @file
/// @brief 带填充与描边的盒形容器 `Border`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <memory>

namespace jewel {

/// @brief 包围单个子控件的填充、描边盒（设计 05 §7.2）。
///
/// 几何统一为一个 `Shape`，因此圆角矩形、自定义形状与裁剪表面都走同一条 SDF
/// 路径。四角是普通几何：四个值彼此独立，`cornerRadius(float)` 只是同时写入
/// 四个值。
///
/// `background()`、`borderBrush()` 与 `cornerRadius()` 是 `Control` 外观属性的类型化
/// 入口（设计 05 §8.3）：值存在控件的外观属性里，本类不保留第二份副本。
/// `shape()` 是唯一自有成员，因为几何不属于外观属性。描边以边界为中心，即
/// 一半位于包围盒内部。
///
/// @par 线程安全
/// 仅限 UI 线程。
/// @par 生命周期
/// 由 `Ref<T>` 持有；父容器持有子控件。
class JEWEL_API Border : public ContentControl {
public:
    /// @brief 构造空边框。
    Border() noexcept = default;

    /// @brief 以子元素构造边框。
    /// @param[in] child 子元素。
    explicit Border(Element child);

    /// @brief 在指定调度器上构造边框。
    /// @param[in] dispatcher 所属调度器。
    explicit Border(Dispatcher& dispatcher);

    /// @brief 控件类型标识。
    /// @return `Border` 的类型标识。
    static TypeId typeTag() noexcept { return typeIdOf<Border>(); }

    /// @brief 当前控件的类型标识。
    /// @return `Border` 的类型标识。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Border)

    /// @brief 设置表面填充。
    /// @param[in] value 填充画刷；`Brush::none()` 表示透明。
    /// @return 自身引用。
    Border& background(Brush value);

    /// @brief 设置边框画刷，四边共用。
    /// @param[in] value 画刷；空表示沿用主题。
    /// @return 自身引用。
    Border& borderBrush(Brush value);

    /// @brief 设置四边各不相同的边框宽度。
    /// @param[in] value 左、上、右、下四边的宽度，单位 DIP；空表示沿用主题。
    /// @return 自身引用。
    Border& borderThickness(std::optional<Thickness> value);

    /// @brief 设置四角半径。
    /// @param[in] value 从左上角起顺时针排列的四角半径。
    /// @return 自身引用。
    Border& cornerRadius(CornerRadii value);

    /// @brief 以统一半径设置四角。
    /// @param[in] value 圆角半径，单位 DIP；负值按 0 处理。
    /// @return 自身引用。
    Border& cornerRadius(float value);

    /// @brief 一次设置四角半径与统一平滑度。
    /// @param[in] value 四角半径，单位 DIP。
    /// @param[in] smoothing 平滑度，0 为圆弧、1 为连续曲率。
    /// @return 自身引用。
    Border& cornerRadius(CornerRadii value, float smoothing);

    /// @brief 以统一宽度设置四边边框。
    /// @param[in] value 四边宽度，单位 DIP；负值按 0 处理。
    /// @return 自身引用。
    Border& borderWidth(float value);

    /// @brief 设置四角平滑度，用于连续圆角。
    /// @param[in] value 四角平滑度，0 为圆弧、1 为连续曲率；空表示圆弧。
    /// @return 自身引用。
    Border& cornerSmoothing(std::optional<CornerSmoothing> value);

    /// @brief 设置显式几何。
    /// @param[in] value 形状；空形状恢复为生成的矩形。
    /// @return 自身引用。
    Border& shape(Shape value);

    /// @brief 读取表面填充。
    /// @return 当前填充画刷；未覆盖时为空画刷。
    const Brush& background() const noexcept { return Control::background(); }

    /// @brief 读取边框画刷覆盖。
    /// @return 为空时沿用主题画刷。
    const Brush& borderBrush() const noexcept { return Control::borderBrush(); }
    /// @brief 读取逐边宽度覆盖。
    /// @return 为空时沿用主题宽度。
    const std::optional<Thickness>& borderThickness() const noexcept { return Control::borderThickness(); }

    /// @brief 读取四角半径。
    /// @return 四角半径；未覆盖时全为 0。
    CornerRadii cornerRadius() const;

    /// @brief 读取显式形状。
    /// @return 形状引用；未设置时为空形状。
    const Shape& shape() const noexcept { return shape_; }

    // 填充、描边与圆角继承 `Control` 的外观键；本类只声明自有几何的键。
    /// @brief 形状属性键。
    static const PropertyDescriptor<Shape> ShapeProperty;

protected:
    /// @brief 绘制边框。
    /// @param[in] context 绘制上下文。
    void paint(PaintContext& context) override;
    /// @brief 卡片轮廓：命中范围与圆角一致，四角以外不吃指针事件。
    /// @return 边框画面的形状。
    Shape surfaceGeometry() const override { return outline(); }

    /// @brief 收集本类声明在元素上的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    // 设置了显式形状时返回它，否则返回局部盒的圆角矩形。
    Shape outline() const;

    // 原始写入：显式形状是唯一自有状态，其余外观值由 `Control` 持有。
    void writeShape(Shape value);

    // 属性键背后的类型擦除适配器。使用静态成员以便访问私有写入函数；
    // 静态成员函数就是普通函数指针，正是 `PropertyDescriptor<T>` 保存的形式。
    static bool applyShape(Widget& widget, const Shape& value);
    static Shape readShape(const Widget& widget);

    Shape shape_;
};

} // namespace jewel
