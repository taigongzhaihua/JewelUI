#pragma once

/// @file
/// @brief 流式折行容器 `Wrap` 与行内/行间间距。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/panel.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <vector>

namespace jewel {

/// @brief 在可用宽度处折行的流式行布局（设计 05 §5.2）。
///
/// 子元素从左到右排列，下一个放不下时开始新的一行。子元素从不拉伸：每个保持
/// 自己的测量尺寸，可调的只有 `spacing` 与 `lineSpacing`。
///
/// @par 生命周期
/// 子元素由面板的子元素列表持有。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Wrap : public Panel {
public:
    /// @brief 构造空容器。
    Wrap() noexcept = default;

    /// @brief 在指定调度器上构造空容器。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Wrap(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Wrap` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Wrap>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Wrap)

    /// @brief 设置同一行内相邻子元素之间的间距。
    /// @param value 间距，单位 DIP；负值按 0 处理。
    /// @return 自身引用，便于链式调用。
    Wrap& spacing(float value);

    /// @brief 设置行与行之间的间距。
    /// @param value 间距，单位 DIP；负值按 0 处理。
    /// @return 自身引用，便于链式调用。
    Wrap& lineSpacing(float value);

    /// @brief 当前行内间距。
    /// @return 间距，单位 DIP；默认 0。
    float spacing() const noexcept { return spacing_; }

    /// @brief 当前行距。
    /// @return 间距，单位 DIP；默认 0。
    float lineSpacing() const noexcept { return lineSpacing_; }

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    void writeSpacing(float value);
    void writeLineSpacing(float value);

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：行内间距。
    ///
    /// 写入该键会触发重新测量。
    /// @param Spacing 名称实参 `"Wrap.Spacing"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Wrap.Spacing"` 为名的属性标识。
    static inline const PropertyDescriptor<float> SpacingProperty =
        detail::makeProperty<float, Wrap, &Wrap::writeSpacing, &Wrap::spacing>(
            "Wrap.Spacing", Invalidation::Measure);

    /// @brief 属性标识：行距。
    ///
    /// 写入该键会触发重新测量。
    /// @param LineSpacing 名称实参 `"Wrap.LineSpacing"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Wrap.LineSpacing"` 为名的属性标识。
    static inline const PropertyDescriptor<float> LineSpacingProperty =
        detail::makeProperty<float, Wrap, &Wrap::writeLineSpacing, &Wrap::lineSpacing>(
            "Wrap.LineSpacing", Invalidation::Measure);

private:
    float spacing_ = 0.0f;
    float lineSpacing_ = 0.0f;
};

} // namespace jewel
