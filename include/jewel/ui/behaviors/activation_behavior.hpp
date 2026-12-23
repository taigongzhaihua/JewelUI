#pragma once

/// @file
/// @brief 不替代控件默认动作的激活手势行为。

#include <jewel/ui/behaviors/behavior.hpp>
#include <jewel/ui/command.hpp>

#include <cstdint>
#include <optional>
#include <utility>

namespace jewel {

/// @brief 在目标控件的主键点击或空格、回车按下时额外执行命令。
///
/// 只观察已启用控件的目标阶段，不标记事件已处理，也不改变焦点和捕获。
/// 命令先于控件默认处理执行，不响应命令式调用的 `performClick()`。
/// @par 线程安全
/// 仅限控件所属线程。
class JEWEL_API ActivationBehavior final : public Behavior {
public:
    /// @brief 创建激活观察行为。
    /// @param[in] command 识别到激活手势时执行的命令。
    explicit ActivationBehavior(Command command) : command_(std::move(command)) {}

    /// @brief 观察同一指针在控件内结束的主键按压。
    /// @param[in,out] control 附加行为的控件。
    /// @param[in,out] args 指针事件。
    void onPointerEvent(Control& control, PointerEventArgs& args) override;

    /// @brief 观察空格和回车按下。
    /// @param[in,out] control 附加行为的控件。
    /// @param[in,out] args 键盘事件。
    void onKeyEvent(Control& control, KeyEventArgs& args) override;

private:
    Command command_;
    std::optional<std::uint32_t> pointer_;
    PointerDevice device_ = PointerDevice::Mouse;
};

} // namespace jewel
