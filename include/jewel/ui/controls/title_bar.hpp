#pragma once

/// @file
/// @brief 窗口标题栏 `TitleBar`：无系统标题栏窗口的自绘标题栏与窗口按钮。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/frame_clock.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>

namespace jewel {

/// @brief 窗口标题栏控件（设计 05 §7.1.21）：可拖动的标题区与最小化/最大化/关闭按钮。
///
/// 放在 `WindowMode::TitleBarless` 窗口内容的最上方，取代系统标题栏。外观——背景、
/// 标题文字、底部分隔线与系统按钮图标——全归设计包（`TitleBarVisual`），控件负责
/// 命中、悬停、按下与把动作转给所在窗口。
///
/// @par 宿主
/// 通过 `rootWindow()` 自动找到所在窗口：标题区左键按下拖动窗口（`Window::drag()`），
/// 双击切换最大化/还原（`Window::toggleMaximize()`），右键弹出系统菜单
/// （`Window::showSystemMenu()`）；最小化/最大化/关闭按钮分别调用
/// `Window::minimize()`、`Window::toggleMaximize()` 与 `Window::close()`。不在窗口里
/// 或窗口尚未显示时这些动作安全地无效果。
///
/// @par 标题
/// 自身标题为空时跟随所在窗口的 `Window::title()`；设置了 `title()` 则以自身为准。
/// 窗口最大化与还原时按钮图标自动切换（`TitleBarVisual` 按 `view.maximized` 选图标）。
///
/// @par 交互
/// 标题栏不进入 Tab 焦点链（与系统标题栏的按钮一致），通过指针操作；按钮之外的
/// 整条区域都是拖拽区。禁用时按钮不响应指针并变淡。
///
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API TitleBar : public Control {
public:
    /// @brief 构造空标题栏（标题跟随所在窗口）。
    TitleBar();

    /// @brief 以固定标题构造标题栏。
    /// @param[in] title 标题文字，UTF-8 编码；空字符串表示跟随所在窗口的标题。
    explicit TitleBar(std::string title);

    /// @brief 在指定调度器上构造空标题栏。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit TitleBar(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `TitleBar` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<TitleBar>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(TitleBar)

    /// @brief 设置标题栏自身的标题。
    /// @param[in] value 标题文字，UTF-8 编码；空字符串表示跟随所在窗口的标题。
    /// @return 自身引用，便于链式调用。
    TitleBar& title(std::string value);

    /// @brief 当前标题栏自身的标题。
    /// @return 标题的引用；未设置时为空（绘制时跟随所在窗口的标题）。
    const std::string& title() const noexcept { return title_; }

    /// @brief 设置标题左侧的应用图标。
    /// @param[in] value 矢量文档；空文档表示不显示图标并收回占用的宽度。
    /// @return 自身引用，便于链式调用。
    TitleBar& icon(SvgDocument value);

    /// @brief 当前应用图标。
    /// @return 图标文档的引用；未设置时为空文档。
    const SvgDocument& icon() const noexcept { return icon_; }

    /// @brief 设置是否显示最小化按钮。
    /// @param[in] value 为真时显示；默认显示。
    /// @return 自身引用，便于链式调用。
    TitleBar& showMinimize(bool value);

    /// @brief 是否显示最小化按钮。
    /// @return 显示时为 `true`。
    bool showMinimize() const noexcept { return showMinimize_; }

    /// @brief 设置是否显示最大化/还原按钮。
    /// @param[in] value 为真时显示；默认显示。
    /// @return 自身引用，便于链式调用。
    TitleBar& showMaximize(bool value);

    /// @brief 是否显示最大化/还原按钮。
    /// @return 显示时为 `true`。
    bool showMaximize() const noexcept { return showMaximize_; }

    /// @brief 设置是否显示关闭按钮。
    /// @param[in] value 为真时显示；默认显示。
    /// @return 自身引用，便于链式调用。
    TitleBar& showClose(bool value);

    /// @brief 是否显示关闭按钮。
    /// @return 显示时为 `true`。
    bool showClose() const noexcept { return showClose_; }

    /// @brief 当前指针悬停的系统按钮。
    /// @return 悬停的按钮；没有悬停时为 `TitleBarButton::None`。
    style::TitleBarButton hoveredButton() const noexcept { return hovered_; }

    /// @brief 当前指针按下的系统按钮。
    /// @return 按下中的按钮；没有按下时为 `TitleBarButton::None`。
    style::TitleBarButton pressedButton() const noexcept { return pressed_; }

private:
    void initialize();
    std::string titleValue() const { return title_; }
    SvgDocument iconValue() const { return icon_; }
    bool showMinimizeValue() const { return showMinimize_; }
    bool showMaximizeValue() const { return showMaximize_; }
    bool showCloseValue() const { return showClose_; }

    void writeTitle(std::string value);
    void writeIcon(SvgDocument value);
    void writeShowMinimize(bool value);
    void writeShowMaximize(bool value);
    void writeShowClose(bool value);

public:
    // 属性标识（设计 05 §3.4）。

    /// @brief 属性标识：标题栏自身的标题。
    ///
    /// 写入该键会重新测量与重绘——标题参与标题栏的自然宽度。
    /// @param Title 名称实参 `"TitleBar.Title"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"TitleBar.Title"` 为名的属性标识。
    static inline const PropertyDescriptor<std::string> TitleProperty =
        detail::makeProperty<std::string, TitleBar, &TitleBar::writeTitle,
                             &TitleBar::titleValue>("TitleBar.Title", Invalidation::Measure);

    /// @brief 属性标识：标题左侧的应用图标。
    ///
    /// 图标参与标题栏的自然宽度，写入会重新测量与重绘。
    static inline const PropertyDescriptor<SvgDocument> IconProperty =
        detail::makeProperty<SvgDocument, TitleBar, &TitleBar::writeIcon,
                             &TitleBar::iconValue>("TitleBar.Icon", Invalidation::Measure);

    /// @brief 属性标识：是否显示最小化按钮。
    /// @param ShowMinimize 名称实参 `"TitleBar.ShowMinimize"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"TitleBar.ShowMinimize"` 为名的属性标识。
    static inline const PropertyDescriptor<bool> ShowMinimizeProperty =
        detail::makeProperty<bool, TitleBar, &TitleBar::writeShowMinimize,
                             &TitleBar::showMinimizeValue>("TitleBar.ShowMinimize",
                                                          Invalidation::Measure);

    /// @brief 属性标识：是否显示最大化/还原按钮。
    /// @param ShowMaximize 名称实参 `"TitleBar.ShowMaximize"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"TitleBar.ShowMaximize"` 为名的属性标识。
    static inline const PropertyDescriptor<bool> ShowMaximizeProperty =
        detail::makeProperty<bool, TitleBar, &TitleBar::writeShowMaximize,
                             &TitleBar::showMaximizeValue>("TitleBar.ShowMaximize",
                                                          Invalidation::Measure);

    /// @brief 属性标识：是否显示关闭按钮。
    /// @param ShowClose 名称实参 `"TitleBar.ShowClose"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"TitleBar.ShowClose"` 为名的属性标识。
    static inline const PropertyDescriptor<bool> ShowCloseProperty =
        detail::makeProperty<bool, TitleBar, &TitleBar::writeShowClose,
                             &TitleBar::showCloseValue>("TitleBar.ShowClose",
                                                       Invalidation::Measure);

protected:
    /// @brief 让外观实现给出标题栏的期望尺寸。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 绘制标题栏：背景、标题、分隔线与系统按钮都由外观实现负责。
    /// @param[in,out] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 指针：标题区拖动/双击/系统菜单，按钮悬停与点击。
    /// @param[in,out] args 指针事件。
    void onPointerEvent(PointerEventArgs& args) override;

    /// @brief 禁用状态变化时清掉悬停与按下态。
    /// @param[in] enabled 新的可用状态。
    void onEnabledChanged(bool enabled) override;

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    static constexpr std::chrono::milliseconds kDoubleClickTime{500};
    static constexpr float kDoubleClickSlop = 4.0f;

    // 交给外观实现的输入快照；每次需要时按当前状态现做。
    style::TitleBarView view() const;
    // 指针位置命中的系统按钮（不在任何按钮上时为 `None`）。
    style::TitleBarButton targetAt(Point point) const;
    // 更新悬停按钮：变了才通知外观并重画。
    void setHovered(style::TitleBarButton target);
    // 把当前状态交给外观实现（过渡由它按差异起）。
    void syncVisual();
    // 激活某个系统按钮。
    void activate(style::TitleBarButton target);
    // 标题区左键按下：双击切换最大化，否则交给系统拖动。
    void handleCaptionLeftDown(PointerEventArgs& args);
    // 标题区右键按下：弹出系统菜单。
    void handleCaptionRightDown(PointerEventArgs& args);

    std::string title_;
    SvgDocument icon_;
    bool showMinimize_ = true;
    bool showMaximize_ = true;
    bool showClose_ = true;
    style::TitleBarButton hovered_ = style::TitleBarButton::None;
    style::TitleBarButton pressed_ = style::TitleBarButton::None;
    bool lastClickValid_ = false;
    FrameTimePoint lastClickTime_{};
    Point lastClickPosition_{};
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    detail::VisualSlot<style::createTitleBarVisual> visual_{visualHost()};
};

} // namespace jewel
