#pragma once

/// @file
/// @brief 徽标 `Badge`：MD3 的小圆点与大徽标标签。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/geometry.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/property_key.hpp>

#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 徽标（设计 05 §7.1.20）。
///
/// `Badge` 既可作为独立状态标记，也可附着到其它控件：空文字是小徽标（6×6 DIP 圆点），
/// 非空文字是大徽标（高 16、最小宽 16、最大宽 34、左右各 4 DIP、`LabelSmall` 标签）。
/// 容器取 `Error`、文字取 `OnError`，形状为 Full 圆角（小徽标 3 DIP、大徽标 8 DIP）；
/// 显式 `background()` / `foreground()` / `cornerRadius()` 仍可覆盖令牌。
///
/// @par 附着到其它控件
/// 用 `Badge::attach(anchor, text)`（或构造函数 `Badge(anchor, text)` / 继承的
/// `content(anchor)`）把锚点元素交给徽标：控件尺寸与锚点一致，锚点照常布局、命中与持有
/// 焦点；徽标本体在锚点之后绘制，右上角贴在锚点右上角（不占布局空间，可以溢出边界），
/// `offset()` 可继续平移。徽标自身不参与命中，也不进 Tab 序列，因此独立摆放时同样不会
/// 挡住下方的可交互控件。
///
/// @par 文字长度
/// MD3 规定大徽标标签最多 4 个字符（含表示溢出的 `+`）。内容超过 34 DIP 上限时按可用
/// 宽度做字符省略；常见的 `99+` / `999+` 写法会完整显示。
///
/// @code{.cpp}
/// jewel::Badge dot;          // 6×6 小徽标
/// jewel::Badge count("3");   // 大徽标
/// jewel::Element badged = jewel::Badge::attach(
///     jewel::Element(jewel::IconButton(icon)), "3"); // 附着到图标按钮
/// @endcode
///
/// @par 生命周期
/// 由 `Ref<T>` 持有。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Badge : public ContentControl {
public:
    /// @brief 构造小徽标圆点。
    Badge();

    /// @brief 用标签文本构造大徽标；空字符串等同于小徽标。
    /// @param text 标签文本，按 UTF-8 保存。
    explicit Badge(std::string text);

    /// @brief 构造附着到锚点的徽标；锚点成为唯一内容。
    /// @param anchor 锚点元素，照常布局、命中与持有焦点。
    explicit Badge(Element anchor);

    /// @brief 构造附着到锚点并带标签的徽标。
    /// @param anchor 锚点元素，照常布局、命中与持有焦点。
    /// @param text 标签文本，按 UTF-8 保存；空字符串表示小徽标圆点。
    Badge(Element anchor, std::string text);

    /// @brief 在指定调度器上构造小徽标圆点。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Badge(Dispatcher& dispatcher);

    /// @brief 把徽标附着到一个元素上。
    /// @param anchor 锚点元素，照常布局、命中与持有焦点。
    /// @param text 标签文本；空字符串表示小徽标圆点。
    /// @return 以锚点为内容、携带徽标的元素。
    static Element attach(Element anchor, std::string text = {});

    /// @brief 该类型的运行时标识。
    /// @return `Badge` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Badge>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Badge)

    /// @brief 设置徽标标签。
    ///
    /// 空字符串切换成小徽标圆点；非空字符串切换成大徽标。
    /// @param value 标签文本。
    /// @return 自身引用，便于链式调用。
    Badge& text(std::string value);

    /// @brief 当前标签文本。
    /// @return 标签文本的引用；空表示小徽标。
    const std::string& text() const noexcept { return text_; }

    /// @brief 设置附着徽标相对锚点右上角的偏移。
    ///
    /// 默认 `(0, 0)` 表示徽标右上角与锚点右上角对齐；正值向右/向下移动，负值向左/向上。
    /// 独立徽标没有锚点，不受此偏移影响。
    /// @param value 偏移量，单位 DIP。
    /// @return 自身引用，便于链式调用。
    Badge& offset(Point value);

    /// @brief 当前附着偏移。
    /// @return 偏移量；默认 `(0, 0)`。
    Point offset() const noexcept { return offset_; }

private:
    std::string textValue() const { return text_; }
    void writeText(std::string value);
    Point offsetValue() const noexcept { return offset_; }
    void writeOffset(Point value);

public:
    /// @brief 属性标识：徽标标签。
    ///
    /// 写入该键会触发重新测量；`Element` 值与 `Binding` 都经由它写入。
    /// @param Text 名称实参 `"Badge.Text"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Badge.Text"` 为名的属性标识。
    static inline const PropertyKey<std::string> TextKey =
        detail::makeProperty<std::string, Badge, &Badge::writeText, &Badge::textValue>(
            "Badge.Text", Invalidation::Measure);

    /// @brief 属性标识：附着徽标相对锚点右上角的偏移。
    ///
    /// 只影响附着徽标的绘制位置，不改布局尺寸，因此失效通道是重绘。
    /// @param Offset 名称实参 `"Badge.Offset"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"Badge.Offset"` 为名的属性标识。
    static inline const PropertyKey<Point> OffsetKey =
        detail::makeProperty<Point, Badge, &Badge::writeOffset, &Badge::offsetValue>(
            "Badge.Offset", Invalidation::Paint);

protected:
    /// @brief 让外观实现给出期望尺寸；附着模式下等于锚点的期望尺寸。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 摆放在附着模式下的锚点子控件；独立徽标没有子控件。
    /// @param finalRect 本控件在父控件坐标中的边界，单位 DIP。
    void arrange(Rect finalRect) override;

    /// @brief 绘制独立徽标；附着模式下自身不画，锚点子树先画、徽标在前景层叠上去。
    /// @param[in] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 附着模式下在锚点之后绘制徽标前景层。
    /// @return 有锚点时为 `true`。
    bool paintsOverChildren() const override;

    /// @brief 在锚点右上角绘制徽标本体。
    /// @param[in,out] context 接收绘制指令的上下文。
    void paintOverChildren(PaintContext& context) override;

    /// @brief 徽标自身永远不作为命中目标，但保留对锚点子树的命中遍历。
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
    // 交给外观实现的输入快照；bounds 由调用方给出（独立绘制或前景层里的徽标矩形）。
    style::BadgeView view(Rect bounds) const;
    // 是否已经挂着锚点内容。
    bool hasAnchor() const noexcept { return !children().empty(); }
    // 公共构造路径的非交互设置。
    void configure() noexcept;

    std::string text_;
    Point offset_;
    // 外观实现（绘制、度量）由当前设计语言包提供，编译期选定；控件只转发。
    std::unique_ptr<style::BadgeVisual> visual_ = style::createBadgeVisual(visualHost());
};

} // namespace jewel
