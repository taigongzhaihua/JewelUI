#pragma once

/// @file
/// @brief 单根滚动条 `ScrollBar` 与方向 `Orientation`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

namespace jewel {

/// @brief 控件的主轴方向。
enum class Orientation : std::uint8_t {
    Horizontal, ///< 水平：沿 X 轴排布或滚动。
    Vertical    ///< 垂直：沿 Y 轴排布或滚动。
};

/// @brief 一根滚动条：值、拖滑块与点轨道翻页。
///
/// 它只知道自己的值域（`minimum()`/`maximum()`）与视口长度（`viewportSize()`），不知道
/// 被滚的内容是什么——内容位置由视口容器负责。用户拖动或点击产生的值变化通过
/// `onValueChanged()` 交给宿主；宿主写回的值不会反过来触发回调，所以两边不会互相推。
///
/// 外观（厚度、轨道与滑块）由设计语言包提供，命中区域直接取自同一次几何计算，因此点得到
/// 的地方就是画出来的地方。
///
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API ScrollBar : public Control {
public:
    /// @brief 构造竖直滚动条，值域为空。
    ScrollBar();

    /// @brief 在指定调度器上构造竖直滚动条。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit ScrollBar(Dispatcher& dispatcher);

    /// @brief 销毁滚动条。
    ~ScrollBar() override;

    /// @brief 该类型的运行时标识。
    /// @return `ScrollBar` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<ScrollBar>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(ScrollBar)

    /// @brief 设置主轴方向。
    /// @param value 方向；默认竖直。
    /// @return 自身引用，便于链式调用。
    ScrollBar& orientation(Orientation value);

    /// @brief 主轴方向。
    /// @return 方向。
    Orientation orientation() const noexcept { return orientation_; }

    /// @brief 设置当前值。
    ///
    /// 值被夹到 `[minimum, maximum]`；这是宿主写回用的通道，不触发 `onValueChanged`。
    /// @param value 新值，单位与内容一致（DIP）。
    /// @return 自身引用，便于链式调用。
    ScrollBar& value(float value);

    /// @brief 设置值域下界。
    /// @param value 下界；默认 0。
    /// @return 自身引用，便于链式调用。
    ScrollBar& minimum(float value);

    /// @brief 设置值域上界。
    /// @param value 上界；默认 0。
    /// @return 自身引用，便于链式调用。
    ScrollBar& maximum(float value);

    /// @brief 设置滚动方向上的视口长度。
    ///
    /// 滑块占比就是 `viewportSize / (viewportSize + maximum - minimum)`。
    /// @param value 长度，单位 DIP。
    /// @return 自身引用，便于链式调用。
    ScrollBar& viewportSize(float value);

    /// @brief 设置交叉轴厚度。
    ///
    /// 不设置时由设计包决定；厚度参与布局，所以写入会重新测量。
    /// @param value 厚度，单位 DIP；负值与非有限值按 0 处理。
    /// @return 自身引用，便于链式调用。
    ScrollBar& thickness(float value);

    /// @brief 设置滑块画刷。
    /// @param value 画刷；空表示由设计包决定。
    /// @return 自身引用，便于链式调用。
    ScrollBar& thumbBrush(Brush value);

    /// @brief 当前值。
    /// @return 值，单位 DIP。
    float value() const noexcept { return value_; }

    /// @brief 值域下界。
    /// @return 下界。
    float minimum() const noexcept { return minimum_; }

    /// @brief 值域上界。
    /// @return 上界。
    float maximum() const noexcept { return maximum_; }

    /// @brief 滚动方向上的视口长度。
    /// @return 长度，单位 DIP。
    float viewportSize() const noexcept { return viewportSize_; }

    /// @brief 交叉轴厚度。
    /// @return 厚度，单位 DIP；未显式设置时取自设计包。
    float thickness() const noexcept;

    /// @brief 滑块画刷。
    /// @return 画刷的引用。
    const Brush& thumbBrush() const noexcept { return thumbBrush_; }

    /// @brief 是否正握着滑块拖动。
    ///
    /// 拖动期间值随指针 1:1 变化，宿主据此把滚动直接落位而不是再做平滑滚动。
    /// @return 正在拖动滑块时为 `true`。
    bool dragging() const noexcept { return dragging_; }

    /// @brief 注册用户操作产生的值变化。
    ///
    /// 只有拖动滑块与点击轨道会调用它：宿主用它驱动内容，再把自己的夹取结果写回
    /// `value()`，这条回路不会自激。
    /// @param handler 回调；空表示不通知。
    void onValueChanged(std::function<void(float)> handler);

private:
    void writeOrientation(Orientation value);
    void writeValue(float value);
    void writeMinimum(float value);
    void writeMaximum(float value);
    void writeViewportSize(float value);
    Orientation orientationValue() const noexcept { return orientation_; }
    float valueValue() const noexcept { return value_; }
    float minimumValue() const noexcept { return minimum_; }
    float maximumValue() const noexcept { return maximum_; }
    float viewportSizeValue() const noexcept { return viewportSize_; }

public:
    /// @brief 属性标识：方向。
    static inline const PropertyDescriptor<Orientation> OrientationProperty =
        detail::makeProperty<Orientation, ScrollBar, &ScrollBar::writeOrientation,
                             &ScrollBar::orientationValue>("ScrollBar.Orientation",
                                                           Invalidation::Measure);
    /// @brief 属性标识：当前值。
    static inline const PropertyDescriptor<float> ValueProperty =
        detail::makeProperty<float, ScrollBar, &ScrollBar::writeValue,
                             &ScrollBar::valueValue>("ScrollBar.Value", Invalidation::Paint);
    /// @brief 属性标识：下界。
    static inline const PropertyDescriptor<float> MinimumProperty =
        detail::makeProperty<float, ScrollBar, &ScrollBar::writeMinimum,
                             &ScrollBar::minimumValue>("ScrollBar.Minimum",
                                                       Invalidation::Paint);
    /// @brief 属性标识：上界。
    static inline const PropertyDescriptor<float> MaximumProperty =
        detail::makeProperty<float, ScrollBar, &ScrollBar::writeMaximum,
                             &ScrollBar::maximumValue>("ScrollBar.Maximum",
                                                       Invalidation::Paint);
    /// @brief 属性标识：视口长度。
    static inline const PropertyDescriptor<float> ViewportSizeProperty =
        detail::makeProperty<float, ScrollBar, &ScrollBar::writeViewportSize,
                             &ScrollBar::viewportSizeValue>("ScrollBar.ViewportSize",
                                                            Invalidation::Paint);

protected:
    /// @brief 保存滚动值变化回调。
    /// @return 滚动事件载荷。
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;

    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void onPointerEvent(PointerEventArgs& args) override;

private:
    // 交给外观实现的输入快照。
    style::ScrollBarView view() const;
    // 把值夹到值域并重绘。
    void setValue(float value, bool notify);

    detail::VisualSlot<style::createScrollBarVisual> visual_{visualHost()};
    std::function<void(float)> valueChanged_;
    Orientation orientation_ = Orientation::Vertical;
    std::optional<float> thickness_;
    Brush thumbBrush_;
    float minimum_ = 0.0f;
    float maximum_ = 0.0f;
    float viewportSize_ = 0.0f;
    float value_ = 0.0f;
    // 拖动状态：起点指针、起点值，以及"指针 1 DIP 对应多少值"。
    bool dragging_ = false;
    Point dragPointer_{};
    float dragValue_ = 0.0f;
    float dragScale_ = 0.0f;
};

} // namespace jewel
