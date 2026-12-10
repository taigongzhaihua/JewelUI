#pragma once

/// @file
/// @brief 滚动视口 `ScrollViewer`、滚动条可见性 `ScrollBarVisibility` 与滚动接入点。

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
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_key.hpp>

#include <cstdint>
#include <optional>

namespace jewel {

/// @brief 某一轴是否滚动以及滚动条如何显示（设计 05 §5.2）。
enum class ScrollBarVisibility : std::uint8_t {
    Disabled, ///< 该轴不滚动，内容按视口尺寸测量。
    Hidden,   ///< 该轴可滚动，但不显示滚动条。
    Auto,     ///< 仅当内容溢出时显示滚动条。
    Visible   ///< 滚动条始终显示。
};

/// @brief 围绕单块内容的滚动视口。
///
/// 内容沿可滚动轴以无界约束测量，因此可以大于视口；视口裁剪内容并按
/// `scrollOffset()` 平移。滚轮、方向键、翻页键与 Home/End 键都会滚动，偏移量始终
/// 被限制在可滚动范围内，调用方无法滚过内容边界。
///
/// 虚拟化通过 `viewport()`/`scrollExtent()`/`scrollOffset()` 与
/// `onScrollChanged()` 接入：视口内的数据驱动容器查询可见范围，而不是实例化每个
/// 条目（M5）。
///
/// 滚动条外观是临时实现：每轴一个滑块，用 `scrollBarBrush()` 绘制。设计语言在
/// M4 用模板部件与主题令牌替换它们。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；通过 `content(Ref<Widget>)` 附上的内容控件由滚动器管理，
/// 元素内容留给协调器挂载。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API ScrollViewer : public ContentControl {
public:
    /// @brief 构造滚动视口，两轴可见性均为 `Auto`，可获焦并裁剪子元素。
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
    /// 厚度为 0 时隐藏滚动条，但滚动仍然可用。
    /// @param value 厚度，单位 DIP；负值与非有限值按 0 处理。
    /// @return 自身引用，便于链式调用。
    ScrollViewer& scrollBarThickness(float value);

    /// @brief 设置滚动条滑块的画刷。
    /// @param value 画刷；默认是半透明灰色实色画刷。
    /// @return 自身引用，便于链式调用。
    ScrollViewer& scrollBarBrush(Brush value);

    /// @brief 垂直轴的滚动条可见性。
    /// @return 可见性；默认 `ScrollBarVisibility::Auto`。
    ScrollBarVisibility verticalScrollBarVisibility() const noexcept { return verticalVisibility_; }

    /// @brief 水平轴的滚动条可见性。
    /// @return 可见性；默认 `ScrollBarVisibility::Auto`。
    ScrollBarVisibility horizontalScrollBarVisibility() const noexcept {
        return horizontalVisibility_;
    }

    /// @brief 滚动条厚度。
    /// @return 厚度，单位 DIP；默认 8。
    float scrollBarThickness() const noexcept { return barThickness(); }

    /// @brief 滚动条滑块画刷。
    /// @return 画刷的引用；默认是半透明灰色实色画刷。
    const Brush& scrollBarBrush() const noexcept { return scrollBarBrush_; }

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
    Point scrollOffset() const noexcept { return offset_; }

    /// @brief 内容期望的尺寸。
    /// @return 尺寸，单位 DIP，不含滚动条。
    Size scrollExtent() const noexcept { return extent_; }

    /// @brief 内容的可见部分。
    /// @return 尺寸，单位 DIP，不含滚动条。
    Size viewport() const noexcept { return viewport_; }

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
    void paint(PaintContext& context) override;
    void onPointerEvent(PointerEventArgs& args) override;
    void onKeyEvent(KeyEventArgs& args) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    /// @brief 内容变化后的回调。
    ///
    /// 滚动器自己挂载内容：通过 `content(Ref<Widget>)` 附上的控件在这里成为子
    /// 元素，元素内容留给协调器。
    void onContentChanged() override;

