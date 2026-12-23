#pragma once

/// @file
/// @brief 徽标 `Badge`：独立状态标记与通过附加属性附着到控件的徽标。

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
#include <jewel/ui/type_id.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace jewel {

/// @brief 前向声明控件类型；徽标附加属性挂在任意控件上。
class Widget;

/// @brief 附着徽标的锚点位置：徽标中心对准锚点控件的对应点。
///
/// 默认 `TopRight`：徽标中心落在锚点右上角，徽标本体因此有一半伸到控件外。
enum class BadgeAnchor : std::uint8_t {
    TopLeft,     ///< 左上角。
    Top,         ///< 上边中点。
    TopRight,    ///< 右上角（默认）。
    Left,        ///< 左边中点。
    Center,      ///< 控件中心。
    Right,       ///< 右边中点。
    BottomLeft,  ///< 左下角。
    Bottom,      ///< 下边中点。
    BottomRight  ///< 右下角。
};

/// @brief 单个控件上的徽标配置（设计 05 §7.1.20）。
///
/// 常通过附加属性声明：`Badge::AttachedTextProperty` 设置文字、`Badge::AnchorProperty` 选择
/// 锚点位置、`Badge::OffsetXProperty` / `Badge::OffsetYProperty` 微调偏移。也可用
/// `Badge::attach()` 一次写入全部字段。`text` 为空表示小徽标圆点，非空表示大徽标标签。
struct BadgeOptions {
    std::string text; ///< 徽标文字，UTF-8 编码；空串表示小徽标圆点。
    BadgeAnchor anchor = BadgeAnchor::TopRight; ///< 徽标中心对准的锚点位置。
    Point offset{}; ///< 徽标中心相对锚点的偏移，单位 DIP；默认 `(0, 0)`。
};

/// @brief 徽标（设计 05 §7.1.20）。
///
/// 两种用法：
///
/// - **附着到其它控件**：直接在元素上逐项附加 `Badge::AttachedTextProperty` /
///   `Badge::AnchorProperty` / `OffsetXProperty` / `OffsetYProperty`（或用
///   `Badge::attach()` 一次写入）即可。任意 `Widget` 带徽标文字装饰键时，会在子内容之后
///   的前景层绘制徽标：锚点照常布局、命中与持有焦点；徽标中心落在所选 `BadgeAnchor`
///   对应的控件点位上（默认右上角），可溢出边界，偏移属性在此基础上继续平移。
/// - **独立徽标**：`Badge()` 是 6×6 圆点，`Badge(std::string)` 是大徽标，可单独放进布局。
///
/// 空文字是小徽标（6×6 DIP 圆点），非空文字是大徽标（高 16、最小宽 16、最大宽 34、左右
/// 各 4 DIP、`LabelSmall` 标签）。容器取 `Error`、文字取 `OnError`，形状为 Full 圆角
/// （小徽标 3 DIP、大徽标 8 DIP）；独立徽标可显式 `background()` / `foreground()` /
/// `cornerRadius()` 覆盖令牌。
///
/// @par 文字长度
/// MD3 规定大徽标标签最多 4 个字符（含表示溢出的 `+`）。内容超过 34 DIP 上限时按可用
/// 宽度做字符省略；常见的 `99+` / `999+` 写法会完整显示。
///
/// @code{.cpp}
/// jewel::Element badged = jewel::Element(jewel::IconButton(icon))
///     .withProperty(jewel::Badge::AttachedTextProperty, std::string("3"))
///     .withProperty(jewel::Badge::AnchorProperty, jewel::BadgeAnchor::TopRight);
/// jewel::Badge dot; // 6×6 独立小徽标
/// @endcode
///
/// @par 生命周期
/// 由 `Ref<T>` 持有。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Badge : public Control {
    static void paintAttached(PaintContext& context, const Widget& widget, const std::string& text);

