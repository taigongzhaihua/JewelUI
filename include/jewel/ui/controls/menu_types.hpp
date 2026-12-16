#pragma once

/// @file
/// @brief 菜单项共用的词汇：行首标记与行类型。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>

namespace jewel {

/// @brief 菜单行首的标记。
///
/// MD3 的菜单用对勾表示“开关型”的选中、用圆点表示“单选组”里的选中；两者占同一条槽，
/// 因此菜单里只要有一个带标记的行，所有行都会留出这条槽，文字不会一行一个缩进。
enum class MenuMark : std::uint8_t {
    None,  ///< 不画标记。
    Check, ///< 对勾：多选或开/关。
    Radio  ///< 圆点：一组里只能选一个。
};

/// @brief 菜单行的类型。
///
/// 普通项可以高亮、激活与展开子菜单；分组标题只有一行说明文字；分隔线是同一容器里的
/// 细线；分组间隙把菜单切成多个独立的圆角容器，组与组之间留 MD3 的 2 DIP 间隙。后三者
/// 不可聚焦、不可激活，键盘漫游与打字跳转都跳过它们。
enum class MenuItemKind : std::uint8_t {
    Item,      ///< 可选的菜单项。
    Heading,   ///< 分组标题。
    Separator, ///< 同一容器内的分隔线。
    Gap        ///< 分组间隙：前后各自成为独立容器（组间 2 DIP）。
};

} // namespace jewel
