#pragma once

/// @file
/// @brief 激活手势识别与内置控件的默认按压反馈。
/// @warning 内部接口，仅限 JewelUI 内部使用。

#include <jewel/ui/control.hpp>

/// @brief 控件与附加行为共享的输入规则。
namespace jewel::detail {

/// @brief 只在启用控件的目标阶段响应按键。
/// @param[in] control 目标控件。
/// @param[in] args 按键事件。
/// @return 是否为目标按下事件。
inline bool targetKeyDown(const Control& control, const KeyEventArgs& args) {
    return control.isEnabled() && args.phase == RoutingPhase::Target && args.action == KeyAction::Down;
}

/// @brief 判断通用激活键，不包含控件专用快捷键。
/// @param[in] code 按键代码。
/// @return 是否为空格或回车。
inline bool activationKey(KeyCode code) {
    return code == KeyCode::Space || code == KeyCode::Enter;
}

/// @brief 识别目标上的主键按压和释放，捕获期间按本地位置判断是否激活。
enum class PressAction {
    None,    ///< 不参与交互。
    Enter,   ///< 进入控件。
    Leave,   ///< 离开控件。
    Down,    ///< 开始按压。
    Release, ///< 在外部释放或取消。
    Activate ///< 在控件内部释放。
};

/// @brief 将路由器派发的事件解释为按压动作。
/// @param[in] control 接收事件的控件。
/// @param[in] args 指针事件。
/// @return 当前按压动作。
inline PressAction pressAction(const Control& control, const PointerEventArgs& args) {
    if (args.phase != RoutingPhase::Target || !control.isEnabled()) {
        return PressAction::None;
    }
    if (args.action == PointerAction::Enter) {
        return PressAction::Enter;
    }
    if (args.action == PointerAction::Leave) {
        return PressAction::Leave;
    }
    if (args.action == PointerAction::Cancel) {
        return PressAction::Release;
    }
    if (args.button == PointerButton::Left) {
        if (args.action == PointerAction::Down) {
            return PressAction::Down;
        }
        if (args.action == PointerAction::Up) {
            return control.localBounds().contains(args.position) ? PressAction::Activate
                                                                  : PressAction::Release;
        }
    }
    return PressAction::None;
}

/// @brief 执行默认按压交互；状态写入、按点反馈和激活语义仍由控件提供。
/// @tparam SetState 控件的状态写入函数。
/// @tparam Pressed 可选按压反馈。
/// @tparam Released 可选释放反馈。
/// @tparam C 具有普通、悬停和按下状态的控件。
/// @tparam Activate 激活动作。
/// @param[in,out] control 目标控件。
/// @param[in,out] args 指针事件。
/// @param[in] activate 内部释放时执行的动作。
template <auto SetState, auto Pressed = nullptr, auto Released = nullptr, class C, class Activate>
void handlePress(C& control, PointerEventArgs& args, Activate activate) {
    using State = typename C::CommonState;
    const auto action = pressAction(control, args);
    switch (action) {
    case PressAction::None:
        return;
    case PressAction::Enter:
        (control.*SetState)(control.isPressed() ? State::Pressed : State::PointerOver);
        return;
    case PressAction::Leave:
        (control.*SetState)(State::Normal);
        return;
    case PressAction::Down:
        args.handled = true;
        (control.*SetState)(State::Pressed);
        if constexpr (Pressed != nullptr) {
            (control.*Pressed)(args.position);
        }
        return;
    case PressAction::Release:
    case PressAction::Activate:
        break;
    }
    const bool over = args.action == PointerAction::Cancel ? control.isPointerOver()
                                                          : action == PressAction::Activate;
    (control.*SetState)(over ? State::PointerOver : State::Normal);
    if constexpr (Released != nullptr) {
        (control.*Released)();
    }
    if (action == PressAction::Activate) {
        activate();
    }
    args.handled = true;
}

/// @brief 祖先也收到焦点事件，只按控件自己的焦点状态更新外观。
/// @tparam State 控件的焦点状态类型。
/// @param[in,out] control 目标控件。
/// @param[in,out] state 控件保存的焦点状态。
/// @return 状态变化时为真。
template <class State>
bool updateFocusState(Control& control, State& state) {
    const auto next = control.isFocused() ? State::Focused : State::Unfocused;
    if (state == next) {
        return false;
    }
    state = next;
    control.invalidatePaint();
    return true;
}

} // namespace jewel::detail
