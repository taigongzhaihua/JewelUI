#pragma once

/// @file
/// @brief 卡片容器 `Card`：填充、抬升与描边三种样式的内容容器。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 承载任意内容的卡片容器（设计 05 §7.1）。
///
/// 卡片是纯容器：不可聚焦、不建状态组，也不处理指针与键盘——内容怎么排、点哪儿有反应
/// 都由子元素自己决定。外观由当前设计语言包决定：`variant()` 只说"这是哪个样式名"，
/// 名字的含义（容器色、轮廓、高度层级）全归包（设计 08 §5.9）。
///
/// @par 内边距
/// 默认四边 16 DIP，走与其它内容控件相同的 `Widget::padding()`，因此可写、可绑定；
/// 内容摆在扣掉内边距的盒子里。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；内容元素随控件保存。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Card : public ContentControl {
public:
    /// @brief 构造无内容的卡片：默认样式、四边 16 DIP 内边距。
    Card();

    /// @brief 以内容子元素构造卡片。
    /// @param[in] content 内容子元素，挂载后自绘。
    explicit Card(Element content);

    /// @brief 在指定调度器上构造无内容的卡片。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Card(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Card` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Card>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Card)

    /// @brief 设置外观样式名。
    ///
    /// 名字由当前设计语言包解释，框架不认识任何具体名字。写入同时置重绘与重测失效——
    /// 样式名可能改内边距，也可能不改，多跑一次测量的代价可以忽略。
    /// @param value 样式名；空字符串表示用设计包的默认样式。
    /// @return 自身引用，便于链式调用。
    Card& variant(std::string value);

    /// @brief 当前外观样式名。
    /// @return 样式名；未设置时为空，表示由设计包决定。
    const std::string& variant() const noexcept { return variant_; }

private:
    std::string variantValue() const { return variant_; }
    void writeVariant(std::string value);

public:
    /// @brief 属性标识：外观样式名。
    ///
    /// 样式名归设计包解释，因此键只比较字符串；写入一键同时置重绘与重测失效，
    /// 因为样式名可能改变内边距。
    static inline const PropertyDescriptor<std::string> VariantProperty =
        detail::makeProperty<std::string, Card, &Card::writeVariant, &Card::variantValue>(
            "Card.Variant", Invalidation::Measure);

protected:
    /// @brief 测量内容子控件，再让外观实现给出自己的期望尺寸。
    ///
    /// 内边距由框架在 `measure()` 之外统一加回，因此这里只回答内容尺寸。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 内容期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 绘制卡片容器；内容子控件由框架按绘制顺序接在后面。
    /// @param[in] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    // 交给外观实现的输入快照；每次需要时按当前状态现做。
    style::CardView view() const;

    // 外观样式名：空表示由设计包决定，框架不认识任何具体名字。
    std::string variant_;
    // 外观实现（绘制、度量）由当前设计语言包提供，编译期选定；控件只转发。
    detail::VisualSlot<style::createCardVisual> visual_{visualHost()};
};

} // namespace jewel
