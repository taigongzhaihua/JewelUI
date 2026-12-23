#pragma once

/// @file
/// @brief 声明式元素携带的动作命令 `Command`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>

#include <functional>
#include <type_traits>
#include <utility>

namespace jewel {

/// @brief 声明式元素交给控件的动作回调（设计 05 §7.5）。
///
/// 命令是行为而不是值：`std::function` 不支持相等比较，因此不能作为属性键，
/// 而是像行为载荷那样随元素与属性表并列传递。用 `properties::OnCommand << action` 声明，
/// 能响应它的控件（点击时的 `Button`、切换时的 `ToggleSwitch`）在元素挂载时取用，
/// 于是纯声明也能驱动状态，无需命令式接线。
///
/// @par 生命周期
/// 命令按值存放在元素上，随元素复制；处理函数捕获的对象由调用方保证存活。
/// @par 线程安全
/// 调用方负责同步；内部不加锁。
class JEWEL_API Command {
public:
    /// @brief 构造空命令；调用它什么也不做。
    Command() = default;

    /// @brief 以可调用对象构造命令。
    ///
    /// 控件决定“被触发”的含义：`Button` 在点击时调用，`ToggleSwitch` 在切换时调用。
    /// @tparam Fn 无参数的可调用类型，不能是 `Command` 自身。
    /// @param[in] handler 被调用的处理函数。
    template <class Fn>
        requires(!std::is_same_v<std::decay_t<Fn>, Command> &&
                 std::is_copy_constructible_v<std::decay_t<Fn>> &&
                 std::is_constructible_v<std::function<void()>, Fn>)
    Command(Fn&& handler) : handler_(std::forward<Fn>(handler)) {}

    /// @brief 是否持有处理函数。
    /// @return 持有处理函数时为 `true`。
    explicit operator bool() const noexcept { return static_cast<bool>(handler_); }

    /// @brief 调用处理函数；空命令不做任何事。
    ///
    /// 调用线程必须满足处理函数自身的要求，通常是 UI 线程。
    void operator()() const {
        if (handler_) {
            handler_();
        }
    }

private:
    std::function<void()> handler_;
};

} // namespace jewel
