#pragma once

/// @file
/// @brief 拆分视图 `SplitView`：侧边面板 + 内容区。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/animation_handle.hpp>
#include <jewel/core/export.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 拆分视图的面板显示方式。
///
/// 名字与 WinUI `SplitView.DisplayMode` 同一套语义：`Inline` 类让内容区为面板让位，
/// `Overlay` 类让面板浮在内容区之上；`Compact` 类在收起时保留一条窄栏。
enum class SplitViewMode : std::uint8_t {
    Overlay,        ///< 浮层：只有打开时显示面板，面板盖在内容区上。
    Inline,         ///< 内嵌：打开时面板占一列、内容区相应变窄；收起时不占空间。
    CompactOverlay, ///< 紧凑浮层：收起时保留窄栏，打开时展开并盖在内容区上。
    CompactInline,  ///< 紧凑内嵌：收起时保留窄栏并让内容区让位，打开时展开。
};

/// @brief 面板贴靠的一侧。
enum class SplitViewPanePlacement : std::uint8_t {
    Left,  ///< 面板在左侧（默认）。
    Right, ///< 面板在右侧。
};

/// @brief 拆分视图（设计 05 §7.1.22）：一个可开合的侧边面板 + 内容区。
///
/// `pane()` 与 `content()` 两个元素槽分别承载侧边面板与主内容；面板宽度由模式与
/// 开合状态决定：
///
/// - `Overlay`：收起时宽 0，打开时 `openPaneLength` 盖在内容上，内容始终占满；
/// - `Inline`：收起时宽 0，打开时 `openPaneLength`，内容让出剩余宽度；
/// - `CompactOverlay`：收起时 `compactPaneLength` 盖在内容上，打开同 `Overlay`；
/// - `CompactInline`：收起时 `compactPaneLength`、打开时 `openPaneLength`，内容让位。
///
/// 浮层类模式在面板打开时显示一层 `scrim` 遮罩：点击遮罩或按 `Esc` 收起面板，并通过
/// `onPaneOpenChanged(false)` 通知页面（用户操作才会回调，程序化写入不会）。内嵌类模式
/// 没有遮罩，面板与内容并排。
///
/// @par 面板与内容的挂载
/// 两个槽的元素各自保持挂载：面板收起只把它的宿主折叠（`Visibility::Collapsed`），
/// 不会卸载面板内容；再次打开时页内状态、滚动位置与焦点链都还在。
///
/// @par 开合动画
/// `isPaneOpen` 变化时，面板宽度在收起宽度与 `openPaneLength` 之间按设计包的动效平滑
/// 过渡（打开用 `StandardDecelerate`、收起用 `StandardAccelerate`），浮层遮罩的透明度
/// 同步按进度淡入淡出。`Theme::motionScale() == 0` 或控件还没有动画时钟时直接落到
/// 终值，不产生中间帧。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；面板与内容元素随控件保存，实际控件由内部页面承载件挂载。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API SplitView : public Control {
public:
    /// @brief 面板开合变化回调：参数是新的开合状态。
    ///
    /// 只在用户操作（点击遮罩、按 `Esc`）收起面板后调用；`isPaneOpen()` 等程序化写入
    /// 不回调，与 `List::onActivated()`、`NumberBox::onValueChanged()` 同一语义。
    using PaneOpenHandler = std::function<void(bool)>;

    /// @brief 构造空的拆分视图：默认 `Overlay`、面板收起、面板宽 320、窄栏 48。
    SplitView();

    /// @brief 在指定调度器上构造空的拆分视图。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit SplitView(Dispatcher& dispatcher);

    /// @brief 销毁拆分视图。
    ~SplitView() override;

    /// @brief 该类型的运行时标识。
    /// @return `SplitView` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<SplitView>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(SplitView)

    /// @brief 设置面板显示方式。
    /// @param value 模式；默认 `Overlay`。
    /// @return 自身引用，便于链式调用。
    SplitView& mode(SplitViewMode value);

    /// @brief 当前面板显示方式。
    /// @return 模式。
    SplitViewMode mode() const noexcept { return mode_; }

    /// @brief 设置面板是否打开（程序化写入，不回调）。
    /// @param value 打开时为 `true`。
    /// @return 自身引用，便于链式调用。
    SplitView& isPaneOpen(bool value);

    /// @brief 面板当前是否打开。
    /// @return 打开时为 `true`。
    bool isPaneOpen() const noexcept { return paneOpen_; }

    /// @brief 设置面板打开时的宽度。
    /// @param value 宽度，单位 DIP；负值按 0 处理。
    /// @return 自身引用，便于链式调用。
    SplitView& openPaneLength(float value);

    /// @brief 当前面板打开时的宽度。
    /// @return 宽度，单位 DIP；默认 320。
    float openPaneLength() const noexcept { return openPaneLength_; }

    /// @brief 设置紧凑模式下保留的窄栏宽度。
    /// @param value 宽度，单位 DIP；负值按 0 处理。
    /// @return 自身引用，便于链式调用。
    SplitView& compactPaneLength(float value);

    /// @brief 当前紧凑窄栏宽度。
    /// @return 宽度，单位 DIP；默认 48。
    float compactPaneLength() const noexcept { return compactPaneLength_; }

    /// @brief 设置面板贴靠的一侧。
    /// @param value `Left`（默认）或 `Right`。
    /// @return 自身引用，便于链式调用。
    SplitView& panePlacement(SplitViewPanePlacement value);

    /// @brief 当前面板贴靠的一侧。
    /// @return 贴靠侧。
    SplitViewPanePlacement panePlacement() const noexcept { return panePlacement_; }

    /// @brief 设置浮层模式打开时是否显示遮罩并允许点击/Esc 收起。
    /// @param value 默认 `true`。
    /// @return 自身引用，便于链式调用。
    SplitView& lightDismissEnabled(bool value);

    /// @brief 当前是否启用遮罩式轻触收起。
    /// @return 启用时为 `true`。
    bool lightDismissEnabled() const noexcept { return lightDismissEnabled_; }

    /// @brief 设置面板元素。
    /// @param value 面板根元素；空元素表示空面板。
    /// @return 自身引用，便于链式调用。
    SplitView& pane(Element value);

    /// @brief 当前面板元素。
    /// @return 面板元素的引用。
    const Element& pane() const noexcept { return pane_; }

    /// @brief 设置内容元素。
    /// @param value 内容根元素；空元素表示空内容。
    /// @return 自身引用，便于链式调用。
    SplitView& content(Element value);

    /// @brief 当前内容元素。
    /// @return 内容元素的引用。
    const Element& content() const noexcept { return content_; }

    /// @brief 当前实际显示的面板宽度（按模式与开合状态算出）。
    /// @return 宽度，单位 DIP；面板收起且不保留窄栏时为 0。
    float effectivePaneWidth() const noexcept;

    /// @brief 设置面板开合变化回调（仅用户收起时调用）。
    /// @param handler 回调；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    SplitView& onPaneOpenChanged(PaneOpenHandler handler);

    /// @brief 当前面板开合变化回调。
    /// @return 处理器。
    const PaneOpenHandler& paneOpenChanged() const noexcept { return paneOpenChanged_; }

