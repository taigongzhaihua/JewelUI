#pragma once

/// @file
/// @brief 控件行为列表的访问入口。
///
/// 输入路由先询问行为再交给控件本身，`BehaviorHandle` 也通过这里摘除行为
/// （设计 05 §7.5）。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/ui/behaviors/behavior.hpp>
#include <jewel/ui/behaviors/behavior_handle.hpp>
#include <jewel/ui/control.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

/// @brief 行为列表的内部实现细节
namespace jewel::detail {

/// @brief `Control` 的友元访问入口：行为排序、事件分发与摘除
///
/// 附加表保持私有，框架之外的代码无法绕过句柄重排或移除行为。
/// @par 线程安全
/// 仅限 UI 线程。
class BehaviorAccess {
public:
    /// @brief 按优先级顺序把指针事件交给行为
    ///
    /// 某个行为处理事件并要求抑制控件自身的处理器时返回 `true`。
    /// @param[in,out] control 目标控件。
    /// @param[in,out] args 事件参数。
    /// @return 控件自身的处理器应被跳过时为 `true`。
    static bool dispatchPointer(Control& control, PointerEventArgs& args);

    /// @brief 按优先级顺序把键盘事件交给行为
    ///
    /// 某个行为处理事件并要求抑制控件自身的处理器时返回 `true`。
    /// @param[in,out] control 目标控件。
    /// @param[in,out] args 事件参数。
    /// @return 控件自身的处理器应被跳过时为 `true`。
    static bool dispatchKey(Control& control, KeyEventArgs& args);

    /// @brief 按优先级顺序把文本输入事件交给行为
    ///
    /// 某个行为处理事件并要求抑制控件自身的处理器时返回 `true`。
    /// @param[in,out] control 目标控件。
    /// @param[in,out] args 事件参数。
    /// @return 控件自身的处理器应被跳过时为 `true`。
    static bool dispatchText(Control& control, TextInputEventArgs& args);

    /// @brief 按优先级顺序把焦点事件交给行为
    ///
    /// 某个行为处理事件并要求抑制控件自身的处理器时返回 `true`。
    /// @param[in,out] control 目标控件。
    /// @param[in,out] args 事件参数。
    /// @return 控件自身的处理器应被跳过时为 `true`。
    static bool dispatchFocus(Control& control, FocusEventArgs& args);

    /// @brief 摘除一条附加行为
    ///
    /// 恰好调用一次 `onDetached`；未知标识被忽略。
    /// @param[in,out] control 目标控件。
    /// @param[in] id 附加标识。
    static void detach(Control& control, std::uint64_t id);

private:
    template <class Args>
    static bool dispatch(Control& control, Args& args, void (Behavior::*call)(Control&, Args&));
};

} // namespace jewel::detail
