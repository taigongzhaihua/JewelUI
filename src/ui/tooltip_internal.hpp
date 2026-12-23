#pragma once

/// @file
/// @brief 提示条服务与窗口之间的内部接入入口。
///
/// 窗口与提示条服务互相调用对方的私有钩子，而嵌套类不继承友元关系，因此两边都经由
/// 这一个访问入口转发。测试也通过它注入悬停/焦点事件。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/ui/tooltip_service.hpp>
#include <jewel/ui/window.hpp>

#include <chrono>
#include <optional>

/// @brief 提示条服务的内部实现细节
namespace jewel::detail {

/// @brief 提示条服务与窗口的友元访问入口
/// @par 线程安全
/// 仅限 UI 线程。
class TooltipAccess {
public:
    /// @brief 宿主仅在解析时补充提示内容和默认参数，不改写用户属性。
    using Presentation = void (*)(const Widget&, TooltipOptions&);

    /// @brief 宿主提供的提示展示规则。
    static inline const AttachedProperty<Presentation> PresentationProperty{
        "TooltipService.Presentation", nullptr, Invalidation::None};

    /// @brief 让窗口展示一条提示条（服务决定显示之后调用）。
    /// @param[in,out] window 所属窗口。
    /// @param[in] anchor 锚点控件。
    /// @param[in] options 提示条配置。
    static void show(Window& window, const Widget& anchor, const TooltipOptions& options) {
        window.showTooltipPresentation(anchor, options);
    }

    /// @brief 让窗口收起提示条浮层。
    /// @param[in,out] window 所属窗口。
    static void hide(Window& window) { window.hideTooltipPresentation(); }

    /// @brief 让窗口把提示条计时并入下一次帧叫醒。
    /// @param[in,out] window 所属窗口。
    static void scheduleWake(Window& window) { window.scheduleTooltipWake(); }

    /// @brief 通知服务悬停控件变了。
    /// @param[in,out] service 目标服务。
    /// @param[in,out] window 发生变化的窗口。
    /// @param[in] hovered 新的悬停控件；没有悬停时为空。
    static void hoverChanged(TooltipService& service, Window& window, Widget* hovered) {
        service.hoverChanged(window, hovered);
    }

    /// @brief 通知服务焦点控件变了。
    /// @param[in,out] service 目标服务。
    /// @param[in,out] window 发生变化的窗口。
    /// @param[in] focused 新的焦点控件；没有焦点时为空。
    static void focusChanged(TooltipService& service, Window& window, Widget* focused) {
        service.focusChanged(window, focused);
    }

    /// @brief 通知服务指针移动后当前悬停的控件。
    /// @param[in,out] service 目标服务。
    /// @param[in,out] window 发生变化的窗口。
    /// @param[in] hovered 当前悬停控件；没有悬停时为空。
    static void pointerMoved(TooltipService& service, Window& window, Widget* hovered) {
        service.pointerMoved(window, hovered);
    }

    /// @brief 通知服务窗口被隐藏。
    /// @param[in,out] service 目标服务。
    /// @param[in,out] window 被隐藏的窗口。
    static void windowHidden(TooltipService& service, Window& window) {
        service.windowHidden(window);
    }

    /// @brief 通知服务窗口正在关闭。
    /// @param[in,out] service 目标服务。
    /// @param[in,out] window 正在关闭的窗口。
    static void windowClosing(TooltipService& service, Window& window) {
        service.windowClosing(window);
    }

    /// @brief 推进某窗口的提示条计时。
    /// @param[in,out] service 目标服务。
    /// @param[in,out] window 目标窗口。
    /// @param[in] now 当前单调时间。
    static void tickWindow(TooltipService& service, Window& window, FrameTimePoint now) {
        service.tickWindow(window, now);
    }

    /// @brief 查询服务为窗口排的下一次叫醒延迟。
    /// @param[in] service 目标服务。
    /// @param[in] window 目标窗口。
    /// @return 延迟毫秒数；没有待处理计时时为空。
    static std::optional<std::chrono::milliseconds> nextWake(const TooltipService& service,
                                                             const Window& window) {
        return service.nextWake(window);
    }
};

} // namespace jewel::detail
