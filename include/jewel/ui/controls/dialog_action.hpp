#pragma once

/// @file
/// @brief 对话框的结果与动作按钮：`DialogResult` 与 `DialogAction`。
///
/// 它们被两处共用：`Dialog` 控件持有动作列表并上报结果，对话框的外观实现（`DialogVisual`）
/// 画出动作按钮。放在独立头里是为了让设计包不必反过来依赖控件头——`control_visual.hpp`
/// 与 `dialog.hpp` 都只需要这两个类型。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>
#include <string>

namespace jewel {

/// @brief 对话框的结果（设计 05 §12.1）。
enum class DialogResult : std::uint8_t {
    None,   ///< 没有结果：被别的对话框顶掉、随窗口结束，或只是关掉。
    OK,     ///< 确定。
    Cancel, ///< 取消（`Esc` 与点遮罩的默认结果）。
    Yes,    ///< 是。
    No,     ///< 否。
    Retry,  ///< 重试。
    Ignore  ///< 忽略。
};

/// @brief 对话框底部的一个动作按钮。
///
/// 顺序即从左到右的排列顺序（MD3 的主要动作放最右）。点击它（或用键盘激活）就把对话框
/// 以 `result` 结束。
struct DialogAction {
    std::string label;                        ///< 按钮文字，UTF-8 编码。
    DialogResult result = DialogResult::None; ///< 点击后上报的结果。
    bool enabled = true;                      ///< 为假时按钮不可点、文字变淡。

    /// @brief 按公开字段比较两个动作。
    /// @param[in] lhs 待比较的动作。
    /// @param[in] rhs 另一个动作。
    /// @return 字段全部相等时为 `true`。
    friend bool operator==(const DialogAction& lhs, const DialogAction& rhs) {
        return lhs.label == rhs.label && lhs.result == rhs.result && lhs.enabled == rhs.enabled;
    }
};

} // namespace jewel
