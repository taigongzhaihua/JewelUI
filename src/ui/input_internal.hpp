#pragma once

/// @file
/// @brief 输入路由、焦点管理与命中测试共用的友元访问与路由辅助。
///
/// 控件只看到公开钩子；本文件提供框架驱动这些钩子的途径。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/ui/control.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include "ui/behaviors/behavior_collection.hpp"
#include "ui/widget_internal.hpp"

/// @brief 输入钩子与路由簿记的内部实现细节
namespace jewel::detail {

/// @brief 框架访问受保护输入钩子与私有簿记的入口
///
/// 这些私有状态把控件和所在窗口的路由器绑定在一起，不对控件作者公开。
/// @par 线程安全
/// 仅限 UI 线程。
class InputAccess {
public:
    /// @brief 设置树根的输入路由器
    /// @param[in] root 树的根控件。
    /// @param[in] router 路由器；`nullptr` 表示摘除。
    static void setRouter(Widget& root, InputRouter* router) { root.inputRouter_ = router; }

    /// @brief 控件所在树的输入路由器
    ///
    /// 从控件向上找到树根再取路由器。
    /// @param[in] widget 目标控件。
    /// @return 路由器；控件未挂载或所在窗口未安装路由器时返回 `nullptr`。
    static InputRouter* router(const Widget& widget) {
        const Widget* node = &widget;
        while (node->parent() != nullptr) {
            node = node->parent();
        }
        return node->inputRouter_;
    }

    /// @brief 把一个指针事件分发给控件
    ///
    /// 控件的行为先看到路由事件（设计 05 §7.5）：某个行为处理事件并要求抑制
    /// 控件时跳过控件自身的处理器，否则控件照常处理事件。
    /// @param[in,out] widget 目标控件。
    /// @param[in,out] args 事件参数，处理器可以写入 `handled`。
    static void dispatchPointer(Widget& widget, PointerEventArgs& args) {
        if (auto* control = dynamic_cast<Control*>(&widget)) {
            if (BehaviorAccess::dispatchPointer(*control, args)) {
                return;
            }
        }
        widget.onPointerEvent(args);
    }

    /// @brief 把一个键盘事件分发给控件
    ///
    /// 行为优先处理，抑制规则与 `dispatchPointer()` 相同。
    /// @param[in,out] widget 目标控件。
    /// @param[in,out] args 事件参数。
    static void dispatchKey(Widget& widget, KeyEventArgs& args) {
        if (auto* control = dynamic_cast<Control*>(&widget)) {
            if (BehaviorAccess::dispatchKey(*control, args)) {
                return;
            }
        }
        widget.onKeyEvent(args);
    }

    /// @brief 把一个文本输入事件分发给控件
    ///
    /// 行为优先处理，抑制规则与 `dispatchPointer()` 相同。
    /// @param[in,out] widget 目标控件。
    /// @param[in,out] args 事件参数。
    static void dispatchText(Widget& widget, TextInputEventArgs& args) {
        if (auto* control = dynamic_cast<Control*>(&widget)) {
            if (BehaviorAccess::dispatchText(*control, args)) {
                return;
            }
        }
        widget.onTextInput(args);
    }

    /// @brief 把一个焦点事件分发给控件
    ///
    /// 行为优先处理，抑制规则与 `dispatchPointer()` 相同。
    /// @param[in,out] widget 目标控件。
    /// @param[in,out] args 事件参数。
    static void dispatchFocus(Widget& widget, FocusEventArgs& args) {
        if (auto* control = dynamic_cast<Control*>(&widget)) {
            if (BehaviorAccess::dispatchFocus(*control, args)) {
                return;
            }
        }
        widget.onFocusChanged(args);
    }

    /// @brief 设置控件的焦点状态
    ///
    /// 状态变化时使已记录的绘制失效，因为焦点环与状态层依赖它；状态未变时
    /// 不做任何事。
    /// @param[in,out] control 目标控件。
    /// @param[in] focused 是否获得焦点。
    static void setFocused(Control& control, bool focused) {
        if (control.focused_ == focused) {
            return;
        }
        control.focused_ = focused;
        // 焦点决定焦点环与状态层，因此需要重新记录绘制。
        control.invalidatePaint();
    }

    /// @brief 控件是否可以获得键盘焦点
    /// @param[in] widget 目标控件。
    /// @return 已启用、可聚焦且可见的控件返回 `true`。
    static bool isFocusable(const Widget& widget) {
        const auto* control = dynamic_cast<const Control*>(&widget);
        return control != nullptr && control->isEnabled() && control->isFocusable() &&
               widget.isVisible();
    }

    /// @brief 指针按下是否应把焦点交给该控件
    ///
    /// 输入型控件（`focusOnPress`）需要它，普通控件不该被鼠标抢焦点（设计 05 §9.2）。
    /// @param[in] widget 控件。
    /// @return 按下即聚焦时为 `true`。
    static bool takesFocusOnPress(const Widget& widget) {
        const auto* control = dynamic_cast<const Control*>(&widget);
        return control != nullptr && control->isFocusOnPress() && isFocusable(widget);
    }

    /// @brief 控件的 Tab 顺序索引
    /// @param[in] widget 目标控件。
    /// @return 索引；普通控件返回 0。
    static int tabIndex(const Widget& widget) {
        const auto* control = dynamic_cast<const Control*>(&widget);
        return control != nullptr ? control->tabIndex() : 0;
    }
};

/// @brief 标记记录结果依赖悬停或按下状态的控件
///
/// 悬停与按下状态从路由器读取，变化不会写成控件属性，因此需要显式失效。
/// 从 `widget` 到根路径上的每个控件都可能显示该状态（按钮在标签被悬停时也会
/// 点亮），而重新记录一条显示列表的代价很低，所以全部标记。
/// @param[in] widget 状态变化的控件；`nullptr` 时无操作。
inline void invalidateInteraction(Widget* widget) {
    for (Widget* node = widget; node != nullptr; node = node->parent()) {
        if (auto* control = dynamic_cast<Control*>(node); control != nullptr) {
            control->invalidatePaint();
        }
    }
}

/// @brief 从根到指定控件的链
/// @param[in] root 链的根控件。
/// @param[in] widget 链的末端控件。
/// @return 从根到 `widget` 的控件列表；`widget` 未挂载到 `root` 时为空。
inline std::vector<Ref<Widget>> widgetPath(Widget& root, Widget& widget) {
    std::vector<Ref<Widget>> path;
    for (Widget* node = &widget; node != nullptr; node = node->parent()) {
        path.push_back(acquireWidget(node));
    }
    if (path.empty() || path.back().get() != &root) {
        return {};
    }
    std::reverse(path.begin(), path.end());
    return path;
}

/// @brief 沿捕获 → 目标 → 冒泡的顺序投递一个路由事件
///
/// 分发器接收控件、它在 `path` 中的下标与事件，足够填充每个控件自己的坐标。
/// 任一处理器把 `args.handled` 置为 `true` 后立即停止路由。
/// @tparam TArgs 事件参数类型，必须是路由事件参数。
/// @tparam TDispatch 事件分发器类型。
/// @param[in] path 从根到目标的控件链。
/// @param[in,out] args 事件参数，会被写入 `source`、`phase` 与 `target`。
/// @param[in] dispatch 分发器，签名等价于 `(Widget&, std::size_t, TArgs&)`。
/// @return 无返回值，处理结果通过 `args` 传出。
template <class TArgs, class TDispatch>
void routeAlong(const std::vector<Ref<Widget>>& path, TArgs& args, TDispatch&& dispatch) {
    if (path.empty()) {
        return;
    }
    args.source = path.back().get();
    const std::size_t last = path.size() - 1;
    for (std::size_t index = 0; index < last; ++index) {
        args.phase = RoutingPhase::Capture;
        args.target = path[index].get();
        dispatch(*path[index], index, args);
        if (args.handled) {
            return;
        }
    }
    args.phase = RoutingPhase::Target;
    args.target = path.back().get();
    dispatch(*path.back(), last, args);
    if (args.handled) {
        return;
    }
    for (std::size_t index = last; index-- > 0;) {
        args.phase = RoutingPhase::Bubble;
        args.target = path[index].get();
        dispatch(*path[index], index, args);
        if (args.handled) {
            return;
        }
    }
}

/// @brief 向树的键盘焦点目标路由事件
///
/// 目标是有焦点的控件；没有焦点控件时改投根控件，使快捷键仍能收到未处理的
/// 按键。
/// @tparam TArgs 事件参数类型，必须是路由事件参数。
/// @tparam TDispatch 事件分发器类型。
/// @param[in] root 树的根控件。
/// @param[in] focused 焦点控件；`nullptr` 表示没有焦点。
/// @param[in,out] args 事件参数。
/// @param[in] dispatch 分发器，签名等价于 `(Widget&, std::size_t, TArgs&)`。
/// @return 无返回值，处理结果通过 `args` 传出。
template <class TArgs, class TDispatch>
void routeToFocus(Widget& root, Widget* focused, TArgs& args, TDispatch&& dispatch) {
    Widget& target = focused != nullptr ? *focused : root;
    const std::vector<Ref<Widget>> path = widgetPath(root, target);
    routeAlong(path, args, std::forward<TDispatch>(dispatch));
}

} // namespace jewel::detail
