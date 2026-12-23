#pragma once

/// @file
/// @brief 提示条服务 `TooltipService`：附加属性配置、触发条件与全局显示调度。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/frame_clock.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/popup.hpp>
#include <jewel/ui/widget.hpp>

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace jewel {

/// @brief 前向声明内部访问入口；测试与内部代码经它调用窗口接入钩子。
namespace detail {
/// @brief 提示条服务与窗口之间的内部友元访问入口。
class TooltipAccess;
} // namespace detail

/// @brief 前向声明窗口类型；服务按窗口维护提示条的计时与展示状态。
class Window;

/// @brief 前向声明控件类型；提示条挂在控件的附加属性上。
class Widget;

/// @brief 提示条的触发条件（位掩码）。
enum class TooltipTrigger : std::uint8_t {
    Hover = 0x1,        ///< 指针悬停触发。
    Focus = 0x2,        ///< 键盘焦点触发。
    HoverOrFocus = 0x3, ///< 悬停或焦点任一满足即触发。
};

/// @brief 单个控件上的提示条配置（设计 05 §7.1.18）。
///
/// 通常在元素上按需声明附加属性；需要批量写入全部配置时使用 `TooltipService::attach()`。
/// 文字为空时不显示提示条。
struct TooltipOptions {
    std::string text;                              ///< 提示文字，UTF-8 编码；空串表示没有提示。
    PopupPlacement placement = PopupPlacement::Below; ///< 相对锚点的首选方向。
    TooltipTrigger trigger = TooltipTrigger::Hover;   ///< 显示触发条件。
    std::chrono::milliseconds showDelay{600};      ///< 触发后多久显示；0 表示立即显示。
    std::chrono::milliseconds duration{0};         ///< 显示后多久自动收起；0 表示一直显示。
    float gap = 6.0f;                              ///< 与锚点控件的间距，单位 DIP。
    bool constrainToOwner = false;                 ///< 限制在归属窗口客户区内摆放。
};

/// @brief 提示条服务：按附加属性显示提示条，统一管理悬停/焦点触发、计时与浮层。
///
/// `Application::tooltipService()` 提供应用级实例，窗口把悬停、焦点与输入事件转给它；
/// 同一时刻只显示一条提示条。提示文字与显示参数来自控件的附加属性
/// （`TooltipService::TextProperty` 等）或兼容的 `Widget::tooltip()`：
///
/// @code{.cpp}
/// Element button = Element(Button("删除"))
///     .withProperty(TooltipService::TextProperty, std::string("删除所选项目"))
///     .withProperty(TooltipService::PlacementProperty, PopupPlacement::Above);
/// @endcode
///
/// @par 计时与触发
/// 悬停/焦点变化时先等 `showDelay()`，到点显示；指针按下、滚轮、按键、打开菜单或
/// 对话框时立即收起，并抑制同一控件在悬停/焦点离开前再次显示。`duration()` 大于 0 时
/// 显示到点后自动收起。显示过渡与外观由设计包的 `TooltipVisual` 负责。
///
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API TooltipService {
public:
    /// @brief 默认的悬停显示延迟（600 毫秒）。
    static constexpr std::chrono::milliseconds kDefaultShowDelay{600};

    /// @brief 默认的浮层与锚点间距（6 DIP）。
    static constexpr float kDefaultGap = 6.0f;

    /// @brief 构造空服务。
    TooltipService();

    /// @brief 销毁服务；仍绑定的窗口会被解除绑定并收起提示条。
    ~TooltipService();

    /// @brief 禁止复制：服务独占计时与展示状态。
    TooltipService(const TooltipService&) = delete;

    /// @brief 禁止复制赋值：服务独占计时与展示状态。
    TooltipService& operator=(const TooltipService&) = delete;

    /// @brief TooltipService 的 Text 附加属性。
    static inline const AttachedProperty<std::string> TextProperty{
        "TooltipService.Text", {}, Invalidation::None};
    /// @brief TooltipService 的 Placement 附加属性。
    static inline const AttachedProperty<PopupPlacement> PlacementProperty{
        "TooltipService.Placement", PopupPlacement::Below, Invalidation::None};
    /// @brief TooltipService 的 Trigger 附加属性。
    static inline const AttachedProperty<TooltipTrigger> TriggerProperty{
        "TooltipService.Trigger", TooltipTrigger::Hover, Invalidation::None};
    /// @brief TooltipService 的 ShowDelay 附加属性。
    static inline const AttachedProperty<std::chrono::milliseconds> ShowDelayProperty{
        "TooltipService.ShowDelay", kDefaultShowDelay, Invalidation::None};
    /// @brief TooltipService 的 Duration 附加属性。
    static inline const AttachedProperty<std::chrono::milliseconds> DurationProperty{
        "TooltipService.Duration", {}, Invalidation::None};
    /// @brief TooltipService 的 Gap 附加属性。
    static inline const AttachedProperty<float> GapProperty{
        "TooltipService.Gap", kDefaultGap, Invalidation::None};
    /// @brief TooltipService 的 ConstrainToOwner 附加属性。
    static inline const AttachedProperty<bool> ConstrainToOwnerProperty{
        "TooltipService.ConstrainToOwner", false, Invalidation::None};

    static inline constexpr auto& Text = TextProperty;                         ///< 提示文字。
    static inline constexpr auto& Placement = PlacementProperty;               ///< 提示位置。
    static inline constexpr auto& Trigger = TriggerProperty;                   ///< 触发方式。
    static inline constexpr auto& ShowDelay = ShowDelayProperty;               ///< 显示延迟。
    static inline constexpr auto& Duration = DurationProperty;                 ///< 显示时长。
    static inline constexpr auto& Gap = GapProperty;                           ///< 锚点间距。
    static inline constexpr auto& ConstrainToOwner = ConstrainToOwnerProperty; ///< 限制在窗口内。

    /// @brief 给元素附加一份提示条配置。
    /// @param[in] child 目标元素。
    /// @param[in] options 提示条配置。
    /// @return 携带附加属性的新元素。
    static Element attach(Element child, const TooltipOptions& options);

    /// @brief 把一份提示条配置写进已挂载控件。
    /// @param[in,out] widget 目标控件。
    /// @param[in] options 提示条配置。
    static void attach(Widget& widget, const TooltipOptions& options);

    /// @brief 读取控件自身声明的提示条配置。
    ///
    /// 附加属性优先，缺省时回退到 `Widget::tooltip()` 文字与默认参数。
    /// @param[in] widget 目标控件。
    /// @return 解析后的配置；没有提示文字时 `text` 为空。
    static TooltipOptions optionsOf(const Widget& widget);

    /// @brief 手动显示一条提示条（不受悬停/焦点触发限制）。
    ///
    /// 同一时刻只保留一条；已有提示条会被立即收起。`options.duration` 大于 0 时到点
    /// 自动收起，否则保持到 `hide()`、`dismiss()` 或窗口隐藏/关闭。
    /// @param[in] window 所属窗口；必须尚未关闭。
    /// @param[in] anchor 锚点控件，必须属于该窗口。
    /// @param[in] options 提示条配置；文字为空时不显示。
    void show(Window& window, Widget& anchor, TooltipOptions options);

    /// @brief 收起某窗口正在显示或等待显示的提示条。
    /// @param[in] window 目标窗口。
    void hide(Window& window);

    /// @brief 收起所有窗口正在显示或等待显示的提示条。
    void hideAll();

    /// @brief 收起某窗口的提示条并抑制当前锚点再次弹出。
    ///
    /// 指针按下、滚轮、按键与打开菜单/对话框时由窗口调用；同一锚点要等到悬停或焦点
    /// 离开之后才会再次显示。
    /// @param[in] window 目标窗口。
    void dismiss(Window& window);

    /// @brief 某窗口当前是否显示着提示条。
    /// @param[in] window 目标窗口。
    /// @return 有正在显示的提示条时为 `true`。
    bool isShowing(const Window& window) const noexcept;

    /// @brief 某窗口正在显示（或等待显示）的提示条配置。
    /// @param[in] window 目标窗口。
    /// @return 配置指针；没有提示条时为空，不持有所有权。
    const TooltipOptions* currentOptions(const Window& window) const noexcept;

    /// @brief 推进所有窗口的计时。
    ///
    /// 由窗口的帧循环与输入事件自动调用；独立宿主也可以自行节拍调用。
    /// @param[in] now 当前单调时间。
    void tick(FrameTimePoint now = FrameClock::now());

private:
    friend class Window;
    friend class detail::TooltipAccess;

    void tickWindow(Window& window, FrameTimePoint now);
    void hoverChanged(Window& window, Widget* hovered);
    void focusChanged(Window& window, Widget* focused);
    void pointerMoved(Window& window, Widget* hovered);
    void windowHidden(Window& window);
    void windowClosing(Window& window);
    std::optional<std::chrono::milliseconds> nextWake(const Window& window) const;

    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel
