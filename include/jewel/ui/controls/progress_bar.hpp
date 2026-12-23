#pragma once

/// @file
/// @brief 进度条 `ProgressBar`：确定态取值、不定态开关与属性标识。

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

/// @brief 进度条（设计 05 §7.1）。
///
/// 一条只读的横向指示：把 `value()` 在 `minimum()`..`maximum()` 里的位置画成已完成比例。
/// 它不接受输入、不参与 Tab 顺序，因此没有悬停/按下/聚焦这些状态——只有"画多少"。
///
/// @par 取值范围
/// `maximum()` 默认 100，`minimum()` 默认 0，`value()` 默认 0，写入时会被夹进当前范围；
/// 把 `minimum` 写到 `maximum` 之上时 `maximum` 跟着抬起来，范围因此永远不倒挂。
/// `progress()` 返回归一化后的 0..1，范围长度为 0 时返回 0（没有"完成百分之几"可言）。
///
/// @par 不定态
/// `isIndeterminate(true)` 时进度没有意义：指示条由设计包自己循环（MD3 的"长出来 → 整段
/// 右移 → 缩没"），进度条本身只是一根轨道加一句"我还在动"。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API ProgressBar : public Control {
public:
    /// @brief 构造范围 0..100、取值 0 的确定态进度条。
    ProgressBar();

    /// @brief 在指定调度器上构造范围 0..100、取值 0 的确定态进度条。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit ProgressBar(Dispatcher& dispatcher);

    /// @brief 销毁进度条。
    ~ProgressBar() override;

    /// @brief 该类型的运行时标识。
    /// @return `ProgressBar` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<ProgressBar>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(ProgressBar)

    /// @brief 设置范围下界。
    /// @param value 下界；大于当前 `maximum()` 时把 `maximum()` 一并抬起。
    /// @return 自身引用，便于链式调用。
    ProgressBar& minimum(float value);

    /// @brief 范围下界。
    /// @return 下界；默认 0。
    float minimum() const noexcept { return minimum_; }

    /// @brief 设置范围上界。
    /// @param value 上界；小于当前 `minimum()` 时按 `minimum()` 算。
    /// @return 自身引用，便于链式调用。
    ProgressBar& maximum(float value);

    /// @brief 范围上界。
    /// @return 上界；默认 100。
    float maximum() const noexcept { return maximum_; }

    /// @brief 设置当前取值，自动夹进范围。
    ///
    /// 形状按新比例平滑过渡，怎么动由设计包决定。
    /// @param value 取值。
    /// @return 自身引用，便于链式调用。
    ProgressBar& value(float value);

    /// @brief 当前取值。
    /// @return 夹进范围之后的取值；默认 0。
    float value() const noexcept { return value_; }

    /// @brief 设置是否为不定态。
    ///
    /// 打开后 `value()` 仍然可读可写，只是不再参与绘制：指示条交给设计包循环。
    /// @param value `true` 表示不定态。
    /// @return 自身引用，便于链式调用。
    ProgressBar& isIndeterminate(bool value);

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
    /// 写入该键只触发重绘，不改变布局（轨道厚度是固定的）。
    /// @param Minimum 名称实参 `"ProgressBar.Minimum"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"ProgressBar.Minimum"` 为名的属性标识。
    static inline const PropertyDescriptor<float> MinimumProperty =
        detail::makeProperty<float,
                             ProgressBar,
                             &ProgressBar::writeMinimum,
                             &ProgressBar::minimum>("ProgressBar.Minimum",
                                                    Invalidation::Paint);

    /// @brief 属性标识：范围上界。
    ///
    /// 写入该键只触发重绘。
    /// @param Maximum 名称实参 `"ProgressBar.Maximum"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"ProgressBar.Maximum"` 为名的属性标识。
    static inline const PropertyDescriptor<float> MaximumProperty =
        detail::makeProperty<float,
                             ProgressBar,
                             &ProgressBar::writeMaximum,
                             &ProgressBar::maximum>("ProgressBar.Maximum",
                                                    Invalidation::Paint);

    /// @brief 属性标识：当前取值。
    ///
    /// 写入该键只触发重绘。
    /// @param Value 名称实参 `"ProgressBar.Value"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"ProgressBar.Value"` 为名的属性标识。
    static inline const PropertyDescriptor<float> ValueProperty =
        detail::makeProperty<float,
                             ProgressBar,
                             &ProgressBar::writeValue,
                             &ProgressBar::value>("ProgressBar.Value", Invalidation::Paint);

    /// @brief 属性标识：是否为不定态。
    ///
    /// 写入该键只触发重绘。
    /// @param IsIndeterminate 名称实参 `"ProgressBar.IsIndeterminate"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"ProgressBar.IsIndeterminate"` 为名的属性标识。
    static inline const PropertyDescriptor<bool> IsIndeterminateProperty =
        detail::makeProperty<bool,
                             ProgressBar,
                             &ProgressBar::writeIndeterminate,
                             &ProgressBar::isIndeterminate>("ProgressBar.IsIndeterminate",
                                                            Invalidation::Paint);

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    // 交给外观实现的输入快照。
    style::ProgressBarView view() const;

    float minimum_ = 0.0f;
    float maximum_ = 100.0f;
    float value_ = 0.0f;
    bool indeterminate_ = false;
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    detail::VisualSlot<style::createProgressBarVisual> visual_{visualHost()};
};

} // namespace jewel
