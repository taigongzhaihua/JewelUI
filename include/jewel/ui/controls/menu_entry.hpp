#pragma once

/// @file
/// @brief 菜单项的纯数据模型。
///
/// 它被两处共用：`Menu` 控件持有它、菜单的外观实现（`MenuVisual`）绘制它。放在独立
/// 头里是为了让设计包不必反过来依赖控件头——`control_visual.hpp` 与 `menu.hpp` 都只
/// 需要这一个轻量类型。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <string>

namespace jewel {

/// @brief 菜单里的一行。
///
/// 分隔线也占一行（`separator` 为真时其余字段被忽略）：菜单的行序因此就是数据序，
/// 键盘上下移动也按同一条序列走。
struct MenuEntry {
    std::string label;    ///< 行文字，UTF-8 编码；分隔线忽略。
    std::string shortcut; ///< 右侧的快捷键提示；空表示不画。
    bool enabled = true;  ///< 为假时整行不可点、文字变淡。
    bool checked = false; ///< 是否在前方画对勾。
    bool separator = false; ///< 这一行是分隔线。

    /// @brief 按全部字段比较两行。
    /// @param[in] other 待比较的行。
    /// @return 全部字段相等时为 `true`。
    friend bool operator==(const MenuEntry&, const MenuEntry&) = default;
};

} // namespace jewel