public:
    /// @brief 构造小徽标圆点。
    Badge();

    /// @brief 用标签文本构造大徽标；空字符串等同于小徽标。
    /// @param text 标签文本，按 UTF-8 保存。
    explicit Badge(std::string text);

    /// @brief 在指定调度器上构造小徽标圆点。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Badge(Dispatcher& dispatcher);

    /// @brief 徽标前景装饰；显式空字符串绘制圆点，移除键则不绘制。
    static inline const DecorationProperty<std::string> AttachedTextProperty{
        "Badge.AttachedText", {}, paintAttached};
    /// @brief Badge 的 Anchor 附加属性。
    static inline const AttachedProperty<BadgeAnchor> AnchorProperty{
        "Badge.Anchor", BadgeAnchor::TopRight, Invalidation::Paint};
    /// @brief Badge 的 OffsetX 附加属性。
    static inline const AttachedProperty<float> OffsetXProperty{
        "Badge.OffsetX", 0.0f, Invalidation::Paint};
    /// @brief Badge 的 OffsetY 附加属性。
    static inline const AttachedProperty<float> OffsetYProperty{
        "Badge.OffsetY", 0.0f, Invalidation::Paint};

    static inline constexpr auto& AttachedText = AttachedTextProperty; ///< 附加徽标文字。
    static inline constexpr auto& Anchor = AnchorProperty;             ///< 附加徽标锚点。
    static inline constexpr auto& OffsetX = OffsetXProperty;           ///< 横向偏移。
    static inline constexpr auto& OffsetY = OffsetYProperty;           ///< 纵向偏移。

    /// @brief 给元素附加一份徽标配置。
    /// @param[in] child 锚点元素；无效元素原样返回。
    /// @param[in] options 徽标配置；默认空文字即小徽标圆点。
    /// @return 携带附加属性的新元素。
    static Element attach(Element child, const BadgeOptions& options = {});

    /// @brief 把一份徽标配置写进已挂载控件。
    /// @param[in,out] widget 锚点控件。
    /// @param[in] options 徽标配置。
    static void attach(Widget& widget, const BadgeOptions& options);

    /// @brief 移除已挂载控件上的徽标。
    /// @param[in,out] widget 锚点控件。
    static void detach(Widget& widget);

    /// @brief 读取控件声明的徽标配置。
    /// @param[in] widget 锚点控件。
    /// @return 配置；控件没有附加徽标时为空。
    static std::optional<BadgeOptions> optionsOf(const Widget& widget);

    /// @brief 该类型的运行时标识。
    /// @return `Badge` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Badge>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Badge)

    /// @brief 设置独立徽标的标签。
    ///
    /// 空字符串切换成小徽标圆点；非空字符串切换成大徽标。
    /// @param value 标签文本。
    /// @return 自身引用，便于链式调用。
    Badge& text(std::string value);

    /// @brief 当前标签文本。
    /// @return 标签文本的引用；空表示小徽标。
    const std::string& text() const noexcept { return text_; }

private:
    std::string textValue() const { return text_; }
    void writeText(std::string value);

public:
    /// @brief 属性标识：独立徽标的标签。
    ///
    /// 写入该键会触发重新测量；`Element` 值与 `Binding` 都经由它写入。
    /// @param Text 名称实参 `"Badge.Text"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Badge.Text"` 为名的属性标识。
    static inline const PropertyDescriptor<std::string> TextProperty =
        detail::makeProperty<std::string, Badge, &Badge::writeText, &Badge::textValue>(
            "Badge.Text", Invalidation::Measure);

protected:
    /// @brief 让外观实现给出独立徽标的期望尺寸。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 绘制独立徽标。
    /// @param[in] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 独立徽标自身永远不作为命中目标。
    /// @param[in] localPoint 查询点，位于本控件坐标中。
    /// @param[in] options 命中测试开关。
    /// @param[out] result 命中时写入目标与局部坐标；这里始终不写。
    /// @return 恒为 `false`。
    bool hitTestCore(Point localPoint,
                     const HitTestOptions& options,
                     HitTestResult& result) const override;

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    // 交给外观实现的输入快照；每次需要时按当前状态现做。
    style::BadgeView view() const;

    std::string text_;
    // 外观实现（绘制、度量）由当前设计语言包提供，编译期选定；控件只转发。
    detail::VisualSlot<style::createBadgeVisual> visual_{visualHost()};
};

} // namespace jewel
