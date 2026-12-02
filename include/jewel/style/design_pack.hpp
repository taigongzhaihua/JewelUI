#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/style/elevation.hpp>
#include <jewel/style/material.hpp>
#include <jewel/style/motion_spec.hpp>
#include <jewel/style/shape_scale.hpp>
#include <jewel/style/type_style.hpp>

#include <array>
#include <concepts>
#include <cstdint>
#include <string_view>

namespace jewel::style {

/// What a window shows behind its content (design 08 §5.8).
enum class WindowBackdrop : std::uint8_t { Auto, None, Mica, Acrylic, Tabbed, Transparent };

/// One colour scheme: the pack's answer for every semantic role.
struct ColorScheme {
    std::array<Color, kColorRoleCount> roles{};

    const Color& operator[](ColorRole role) const noexcept {
        return roles[static_cast<std::size_t>(role)];
    }

    Color& operator[](ColorRole role) noexcept { return roles[static_cast<std::size_t>(role)]; }

    friend bool operator==(const ColorScheme&, const ColorScheme&) = default;
};

/// State layer alphas (design 08 §5.5). A control multiplies these by the overlay
/// colour; the numbers themselves never appear in control code.
struct StateLayerTokens {
    float hover = 0.08f;
    float focus = 0.12f;
    float pressed = 0.12f;
    float dragged = 0.16f;

    float opacity(StateLayer layer) const noexcept;

    friend bool operator==(const StateLayerTokens&, const StateLayerTokens&) = default;
};

/// Everything a design language pack contributes (design 08 §4.2).
///
/// Immutable by convention: packs fill one instance and the runtime only reads it.
/// `Theme` layers Light/Dark choice, accent and accessibility on top.
struct DesignTokens {
    /// Pack name, e.g. "baseline" or "md3".
    std::string_view name;
    ColorScheme light;
    ColorScheme dark;
    ColorScheme highContrast;
    std::array<TypeStyle, kTypeScaleCount> typography{};
    ShapeTokens shape;
    std::array<ElevationStyle, kElevationCount> elevation{};
    std::array<MotionSpec, kMotionTokenCount> motion{};
    /// Material each role paints its *surface* with; every entry defaults to solid,
    /// so a pack only writes the roles it wants translucent (Fluent 2 fills the
    /// `Surface*` roles with mica/acrylic here).
    SurfaceMaterials surfaceMaterials;
    StateLayerTokens stateLayers;
    /// 1.0 is the standard spacing; a compact pack uses < 1.
    float densityScale = 1.0f;
    /// Backdrop the pack prefers when the application asks for `WindowBackdrop::Auto`.
    WindowBackdrop defaultBackdrop = WindowBackdrop::None;
    /// Accent the pack ships with.
    Color accent;
};

/// Contract a design language type has to satisfy (design 08 §4.2).
///
/// Packs are compile-time types: the application selects one through CMake and the
/// generated `jewel/style/active_design.hpp` names it as `style::ActiveDesign`, so
/// there is no runtime lookup and unselected packs are not linked.
template <class T>
concept DesignPack = requires {
    { T::name() } -> std::convertible_to<std::string_view>;
    { T::tokens() } -> std::convertible_to<const DesignTokens&>;
};

/// Pack the runtime uses until a real design language is selected: neutral greys
/// with the MD3 token *structure* but no MD3 colours. S4.2 replaces it with the
/// `md3` pack; `active_design.hpp` decides which one a binary gets.
const DesignTokens& baselineDesignTokens() noexcept;

/// The `baseline` pack as a `DesignPack` type.
struct BaselineDesign {
    static constexpr std::string_view name() noexcept { return "baseline"; }

    static const DesignTokens& tokens() noexcept { return baselineDesignTokens(); }
};

} // namespace jewel::style
