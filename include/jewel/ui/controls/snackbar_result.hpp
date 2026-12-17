#pragma once

/// @file
/// @brief Snackbar 结束时的结果：`SnackbarResult`。

// MSVC 未开启 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>

namespace jewel {

/// @brief Snackbar 以什么方式结束。
///
/// 放在独立头里让 `Window` 声明 `dismissSnackbar()` 时不必反过来依赖控件头；
/// `Snackbar` 与宿主窗口共用同一套结果。
enum class SnackbarResult : std::uint8_t {
    None,      ///< 尚未结束。
    Dismissed, ///< 关闭按钮、`Esc` 或程序化收起。
    Action,    ///< 用户激活了动作按钮。
    TimedOut,  ///< 自动收起时间到。
    Replaced,  ///< 被新的消息条替换或合并。
    Cancelled  ///< 宿主窗口关闭，或请求被取消/丢弃。
};

} // namespace jewel
