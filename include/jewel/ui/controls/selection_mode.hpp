#pragma once

/// @file
/// @brief 选择模式 `SelectionMode`：列表与树视图共用的选择语义。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>

namespace jewel {

/// @brief 选择模式。
enum class SelectionMode : std::uint8_t {
    None,     ///< 不可选中：行只是可点的按钮（`Repeat` 也能做到，这里只是省得改控件）。
    Single,   ///< 单选：任何时候最多一行选中。
    Multiple, ///< 多选：点一行切换它自己。
};

} // namespace jewel
