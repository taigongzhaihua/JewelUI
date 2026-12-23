#pragma once

/// @file
/// @brief 滚动视口 `ScrollViewer`：正文容器 + 两根 `ScrollBar` 的组合控件。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <cstdint>
#include <optional>
#include <string_view>

namespace jewel {

/// @brief 某根滚动条；由 `ScrollViewer` 的默认模板创建，不直接对用户暴露。
class ScrollBar;
/// @brief 正文容器；偏移与裁剪的持有者，作为内容的 `PART_Content`。
class ScrollContentPresenter;

/// @brief 某一轴是否滚动以及滚动条如何显示（设计 05 §5.2）。
enum class ScrollBarVisibility : std::uint8_t {
    Disabled, ///< 该轴不滚动，内容按视口尺寸测量。
    Hidden,   ///< 该轴可滚动，但不显示滚动条。
    Auto,     ///< 仅当内容溢出时显示滚动条。
    Visible   ///< 滚动条始终显示。
};

/// @brief 滚动视口：正文容器加两根滚动条的组合控件。
///
/// 自己不算偏移、不画滚动条，只负责三件事：
/// - 展开默认模板：`ScrollContentPresenter`（正文，同时是内容的 `PART_Content`）
///   与两根 `ScrollBar` 摆进一个网格；
/// - 按可见性策略决定两根条的存在与可滚轴，并把视口/内容尺寸接到条的值域上；
/// - 滚轮、方向键、翻页键与 Home/End 的语义，逐次换算成偏移；`smoothScrolling()` 打开时
///   这些入口把偏移缓动到目标（框架能力，主题只提供时长与曲线）。
///
/// 偏移是唯一真源，它住在正文容器里（`ScrollContentPresenter::scrollOffset()`）：
/// 拖动滚动条只是把条的值换算成一次 `scrollTo`，条自己不知道内容在哪。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；内容通过 `content(Element)`/`content(Ref<Widget>)` 附上，模板展开后
/// 落在正文容器里。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API ScrollViewer : public ContentControl {
public:
    /// @brief 模板部件：垂直滚动条。
    static constexpr std::string_view kVerticalBarPart = "PART_VerticalScrollBar";
    /// @brief 模板部件：水平滚动条。
    static constexpr std::string_view kHorizontalBarPart = "PART_HorizontalScrollBar";

    /// @brief 构造滚动视口，两轴可见性均为 `Auto`，可获焦。
    ScrollViewer();

    /// @brief 在指定调度器上构造滚动视口。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit ScrollViewer(Dispatcher& dispatcher);

    /// @brief 销毁滚动视口。
    ~ScrollViewer() override;

    /// @brief 该类型的运行时标识。
    /// @return `ScrollViewer` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<ScrollViewer>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(ScrollViewer)

    /// @brief 设置垂直轴的滚动条可见性。
    /// @param value 可见性；默认 `ScrollBarVisibility::Auto`。
    /// @return 自身引用，便于链式调用。
    ScrollViewer& verticalScrollBarVisibility(ScrollBarVisibility value);

    /// @brief 设置水平轴的滚动条可见性。
    /// @param value 可见性；默认 `ScrollBarVisibility::Auto`。
    /// @return 自身引用，便于链式调用。
    ScrollViewer& horizontalScrollBarVisibility(ScrollBarVisibility value);

    /// @brief 设置滚动条厚度。
    ///
    /// 厚度为 0 时隐藏滑块，但滚动仍然可用。
    /// @param value 厚度，单位 DIP；负值与非有限值按 0 处理。
    /// @return 自身引用，便于链式调用。
    ScrollViewer& scrollBarThickness(float value);

    /// @brief 设置滚动条滑块的画刷。
    /// @param value 画刷；默认由设计语言包决定。
    /// @return 自身引用，便于链式调用。
    ScrollViewer& scrollBarBrush(Brush value);

    /// @brief 开关平滑滚动。
    ///
    /// 平滑滚动是框架能力，不属于设计包：滚轮、键盘与轨道翻页把偏移缓动到目标，
    /// 拖动滑块与 `scrollTo()` 这类需要 1:1 跟手的入口始终直接落位。时长与曲线取自主题的
    /// `StandardDecelerate` 动效 token，因此主题关掉动效时自然退化成即时滚动。
    /// @param value `true` 表示缓动；默认 `true`。
    /// @return 自身引用，便于链式调用。
    ScrollViewer& smoothScrolling(bool value);