private:
    void writeMode(SplitViewMode value);
    void writePaneOpen(bool value);
    void writeOpenPaneLength(float value);
    void writeCompactPaneLength(float value);
    void writePanePlacement(SplitViewPanePlacement value);
    void writeLightDismissEnabled(bool value);
    void writePane(Element value);
    void writeContent(Element value);

    SplitViewMode modeValue() const noexcept { return mode_; }
    bool paneOpenValue() const noexcept { return paneOpen_; }
    float openPaneLengthValue() const noexcept { return openPaneLength_; }
    float compactPaneLengthValue() const noexcept { return compactPaneLength_; }
    SplitViewPanePlacement panePlacementValue() const noexcept { return panePlacement_; }
    bool lightDismissValue() const noexcept { return lightDismissEnabled_; }
    Element paneValue() const { return pane_; }
    Element contentValue() const { return content_; }

public:
    /// @brief 属性标识：面板显示方式。
    static inline const PropertyDescriptor<SplitViewMode> ModeProperty =
        detail::makeProperty<SplitViewMode, SplitView, &SplitView::writeMode,
                             &SplitView::modeValue>("SplitView.Mode", Invalidation::Measure);

    /// @brief 属性标识：面板是否打开。
    static inline const PropertyDescriptor<bool> IsPaneOpenProperty =
        detail::makeProperty<bool, SplitView, &SplitView::writePaneOpen,
                             &SplitView::paneOpenValue>("SplitView.IsPaneOpen",
                                                        Invalidation::Measure);

    /// @brief 属性标识：面板打开时的宽度。
    static inline const PropertyDescriptor<float> OpenPaneLengthProperty =
        detail::makeProperty<float, SplitView, &SplitView::writeOpenPaneLength,
                             &SplitView::openPaneLengthValue>("SplitView.OpenPaneLength",
                                                              Invalidation::Measure);

    /// @brief 属性标识：紧凑窄栏宽度。
    static inline const PropertyDescriptor<float> CompactPaneLengthProperty =
        detail::makeProperty<float, SplitView, &SplitView::writeCompactPaneLength,
                             &SplitView::compactPaneLengthValue>("SplitView.CompactPaneLength",
                                                                 Invalidation::Measure);

    /// @brief 属性标识：面板贴靠侧。
    static inline const PropertyDescriptor<SplitViewPanePlacement> PanePlacementProperty =
        detail::makeProperty<SplitViewPanePlacement, SplitView,
                             &SplitView::writePanePlacement,
                             &SplitView::panePlacementValue>("SplitView.PanePlacement",
                                                             Invalidation::Measure);

    /// @brief 属性标识：是否启用遮罩式轻触收起。
    static inline const PropertyDescriptor<bool> LightDismissEnabledProperty =
        detail::makeProperty<bool, SplitView, &SplitView::writeLightDismissEnabled,
                             &SplitView::lightDismissValue>("SplitView.LightDismissEnabled",
                                                            Invalidation::Measure);

    /// @brief 属性标识：面板元素。
    static inline const PropertyDescriptor<Element> PaneProperty =
        detail::makeProperty<Element, SplitView, &SplitView::writePane, &SplitView::paneValue>(
            "SplitView.Pane", Invalidation::Measure);

    /// @brief 属性标识：内容元素。
    static inline const PropertyDescriptor<Element> ContentProperty =
        detail::makeProperty<Element, SplitView, &SplitView::writeContent,
                             &SplitView::contentValue>("SplitView.Content",
                                                       Invalidation::Measure);

