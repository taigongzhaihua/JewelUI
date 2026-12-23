#pragma once

/// @file
/// @brief 绝对定位容器 `Canvas` 与 `left`/`top` 附加属性。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/panel.hpp>

namespace jewel {

/// @brief 绝对定位容器（设计 05 §5.2）。
///
/// 子元素的槽位是它自己的测量尺寸，放在附加属性 `left`/`top` 指定的偏移处，
/// 画布因此从不拉伸子元素；未设置的偏移量按 0 处理。画布自身的大小取最右或
/// 最下子元素的边界，这使它可以放进 `ScrollViewer`。
///
/// @par 生命周期
/// 子元素由面板的子元素列表持有；画布只保存附加属性，不额外引用子元素。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Canvas : public Panel {
public:
    /// @brief 构造空画布。
    Canvas() noexcept = default;

    /// @brief 在指定调度器上构造空画布。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Canvas(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Canvas` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Canvas>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Canvas)

    /// @brief 声明式定位：把 `child` 放在画布内的 `left`/`top` 处。
    ///
    /// 效果与下面的附加属性相同，但可以直接用在 `children({...})` 中。
    /// @param child 待放置的子元素。
    /// @param left 水平偏移，单位 DIP。
    /// @param top 垂直偏移，单位 DIP。
    /// @return 带附加属性的子元素，便于继续链式调用。
    static Element place(Element child, float left, float top);

    /// @brief 设置子元素在画布内的水平附加偏移。
    /// @param[in,out] child 目标子元素，附加属性写入它的属性表。
    /// @param value 偏移量，单位 DIP；未设置时为 0。
    static void left(Widget& child, float value);

    /// @brief 设置子元素在画布内的垂直附加偏移。
    /// @param[in,out] child 目标子元素，附加属性写入它的属性表。
    /// @param value 偏移量，单位 DIP；未设置时为 0。
    static void top(Widget& child, float value);

    /// @brief 读取子元素的水平附加偏移。
    /// @param[in] child 目标子元素。
    /// @return 偏移量，单位 DIP；未设置时为 0。
    static float left(const Widget& child);

    /// @brief 读取子元素的垂直附加偏移。
    /// @param[in] child 目标子元素。
    /// @return 偏移量，单位 DIP；未设置时为 0。
    static float top(const Widget& child);

    /// @brief Canvas 子项的 Left 附加属性。
    static inline const AttachedProperty<float> LeftProperty{"Canvas.Left", 0.0f, Invalidation::Measure};
    /// @brief Canvas 子项的 Top 附加属性。
    static inline const AttachedProperty<float> TopProperty{"Canvas.Top", 0.0f, Invalidation::Measure};

    static inline constexpr auto& Left = LeftProperty; ///< 子项横向位置。
    static inline constexpr auto& Top = TopProperty;   ///< 子项纵向位置。

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
};

} // namespace jewel