    /// @brief 垂直轴的滚动条可见性。
    /// @return 可见性；默认 `ScrollBarVisibility::Auto`。
    ScrollBarVisibility verticalScrollBarVisibility() const noexcept { return verticalVisibility_; }

    /// @brief 水平轴的滚动条可见性。
    /// @return 可见性；默认 `ScrollBarVisibility::Auto`。
    ScrollBarVisibility horizontalScrollBarVisibility() const noexcept {
        return horizontalVisibility_;
    }

    /// @brief 滚动条厚度。
    /// @return 厚度，单位 DIP；未显式设置时取自设计包。
    float scrollBarThickness() const noexcept;

    /// @brief 滚动条滑块画刷。
    /// @return 画刷的引用。
    const Brush& scrollBarBrush() const noexcept { return scrollBarBrush_; }

    /// @brief 是否启用平滑滚动。
    /// @return 启用时为 `true`；默认 `true`。
    bool smoothScrolling() const noexcept { return smoothScrolling_; }

    /// @brief 把视图移动到指定偏移。
    ///
    /// 偏移量会被限制在可滚动范围内。
    /// @param offset 目标偏移，单位 DIP，原点在内容左上角。
    void scrollTo(Point offset);

    /// @brief 在当前偏移上累加增量。
    ///
    /// 结果同样被限制在可滚动范围内。
    /// @param delta 增量，单位 DIP。
    void scrollBy(Point delta);

    /// @brief 当前滚动偏移。
    /// @return 偏移量，单位 DIP，原点在内容左上角。
    Point scrollOffset() const noexcept;

    /// @brief 内容期望的尺寸。
    /// @return 尺寸，单位 DIP，不含滚动条。
    Size scrollExtent() const noexcept;

    /// @brief 内容的可见部分。
    /// @return 尺寸，单位 DIP，不含滚动条。
    Size viewport() const noexcept;

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
    void onPointerEvent(PointerEventArgs& args) override;
    void onKeyEvent(KeyEventArgs& args) override;
    /// @brief 焦点移到内容里的控件时把那一块滚进视口。
    ///
    /// 键盘在列表里漫游（`List` 的方向键）会绕过指针，被选中的项可能在视口之外；
    /// 没有这一步，焦点环会"跑到看不见的地方"。
    /// @param[in] args 焦点事件参数；`source` 是获得或失去焦点的控件。
    void onFocusChanged(FocusEventArgs& args) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    /// @brief 默认视觉树：正文容器加两根滚动条。
    /// @return 模板；正文容器带 `PART_Content`，因此内容会被协调器投进它。
    ControlTemplate buildDefaultTemplate() const override;
    /// @brief 模板展开后接线：解析部件、定方向、挂值回调。
    void onApplyTemplate() override;

    /// @brief 滚动使偏移变化时调用。
    ///
    /// 默认实现什么也不做；虚拟化容器重写它以刷新可见条目。
    /// @param previous 变化前的偏移，单位 DIP。
    /// @param current 变化后的偏移，单位 DIP。
    virtual void onScrollChanged(Point previous, Point current);

private:
    // 需要正文容器时确保模板已展开。
    void ensureParts();
    // 把可见性策略、厚度与画刷推给部件。
    void updateParts();
    // 把正文容器的尺寸与偏移写回两根滚动条。
    void syncBars();
    // 滚动条给出的新值：换算成偏移并写回。
    void applyBarValue(bool vertical, float value);
    // 把目标偏移交给正文容器（它负责夹取）；真的动了才返回 `true`。
    bool applyScroll(Point target, bool animate);
    // 同上，但以"正在去的目标"为基准累加（滚轮与方向键用）。
    bool applyScrollBy(Point delta, bool animate);
    // 实际生效的滚动条厚度：显式设置优先，否则问设计包。
    float barThickness() const noexcept;
    // 把 `target` 滚进视口：只在它有一部分在外面时才动，滚到刚好露全。
    void bringIntoView(Widget& target);

