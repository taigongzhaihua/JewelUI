#pragma once

/// @file
/// @brief 库版本号宏、`Version` 值类型与版本字符串查询。

// MSVC 在未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <compare>
#include <cstdint>
#include <string_view>

#include <jewel/core/export.hpp>

/// @brief 主版本号，ABI 不兼容变更时递增。
#define JEWEL_VERSION_MAJOR 0

/// @brief 次版本号，新增向后兼容功能时递增。
#define JEWEL_VERSION_MINOR 1

/// @brief 修订号，仅做向后兼容的问题修复时递增。
#define JEWEL_VERSION_PATCH 0

/// @brief 形如 `"0.1.0"` 的版本字符串字面量。
#define JEWEL_VERSION_STRING "0.1.0"

/// @brief 供 `#if` 比较的数值版本号。
///
/// 三个分量按 `10000`、`100`、`1` 的权重加权求和：`0.1.0` 编码为 `100`，
/// 因此可写 `#if JEWEL_VERSION_NUMBER >= 100` 判断库的最低版本。
#define JEWEL_VERSION_NUMBER \
    (JEWEL_VERSION_MAJOR * 10000 + JEWEL_VERSION_MINOR * 100 + JEWEL_VERSION_PATCH)

/// @brief JewelUI 公开 API 的根命名空间。
///
/// 控件和绘图类型直接位于这里，动画与设计令牌分别位于 `jewel::anim` 与 `jewel::style`。
namespace jewel {

/// @brief 库版本号三元组。
///
/// 字段默认取编译期库版本；相等与大小比较按 `major`、`minor`、`patch`
/// 的声明顺序逐字段进行。
struct Version {
    /// @brief 主版本号，ABI 不兼容变更时递增。
    std::uint32_t major = JEWEL_VERSION_MAJOR;
    /// @brief 次版本号，新增向后兼容功能时递增。
    std::uint32_t minor = JEWEL_VERSION_MINOR;
    /// @brief 修订号，仅做向后兼容的问题修复时递增。
    std::uint32_t patch = JEWEL_VERSION_PATCH;

    /// @brief 判断两个版本号是否逐字段相等。
    friend constexpr bool operator==(const Version&, const Version&) noexcept = default;

    /// @brief 按主版本、次版本、修订号的顺序做字典序比较。
    friend constexpr auto operator<=>(const Version&, const Version&) noexcept = default;
};

/// @brief 编译期库版本常量，等价于默认构造的 `Version`。
inline constexpr Version kVersion{};

/// @brief 取编译器无关的版本字符串，例如 `0.1.0`。
///
/// 内容与 `JEWEL_VERSION_STRING` 一致，用于运行时日志与诊断输出。
/// @return 指向静态存储的视图，生命周期与程序相同。
JEWEL_API std::string_view versionString() noexcept;

} // namespace jewel