protected:
    /// @brief 测量面板与内容，给出拆分视图期望尺寸。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 把面板、遮罩与内容摆进内容盒。
    /// @param[in] finalRect 最终矩形，单位 DIP。
    void arrange(Rect finalRect) override;

    /// @brief 键盘：浮层打开时按 `Esc` 收起面板。
    /// @param[in,out] args 键盘事件参数。
    void onKeyEvent(KeyEventArgs& args) override;

    /// @brief 禁用时让遮罩不再拦截指针，重新启用时恢复。
    /// @param[in] enabled 是否可用。
    void onEnabledChanged(bool enabled) override;

    /// @brief 模板实例化后取回面板宿主、内容宿主与遮罩部件。
    void onApplyTemplate() override;

    /// @brief 默认模板：内容宿主 + 遮罩 + 面板宿主。
    /// @return 控件模板。
    ControlTemplate buildDefaultTemplate() const override;

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

    /// @brief 让回调随元素快照往返。
    /// @return 声明式载荷。
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;

    /// @brief 接收元素快照里的回调。
    /// @param[in] payload 声明式载荷。
    void applyElement(const detail::ElementPayload& payload) override;

private:
    class Impl;

    void init();
    // 用户收起（点遮罩或 Esc）：改状态并通知回调。
    void dismissPaneFromUser();
    // 面板当前宽度：按开合进度在收起宽度与打开宽度之间插值。
    float currentPaneWidth() const noexcept;
    // 启动或打断面板开合动画，把进度推向目标状态。
    void animatePaneProgress();
    // 动画进度变化：同步宿主可见性、遮罩透明度并重新布局。
    void onPaneProgressChanged();
    // 同步面板/遮罩宿主的可见性与命中，并在面板收起时清掉其中的焦点。
    void syncVisualState();
    // 面板/内容/模式变化后让布局与面板外观都失效。
    void invalidatePresentation();

    SplitViewMode mode_ = SplitViewMode::Overlay;
    bool paneOpen_ = false;
    float openPaneLength_ = 320.0f;
    float compactPaneLength_ = 48.0f;
    SplitViewPanePlacement panePlacement_ = SplitViewPanePlacement::Left;
    bool lightDismissEnabled_ = true;
    Element pane_;
    Element content_;
    PaneOpenHandler paneOpenChanged_;
    std::unique_ptr<Impl> impl_;
    // 面板开合进度：0 收起、1 打开；驱动宽度插值与遮罩淡入淡出。
    anim::AnimatedValue<float> paneProgress_{0.0f};
    anim::AnimationHandle paneAnimation_;
};

} // namespace jewel