    // 属性键下方的原始写入函数与按值读取函数：公开 getter 返回引用，
    // 而键的读取函数只能按值返回。
    void writeVerticalVisibility(ScrollBarVisibility value);
    void writeHorizontalVisibility(ScrollBarVisibility value);
    void writeScrollBarThickness(float value);
    void writeScrollBarBrush(Brush value);
    void writeSmoothScrolling(bool value);
    Brush scrollBarBrushValue() const { return scrollBarBrush_; }

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：垂直滚动条可见性。
    ///
    /// 写入该键会触发重新测量。
    /// @param VerticalScrollBarVisibility 名称实参
    ///        `"ScrollViewer.VerticalScrollBarVisibility"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"ScrollViewer.VerticalScrollBarVisibility"` 为名的属性标识。
    static inline const PropertyDescriptor<ScrollBarVisibility> VerticalScrollBarVisibilityProperty =
        detail::makeProperty<ScrollBarVisibility,
                             ScrollViewer,
                             &ScrollViewer::writeVerticalVisibility,
                             &ScrollViewer::verticalScrollBarVisibility>(
            "ScrollViewer.VerticalScrollBarVisibility", Invalidation::Measure);

    /// @brief 属性标识：水平滚动条可见性。
    ///
    /// 写入该键会触发重新测量。
    /// @param HorizontalScrollBarVisibility 名称实参
    ///        `"ScrollViewer.HorizontalScrollBarVisibility"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"ScrollViewer.HorizontalScrollBarVisibility"` 为名的属性标识。
    static inline const PropertyDescriptor<ScrollBarVisibility> HorizontalScrollBarVisibilityProperty =
        detail::makeProperty<ScrollBarVisibility,
                             ScrollViewer,
                             &ScrollViewer::writeHorizontalVisibility,
                             &ScrollViewer::horizontalScrollBarVisibility>(
            "ScrollViewer.HorizontalScrollBarVisibility", Invalidation::Measure);

    /// @brief 属性标识：滚动条厚度。
    ///
    /// 写入该键会触发重新测量。
    /// @param ScrollBarThickness 名称实参 `"ScrollViewer.ScrollBarThickness"` 的末段，
    ///        仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"ScrollViewer.ScrollBarThickness"` 为名的属性标识。
    static inline const PropertyDescriptor<float> ScrollBarThicknessProperty =
        detail::makeProperty<float,
                             ScrollViewer,
                             &ScrollViewer::writeScrollBarThickness,
                             &ScrollViewer::scrollBarThickness>("ScrollViewer.ScrollBarThickness",
                                                                Invalidation::Measure);

    /// @brief 属性标识：滚动条滑块画刷。
    ///
    /// 写入该键只触发重绘。
    /// @param ScrollBarBrush 名称实参 `"ScrollViewer.ScrollBarBrush"` 的末段，仅参与
    ///        标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"ScrollViewer.ScrollBarBrush"` 为名的属性标识。
    static inline const PropertyDescriptor<Brush> ScrollBarBrushProperty =
        detail::makeProperty<Brush,
                             ScrollViewer,
                             &ScrollViewer::writeScrollBarBrush,
                             &ScrollViewer::scrollBarBrushValue>("ScrollViewer.ScrollBarBrush",
                                                                 Invalidation::Paint);

    /// @brief 属性标识：平滑滚动开关。
    ///
    /// 写入该键只影响之后的输入换算，不触发测量或重绘。
    /// @param SmoothScrolling 名称实参 `"ScrollViewer.SmoothScrolling"` 的末段，仅参与
    ///        标识比较。
    /// @param Paint 失效实参：开关本身不改布局，但它会让在播的动画停下。
    /// @return 以 `"ScrollViewer.SmoothScrolling"` 为名的属性标识。
    static inline const PropertyDescriptor<bool> SmoothScrollingProperty =
        detail::makeProperty<bool,
                             ScrollViewer,
                             &ScrollViewer::writeSmoothScrolling,
                             &ScrollViewer::smoothScrolling>("ScrollViewer.SmoothScrolling",
                                                             Invalidation::Paint);

private:
    ScrollBarVisibility verticalVisibility_ = ScrollBarVisibility::Auto;
    ScrollBarVisibility horizontalVisibility_ = ScrollBarVisibility::Auto;
    // 空表示由设计包决定；显式设置才存下来。
    std::optional<float> scrollBarThickness_;
    Brush scrollBarBrush_;
    bool smoothScrolling_ = true;
    // 上一次报告给虚拟化挂点的偏移：动画与即时滚动都从这里统一发通知。
    Point reportedOffset_;
    // 模板展开后的部件；不在模板里时为空。
    ScrollContentPresenter* presenter_ = nullptr;
    ScrollBar* verticalBar_ = nullptr;
    ScrollBar* horizontalBar_ = nullptr;
};

} // namespace jewel
