#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/style/color_role.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace jewel::style {

/// How a *surface* role is painted (design 08 §5.8). Text and accent roles ignore
/// this: they always paint with their solid colour.
enum class MaterialKind : std::uint8_t {
    /// Flat fill with the role's colour.
    Solid,
    /// Blur of what is painted below, no tint.
    Blur,
    /// Blurred, desaturated backdrop plus a translucent tint (and optional noise).
    /// Mica is the same recipe with `noiseOpacity == 0`.
    Acrylic
};

/// Recipe for one surface role.
///
/// A pack describes the material, not the colour: the role's colour supplies the
/// tint, so one recipe serves light, dark and every accent. Colours stay in
/// `ColorScheme`, which is what keeps theme derivation (accent, contrast, elevation
/// tint) working on channels instead of on opaque `Brush` values.
struct SurfaceMaterial {
    MaterialKind kind = MaterialKind::Solid;
    /// Backdrop blur radius in DIP; ignored by `Solid`.
    float blurRadius = 0.0f;
    /// Alpha of the role colour painted over the backdrop; ignored by `Solid`/`Blur`.
    float tintOpacity = 0.0f;
    /// Noise layer opacity; `0` turns acrylic into a mica-like material.
    float noiseOpacity = 0.0f;
    /// Background brightness correction for `Acrylic`, -1..1.
    float luminosity = 0.0f;
    /// Background saturation correction for `Acrylic`, 1 = unchanged.
    float saturation = 1.0f;
    /// How the backdrop is sampled at the edges.
    EdgeMode edge = EdgeMode::Clamp;

    /// True when the material samples what is painted below it.
    bool isBackdrop() const noexcept { return kind != MaterialKind::Solid; }

    friend bool operator==(const SurfaceMaterial&, const SurfaceMaterial&) = default;
};

/// One material per semantic role, so a pack writes only the roles it changes.
struct SurfaceMaterials {
    std::array<SurfaceMaterial, kColorRoleCount> roles{};

    const SurfaceMaterial& operator[](ColorRole role) const noexcept {
        return roles[static_cast<std::size_t>(role)];
    }

    SurfaceMaterial& operator[](ColorRole role) noexcept {
        return roles[static_cast<std::size_t>(role)];
    }

    friend bool operator==(const SurfaceMaterials&, const SurfaceMaterials&) = default;
};

} // namespace jewel::style
