#pragma once

/// @file
/// @brief 附加行为基类 `Behavior` 与行为类型标识。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/type_id.hpp>

#include <type_traits>

namespace jewel {

/// @brief 控件基类的前向声明。
class Control;

/// @brief 可复用的控件行为：输入处理、手势与状态机（设计 05 §7.5）。
///
/// 行为附加到控件并跟随其生命周期。它在控件自身处理器之前看到路由事件，
/// 按 `priority()` 排序，并决定控件是否仍应处理该事件
/// （`suppressDefault()`）。
///
/// 行为只拥有逻辑，从不绘制。视觉结构属于模板，两者因此可以独立替换。
///
/// @par 线程安全
/// 仅限控件所属线程；事件回调在 UI 线程同步执行。
/// @par 生命周期
/// 由 `BehaviorHandle` 或控件持有；控件销毁时自动分离。
class JEWEL_API Behavior {
public:
    /// @brief 销毁行为。
    virtual ~Behavior();

    /// @brief 禁止复制：行为实例与一次附加绑定。
    Behavior(const Behavior&) = delete;

    /// @brief 禁止复制赋值：行为实例与一次附加绑定。
    Behavior& operator=(const Behavior&) = delete;

    /// @brief 事件处理优先级。
    ///
    /// 数值越大越先执行；相同优先级保持附加顺序。每个事件都会读取，因此
    /// 行为可以在运行时调整优先级。
    /// @return 优先级。
    virtual int priority() const { return 0; }

    /// @brief 标记事件后是否阻止控件默认处理。
    /// @return 为 `true` 时控件自身的处理器被跳过；观察型行为通常返回
    /// `false`。
    virtual bool suppressDefault() const { return false; }

    /// @brief 行为附加到控件时调用。
    ///
    /// 可以在此附加其他行为；再次附加同类型行为会被拒绝。
    /// @param[in] control 所属控件。
    virtual void onAttached(Control& control) { (void)control; }

    /// @brief 行为分离或控件销毁时调用。
    /// @param[in] control 原所属控件。
    virtual void onDetached(Control& control) { (void)control; }

    /// @brief 处理指针事件。
    /// @param[in] control 所属控件。
    /// @param[in,out] args 事件参数；可标记为已处理。
    virtual void onPointerEvent(Control& control, PointerEventArgs& args) {
        (void)control;
        (void)args;
    }

    /// @brief 处理键盘事件。
    /// @param[in] control 所属控件。
    /// @param[in,out] args 事件参数；可标记为已处理。
    virtual void onKeyEvent(Control& control, KeyEventArgs& args) {
        (void)control;
        (void)args;
    }

    /// @brief 处理文本输入。
    /// @param[in] control 所属控件。
    /// @param[in,out] args 事件参数；可标记为已处理。
    virtual void onTextInput(Control& control, TextInputEventArgs& args) {
        (void)control;
        (void)args;
    }

    /// @brief 处理焦点变化。
    /// @param[in] control 所属控件。
    /// @param[in,out] args 事件参数。
    virtual void onFocusChanged(Control& control, FocusEventArgs& args) {
        (void)control;
        (void)args;
    }

protected:
    /// @brief 构造行为。
    Behavior() = default;
};

/// @brief 行为类型的身份，用于冲突检测。
///
/// 同一行为类型最多附加到控件一次：两个相同手势处理器会争抢同一批事件，
/// 且无法确定顺序。
/// @tparam B 行为类型。
/// @return 该类型的稳定标识。
template <class B>
TypeId behaviorTypeOf() noexcept {
    static_assert(std::is_base_of_v<Behavior, B>, "behaviorTypeOf<T> requires a Behavior type");
    static const char tag = 0;
    return TypeId(&tag);
}

} // namespace jewel
