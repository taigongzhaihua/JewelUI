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
#include <jewel/ui/property_key.hpp>

#include <memory>

namespace jewel {

/// @brief 包围单个子控件的填充、描边盒（设计 05 §7.2）。
///
/// 几何统一为一个 `Shape`，因此圆角矩形、自定义形状与裁剪表面都走同一条 SDF
/// 路径。四角是普通几何：四个值彼此独立，`cornerRadius(float)` 只是同时写入
/// 四个值。
///
/// `background()`、`border()` 与 `cornerRadius()` 是转发到控件
/// `StyleOverrides` 的类型化入口（设计 05 §8.3）；它们存在是因为边框本身就是
/// 填充与轮廓，而不是因为控件保存了第二份副本。`shape()` 是唯一自有成员，
/// 因为几何不是样式覆盖。描边以边界为中心，即一半位于包围盒内部。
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

    /// @brief 设置表面填充。
    /// @param[in] value 填充画刷；`Brush::none()` 表示透明。
    /// @return 自身引用。
    Border& background(Brush value);

    /// @brief 设置轮廓几何与绘制方式。
    /// @param[in] value 描边样式；线宽为 0 或画刷为空时不绘制。
    /// @return 自身引用。
    Border& border(StrokeStyle value);

    /// @brief 设置四角半径。
    /// @param[in] value 从左上角起顺时针排列的四角半径。
    /// @return 自身引用。
    Border& cornerRadius(CornerRadii value);

    /// @brief 以统一半径设置四角。
    /// @param[in] value 圆角半径，单位 DIP；负值按 0 处理。
    /// @return 自身引用。
    Border& cornerRadius(float value);

    /// @brief 设置显式几何。
    /// @param[in] value 形状；空形状恢复为生成的矩形。
    /// @return 自身引用。
    Border& shape(Shape value);

    /// @brief 读取表面填充。
    /// @return 当前填充画刷。
    Brush background() const;

    /// @brief 读取轮廓样式。
    /// @return 当前描边样式。
    StrokeStyle border() const;

    /// @brief 读取四角半径。
    /// @return 当前四角半径。
    CornerRadii cornerRadius() const;

    /// @brief 读取显式形状。
    /// @return 形状引用；未设置时为空形状。
    const Shape& shape() const noexcept { return shape_; }

    /// @brief 背景属性键（设计 05 §3.4）。
    static const PropertyKey<Brush> BackgroundKey;

    /// @brief 描边属性键。
    static const PropertyKey<StrokeStyle> BorderKey;

    /// @brief 圆角属性键。
    static const PropertyKey<CornerRadii> CornerRadiusKey;

    /// @brief 形状属性键。
    static const PropertyKey<Shape> ShapeKey;

protected:
    /// @brief 绘制边框。
    /// @param[in] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 收集本类声明在元素上的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    // 设置了显式形状时返回它，否则返回局部盒的圆角矩形。
    Shape outline() const;

    // 原始写入：每个属性键背后的唯一实现。公开 setter 走 `setProperty`，
    // 最终落到这里并通知观察者；键适配器直接调用这些函数，因此不会递归。
    void writeBackground(Brush value);
    void writeBorder(StrokeStyle value);
    void writeCornerRadius(CornerRadii value);
    void writeShape(Shape value);

    // 属性键背后的类型擦除适配器。使用静态成员以便访问私有写入函数；
    // 静态成员函数就是普通函数指针，正是 `PropertyKey<T>` 保存的形式。
    static bool applyBackground(Widget& widget, const Brush& value);
    static bool applyBorder(Widget& widget, const StrokeStyle& value);
    static bool applyCornerRadius(Widget& widget, const CornerRadii& value);
    static bool applyShape(Widget& widget, const Shape& value);
    static Brush readBackground(const Widget& widget);
    static StrokeStyle readBorder(const Widget& widget);
    static CornerRadii readCornerRadius(const Widget& widget);
    static Shape readShape(const Widget& widget);

    Shape shape_;
};

} // namespace jewel
