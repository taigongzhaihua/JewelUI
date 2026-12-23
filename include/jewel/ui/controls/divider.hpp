#pragma once

/// @file
/// @brief 分隔线 `Divider`：横向或纵向的一条细线。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/geometry.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 分隔线（设计 05 §7.1.7）。
///
/// 分隔线是纯装饰：不可聚焦、不建状态组、也不参与命中——横线只占线宽那么高，长度由
/// 对齐撑满；竖线相反。线本身画什么（粗细、颜色、两端内缩）由当前设计语言包按样式名
/// 决定：MD3 是 1 DIP 的 `outline-variant`，样式名 `"inset"` 让两端各内缩 16 DIP。
///
/// @par 长度
/// 期望尺寸在线延伸的方向上是 0，因此放进 `Column` 的横线会横向撑满，放进 `Row` 的
/// 竖线会纵向撑满；要固定长度就写 `width()`/`height()` 或改对齐方式。
///
/// @par 内缩
/// `inset(Thickness)` 显式给两端内缩（横线取 `left`/`right`，竖线取 `top`/`bottom`），
/// 一旦写入就盖过样式名的默认内缩；写全 0 表示"不内缩"，与没写是两回事。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Divider : public Control {
public:
    /// @brief 构造一条水平分隔线，样式由设计包决定。
    Divider();

    /// @brief 在指定调度器上构造水平分隔线。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Divider(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Divider` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Divider>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Divider)

    /// @brief 设置方向。
    /// @param[in] value `true` 表示竖线（沿高度方向延伸）。
    /// @return 自身引用，便于链式调用。
    Divider& vertical(bool value);

    /// @brief 是否是竖线。
    /// @return `true` 表示竖线。
    bool vertical() const noexcept { return vertical_; }

    /// @brief 设置外观样式名。
    ///
    /// 名字由当前设计语言包解释，框架不认识任何具体名字；MD3 认识 `"full"` 与
    /// `"inset"`。写入同时置重绘与重测失效——样式名可能改线宽。
    /// @param value 样式名；空字符串表示用设计包的默认样式。
    /// @return 自身引用，便于链式调用。
    Divider& variant(std::string value);

    /// @brief 当前外观样式名。
    /// @return 样式名；未设置时为空，表示由设计包决定。
    const std::string& variant() const noexcept { return variant_; }

    /// @brief 显式指定线宽，盖过设计包的令牌。
    /// @param value 线宽，单位 DIP；0 表示回到令牌。
    /// @return 自身引用，便于链式调用。
    Divider& thickness(float value);

    /// @brief 当前线宽。
    /// @return 线宽；0 表示由设计包决定。
    float thickness() const noexcept { return thickness_; }

    /// @brief 显式指定两端内缩，盖过样式名的默认内缩。
    ///
    /// 横线取 `left`/`right`，竖线取 `top`/`bottom`；另一对字段被忽略。
    /// @param value 内缩量，单位 DIP。
    /// @return 自身引用，便于链式调用。
    Divider& inset(Thickness value);

    /// @brief 当前内缩。
    /// @return 内缩量；未写入时四边为 0（此时由样式名决定）。
    Thickness inset() const noexcept { return inset_; }

    /// @brief 是否写过 `inset()`。
    /// @return `true` 表示内缩由调用方给出。
    bool hasInset() const noexcept { return hasInset_; }

private:
    bool verticalValue() const { return vertical_; }
    void writeVertical(bool value);
    std::string variantValue() const { return variant_; }
    void writeVariant(std::string value);
    float thicknessValue() const { return thickness_; }
    void writeThickness(float value);
    Thickness insetValue() const { return inset_; }
    void writeInset(Thickness value);

public:
    /// @brief 属性标识：方向。
    static inline const PropertyDescriptor<bool> VerticalProperty =
        detail::makeProperty<bool, Divider, &Divider::writeVertical, &Divider::verticalValue>(
            "Divider.Vertical", Invalidation::Measure);

    /// @brief 属性标识：外观样式名。
    static inline const PropertyDescriptor<std::string> VariantProperty =
        detail::makeProperty<std::string, Divider, &Divider::writeVariant,
                             &Divider::variantValue>("Divider.Variant",
                                                     Invalidation::Measure);

    /// @brief 属性标识：线宽（0 表示用令牌）。
    static inline const PropertyDescriptor<float> ThicknessProperty =
        detail::makeProperty<float, Divider, &Divider::writeThickness,
                             &Divider::thicknessValue>("Divider.Thickness",
                                                       Invalidation::Measure);

    /// @brief 属性标识：两端内缩。
    static inline const PropertyDescriptor<Thickness> InsetProperty =
        detail::makeProperty<Thickness, Divider, &Divider::writeInset, &Divider::insetValue>(
            "Divider.Inset", Invalidation::Visual);

protected:
    /// @brief 让外观实现给出期望尺寸。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 画这条线。
    /// @param[in] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    // 交给外观实现的输入快照；每次需要时按当前状态现做。
    style::DividerView view() const;

    bool vertical_ = false;
    // 外观样式名：空表示由设计包决定，框架不认识任何具体名字。
    std::string variant_;
    float thickness_ = 0.0f;
    Thickness inset_;
    bool hasInset_ = false;
    // 外观实现（绘制、度量）由当前设计语言包提供，编译期选定；控件只转发。
    detail::VisualSlot<style::createDividerVisual> visual_{visualHost()};
};

} // namespace jewel
