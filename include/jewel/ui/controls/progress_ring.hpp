#pragma once

/// @file
/// @brief 圆环进度 `ProgressRing`：确定态取值、不定态开关与属性标识。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <memory>
#include <type_traits>
#include <vector>

namespace jewel {

/// @brief 圆环进度（设计 05 §7.1）——进度条绕成一圈。
///
/// 取值范围与 `ProgressBar` 完全一致（默认 0..100、范围永不倒挂、取值自动夹取），区别只在
/// 布局：它按正方形测量，占一块"直径 × 直径"的位置，适合放在按钮里或作为加载指示。
/// 与进度条一样是只读控件：不接受输入、不参与 Tab 顺序。
///
/// @par 不定态
/// `isIndeterminate(true)` 时进度没有意义：指示弧由设计包自己转（MD3 的"弧边长边缩、
/// 整体匀速旋转"），控件只说明"没有具体进度"。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API ProgressRing : public Control {
public:
    /// @brief 构造范围 0..100、取值 0 的确定态圆环。
    ProgressRing();

    /// @brief 在指定调度器上构造范围 0..100、取值 0 的确定态圆环。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit ProgressRing(Dispatcher& dispatcher);

    /// @brief 销毁圆环。
    ~ProgressRing() override;

    /// @brief 该类型的运行时标识。
    /// @return `ProgressRing` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<ProgressRing>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(ProgressRing)

    /// @brief 设置范围下界。
    /// @param value 下界；大于当前 `maximum()` 时把 `maximum()` 一并抬起。
    /// @return 自身引用，便于链式调用。
    ProgressRing& minimum(float value);

    /// @brief 范围下界。
    /// @return 下界；默认 0。
    float minimum() const noexcept { return minimum_; }

    /// @brief 设置范围上界。
    /// @param value 上界；小于当前 `minimum()` 时按 `minimum()` 算。
    /// @return 自身引用，便于链式调用。
    ProgressRing& maximum(float value);

    /// @brief 范围上界。
    /// @return 上界；默认 100。
    float maximum() const noexcept { return maximum_; }

    /// @brief 设置当前取值，自动夹进范围。
    /// @param value 取值。
    /// @return 自身引用，便于链式调用。
    ProgressRing& value(float value);

    /// @brief 当前取值。
    /// @return 夹进范围之后的取值；默认 0。
    float value() const noexcept { return value_; }

    /// @brief 设置是否为不定态。
    /// @param value `true` 表示不定态。
    /// @return 自身引用，便于链式调用。
    ProgressRing& isIndeterminate(bool value);

    /// @brief 是否为不定态。
    /// @return 不定态时为 `true`；默认 `false`。
    bool isIndeterminate() const noexcept { return indeterminate_; }

    /// @brief 已完成比例。
    /// @return 0..1；`maximum() <= minimum()` 时为 0。
    float progress() const noexcept;

private:
    void writeMinimum(float value);
    void writeMaximum(float value);
    void writeValue(float value);
    void writeIndeterminate(bool value);
    // 范围变化后把取值夹回去；测量与绘制都不再单独兜底。
    void clampValue();
    // 值真的变了才把新状态交给外观实现。
    void notifyVisual();

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：范围下界。
    ///
    /// 写入该键只触发重绘（直径由包决定，不改布局）。
    /// @param Minimum 名称实参 `"ProgressRing.Minimum"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"ProgressRing.Minimum"` 为名的属性标识。
    static inline const PropertyDescriptor<float> MinimumProperty =
        detail::makeProperty<float,
                             ProgressRing,
                             &ProgressRing::writeMinimum,
                             &ProgressRing::minimum>("ProgressRing.Minimum",
                                                     Invalidation::Paint);

    /// @brief 属性标识：范围上界。
    ///
    /// 写入该键只触发重绘。
    /// @param Maximum 名称实参 `"ProgressRing.Maximum"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"ProgressRing.Maximum"` 为名的属性标识。
    static inline const PropertyDescriptor<float> MaximumProperty =
        detail::makeProperty<float,
                             ProgressRing,
                             &ProgressRing::writeMaximum,
                             &ProgressRing::maximum>("ProgressRing.Maximum",
                                                     Invalidation::Paint);

    /// @brief 属性标识：当前取值。
    ///
    /// 写入该键只触发重绘。
    /// @param Value 名称实参 `"ProgressRing.Value"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"ProgressRing.Value"` 为名的属性标识。
    static inline const PropertyDescriptor<float> ValueProperty =
        detail::makeProperty<float, ProgressRing, &ProgressRing::writeValue,
                             &ProgressRing::value>("ProgressRing.Value",
                                                   Invalidation::Paint);

    /// @brief 属性标识：是否为不定态。
    ///
    /// 写入该键只触发重绘。
    /// @param IsIndeterminate 名称实参 `"ProgressRing.IsIndeterminate"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"ProgressRing.IsIndeterminate"` 为名的属性标识。
    static inline const PropertyDescriptor<bool> IsIndeterminateProperty =
        detail::makeProperty<bool,
                             ProgressRing,
                             &ProgressRing::writeIndeterminate,
                             &ProgressRing::isIndeterminate>("ProgressRing.IsIndeterminate",
                                                             Invalidation::Paint);

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    // 交给外观实现的输入快照。
    style::ProgressRingView view() const;

    float minimum_ = 0.0f;
    float maximum_ = 100.0f;
    float value_ = 0.0f;
    bool indeterminate_ = false;
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    detail::VisualSlot<style::createProgressRingVisual> visual_{visualHost()};
};

} // namespace jewel