    /// @brief 滚动使偏移变化时调用。
    ///
    /// 默认实现什么也不做；虚拟化容器重写它以刷新可见条目。
    /// @param previous 变化前的偏移，单位 DIP。
    /// @param current 变化后的偏移，单位 DIP。
    virtual void onScrollChanged(Point previous, Point current);

private:
    struct BarLayout {
        bool vertical = false;
        bool horizontal = false;
        Size viewport; ///< 可见内容区域，已扣除滚动条。
    };

    // 为 `inner`（内边距盒）与内容尺寸解析哪些滚动条显示；滚动条会占用另一轴的
    // 空间，所以需要迭代。
    BarLayout resolveBars(Size inner) const;
    // 按当前内容尺寸与视口限制偏移量。
    Point clamped(Point offset) const;
    bool canScrollVertically() const noexcept;
    bool canScrollHorizontally() const noexcept;
    // 应用限制后的偏移；变化时返回 `true`。
    bool applyOffset(Point value);
    // 平滑滚动：把偏移从当前值动到 `target`；已经在那儿或正在去同一个终点时返回 `false`。
    bool scrollSmoothly(Point target);
    // 停下正在播的平滑滚动（抓住滑块时要先接管，否则两者会互相拉扯）。
    void stopSmoothScroll();
    // 平滑滚动的锚定变量：值变化时把偏移插值到目标，并重排。
    anim::AnimatedValue<float> makeScrollAnimation();
    // 交给外观实现的输入快照。
    style::ScrollViewerView view() const;
    // 实际生效的滚动条厚度：显式设置优先，否则问设计包。
    float barThickness() const noexcept;

    // 属性键下方的原始写入函数与按值读取函数：公开 getter 返回引用，
    // 而键的读取函数只能按值返回。
    void writeVerticalVisibility(ScrollBarVisibility value);
    void writeHorizontalVisibility(ScrollBarVisibility value);
    void writeScrollBarThickness(float value);
    void writeScrollBarBrush(Brush value);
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
    static inline const PropertyKey<ScrollBarVisibility> VerticalScrollBarVisibilityKey =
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
    static inline const PropertyKey<ScrollBarVisibility> HorizontalScrollBarVisibilityKey =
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
    static inline const PropertyKey<float> ScrollBarThicknessKey =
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
    static inline const PropertyKey<Brush> ScrollBarBrushKey =
        detail::makeProperty<Brush,
                             ScrollViewer,
                             &ScrollViewer::writeScrollBarBrush,
                             &ScrollViewer::scrollBarBrushValue>("ScrollViewer.ScrollBarBrush",
                                                                 Invalidation::Paint);

private:
    ScrollBarVisibility verticalVisibility_ = ScrollBarVisibility::Auto;
    ScrollBarVisibility horizontalVisibility_ = ScrollBarVisibility::Auto;
    // 空表示由设计包决定；显式设置才存下来。
    std::optional<float> scrollBarThickness_;
    // 正在拖的滚动条：无、垂直或水平。
    enum class BarAxis : std::uint8_t { None, Vertical, Horizontal };
    BarAxis dragAxis_ = BarAxis::None;
    // 拖动起点：指针位置、当时的偏移，以及"指针 1 DIP 对应内容多少 DIP"。
    Point dragPointer_{};
    Point dragOffset_{};
    float dragScale_ = 0.0f;
    // 平滑滚动：偏移从 `smoothFrom_` 插值到 `smoothTo_`，进度在 `smooth_` 里。
    Point smoothFrom_{};
    Point smoothTo_{};
    anim::AnimatedValue<float> smooth_ = makeScrollAnimation();
    Brush scrollBarBrush_;
    // 外观实现（滚动条的形状与颜色）由当前设计语言包提供，编译期选定。
    std::unique_ptr<style::ScrollViewerVisual> visual_ =
        style::createScrollViewerVisual(visualHost());

    // 最近一次布局的状态，供访问器与输入处理器读取。
    Point offset_;
    Size extent_;
    Size viewport_;
    BarLayout bars_;
};

} // namespace jewel
