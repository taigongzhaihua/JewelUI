#pragma once

/// @file
/// @brief Material 3 默认设计包 `md3::Design`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/design_pack.hpp>

#include <string_view>

namespace jewel::style::md3 {

/// @brief Material 3 基线设计包：默认设计语言（设计 08 §5）。
///
/// 设计包是编译期类型，通过 `style::ActiveDesign` 访问，应用不会直接调用。
/// 表定义位于 `src/style/md3`，因此包含此头文件只增加一个声明，未选中的
/// 设计包不会被链接。
struct Design {
    /// @brief 设计包名称。
    /// @return 固定字符串 `"md3"`。
    static constexpr std::string_view name() noexcept { return "md3"; }

    /// @brief 设计包的全部 token。
    /// @return token 表的引用，生命周期覆盖进程。
    static const DesignTokens& tokens() noexcept;
};

} // namespace jewel::style::md3
