#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <compare>
#include <cstdint>
#include <string_view>

#include <jewel/core/export.hpp>

#define JEWEL_VERSION_MAJOR 0
#define JEWEL_VERSION_MINOR 1
#define JEWEL_VERSION_PATCH 0

#define JEWEL_VERSION_STRING "0.1.0"

// Encoded as MMmmmpp: usable in `#if JEWEL_VERSION_NUMBER >= ...` comparisons.
#define JEWEL_VERSION_NUMBER \
    (JEWEL_VERSION_MAJOR * 10000 + JEWEL_VERSION_MINOR * 100 + JEWEL_VERSION_PATCH)

namespace jewel {

struct Version {
    std::uint32_t major = JEWEL_VERSION_MAJOR;
    std::uint32_t minor = JEWEL_VERSION_MINOR;
    std::uint32_t patch = JEWEL_VERSION_PATCH;

    friend constexpr bool operator==(const Version&, const Version&) noexcept = default;
    friend constexpr auto operator<=>(const Version&, const Version&) noexcept = default;
};

inline constexpr Version kVersion{};

/// Returns the compiler-independent version string, e.g. "0.1.0".
JEWEL_API std::string_view versionString() noexcept;

} // namespace jewel
