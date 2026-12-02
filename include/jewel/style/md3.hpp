#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/design_pack.hpp>

#include <string_view>

namespace jewel::style::md3 {

/// Material 3 baseline pack: the default design language (design 08 §5).
///
/// A pack is a compile-time type reached through `style::ActiveDesign`; applications
/// never call into it directly. The tables live in `src/style/md3`, so including this
/// header costs one declaration and unselected packs are not linked.
struct Design {
    static constexpr std::string_view name() noexcept { return "md3"; }

    static const DesignTokens& tokens() noexcept;
};

} // namespace jewel::style::md3
