#pragma once

/// @file
/// @brief Jewel Everyday 默认设计包 `everyday::Design`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/design_pack.hpp>

#include <string_view>

namespace jewel::style::everyday {

/// @brief Jewel Everyday 设计包：面向日常 Windows 桌面应用的默认设计语言。
///
/// 设计包是编译期类型，通过 `style::ActiveDesign` 访问，应用不会直接调用。
/// 表定义位于 `src/style/everyday`，因此包含此头文件只增加一个声明，未选中的
/// 设计包不会被链接（设计 10 §9）。
struct Design {
    /// @brief 设计包名称。
    /// @return 固定字符串 `"everyday"`。
    static constexpr std::string_view name() noexcept { return "everyday"; }

    /// @brief 设计包的全部 token。
    /// @return token 表的引用，生命周期覆盖进程。
    static const DesignTokens& tokens() noexcept;
};

} // namespace jewel::style::everyday
