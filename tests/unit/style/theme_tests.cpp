#include <jewel/graphics/acrylic_brush.hpp>
#include <jewel/graphics/blur_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/active_design.hpp>
#include <jewel/style/design_pack.hpp>
#include <jewel/style/theme.hpp>

#include <algorithm>
#include <array>
#include <catch_amalgamated.hpp>
#include <cmath>
#include <vector>

using jewel::Theme;
using jewel::ThemeMode;
using jewel::style::ColorRole;
using jewel::style::ContrastLevel;
using jewel::style::DesignPack;
using jewel::style::DesignTokens;
using jewel::style::ElevationLevel;
using jewel::style::MotionToken;
using jewel::style::ShapeScale;
using jewel::style::StateLayer;
using jewel::style::TypeScale;
using jewel::style::WindowBackdrop;

namespace {

/// Relative luminance of a linear colour, the same rule the accent derivation uses.
float luminance(const jewel::Color& color) {
    return 0.2126f * color.r + 0.7152f * color.g + 0.0722f * color.b;
}

float contrastRatio(const jewel::Color& first, const jewel::Color& second) {
    const float lighter = std::max(luminance(first), luminance(second));
    const float darker = std::min(luminance(first), luminance(second));
    return (lighter + 0.05f) / (darker + 0.05f);
}

} // namespace

TEST_CASE("The active design pack satisfies the pack contract", "[theme]") {
    static_assert(DesignPack<jewel::style::ActiveDesign>);
    CHECK(jewel::style::kActiveDesignName == jewel::style::ActiveDesign::name());
    CHECK_FALSE(jewel::style::ActiveDesign::tokens().name.empty());
    CHECK(jewel::style::ActiveDesign::tokens().name == jewel::style::kActiveDesignName);
}

TEST_CASE("Light, dark and high contrast are different schemes", "[theme]") {
    const Theme light = Theme::light();
    const Theme dark = Theme::dark();
    const Theme highContrast = Theme::highContrast();

    CHECK(light.mode() == ThemeMode::Light);
    CHECK(dark.mode() == ThemeMode::Dark);
    CHECK(highContrast.contrast() == ContrastLevel::High);

    // Surface and text flip between the modes.
    CHECK(luminance(light.color(ColorRole::Surface)) > luminance(dark.color(ColorRole::Surface)));
    CHECK(luminance(dark.color(ColorRole::OnSurface)) >
          luminance(light.color(ColorRole::OnSurface)));

    // High contrast is the pack's dedicated scheme, not a tint of the light one.
    CHECK(highContrast.color(ColorRole::Surface) ==
          light.tokens().highContrast[ColorRole::Surface]);

    // Every role is filled in, and text/background pairs stay legible.
    for (const Theme* theme : {&light, &dark, &highContrast}) {
        for (std::size_t role = 0; role < jewel::style::kColorRoleCount; ++role) {
            CHECK((*theme).color(static_cast<ColorRole>(role)).a == 1.0f);
        }
        CHECK(contrastRatio(theme->color(ColorRole::OnSurface), theme->color(ColorRole::Surface)) >=
              4.5f);
    }
}

TEST_CASE("A theme is an immutable snapshot", "[theme]") {
    const Theme base = Theme::light();
    const jewel::Color originalPrimary = base.color(ColorRole::Primary);
    const Theme accented = base.withAccent(jewel::Color::fromHex(0x00897B));

    // The receiver is untouched, only the new snapshot moved.
    CHECK(base.color(ColorRole::Primary) == originalPrimary);
    CHECK(accented.color(ColorRole::Primary) == jewel::Color::fromHex(0x00897B));

    // Copies share the payload: deriving from a copy keeps the same tokens.
    const Theme copy = base;
    CHECK(copy.color(ColorRole::Primary) == originalPrimary);
    CHECK(copy.tokens().name == base.tokens().name);

    // Unrelated roles survive an accent change.
    CHECK(accented.color(ColorRole::Error) == base.color(ColorRole::Error));
    CHECK(accented.color(ColorRole::Outline) == base.color(ColorRole::Outline));
}

TEST_CASE("An accent keeps primary and on-primary legible", "[theme]") {
    const Theme light = Theme::light();
    const jewel::Color accent = jewel::Color::fromHex(0x1B5E20);
    const Theme themed = light.withAccent(accent);

    CHECK(themed.color(ColorRole::Primary) == accent);
    CHECK(contrastRatio(themed.color(ColorRole::OnPrimary), accent) >= 4.5f);
    CHECK(contrastRatio(themed.color(ColorRole::OnPrimaryContainer),
                        themed.color(ColorRole::PrimaryContainer)) >= 4.5f);

    // A light accent gets dark content instead of white.
    const Theme pale = light.withAccent(jewel::Color::fromHex(0xFFF59D));
    CHECK(luminance(pale.color(ColorRole::OnPrimary)) < 0.2f);
    CHECK(luminance(themed.color(ColorRole::OnPrimary)) > 0.8f);
}

TEST_CASE("Contrast levels interpolate towards the pack's high contrast scheme", "[theme]") {
    const Theme standard = Theme::light();
    const Theme medium = standard.withContrast(ContrastLevel::Medium);
    const Theme high = standard.withContrast(ContrastLevel::High);

    const jewel::Color standardSurface = standard.color(ColorRole::Surface);
    const jewel::Color highSurface = high.color(ColorRole::Surface);
    const jewel::Color mediumSurface = medium.color(ColorRole::Surface);

    CHECK(highSurface == standard.tokens().highContrast[ColorRole::Surface]);
    // Medium sits between the two, strictly.
    CHECK(mediumSurface != standardSurface);
    CHECK(mediumSurface != highSurface);
    const float mediumDistance = std::abs(luminance(mediumSurface) - luminance(standardSurface));
    const float fullDistance = std::abs(luminance(highSurface) - luminance(standardSurface));
    CHECK(mediumDistance == Catch::Approx(fullDistance * 0.5f).margin(0.01f));
}

TEST_CASE("Motion tokens scale and reduced motion collapses to zero", "[theme]") {
    const Theme base = Theme::light();
    const jewel::style::MotionSpec standard = base.motion(MotionToken::Standard);
    const jewel::style::MotionSpec emphasized = base.motion(MotionToken::Emphasized);
    CHECK(standard.duration.count() == 300);
    CHECK(emphasized.duration.count() == 500);
    CHECK(base.motion(MotionToken::Linear).easing.isLinear());

    const Theme half = base.withMotionScale(0.5f);
    CHECK(half.motion(MotionToken::Standard).duration.count() == 150);
    CHECK(half.motion(MotionToken::Emphasized).duration.count() == 250);
    // The curve is untouched, only the duration scales.
    CHECK(half.motion(MotionToken::Emphasized).easing == emphasized.easing);

    const Theme reduced = base.withMotionScale(0.0f);
    for (std::size_t index = 0; index < jewel::style::kMotionTokenCount; ++index) {
        CHECK(reduced.motion(static_cast<MotionToken>(index)).duration.count() == 0);
    }
    CHECK(reduced.motionScale() == 0.0f);
}

TEST_CASE("Typography and shape tokens resolve by step", "[theme]") {
    const Theme theme = Theme::light();
    std::vector<float> sizes;
    for (std::size_t index = 0; index < jewel::style::kTypeScaleCount; ++index) {
        const jewel::style::TypeStyle& style = theme.typography(static_cast<TypeScale>(index));
        sizes.push_back(style.font.size());
        // Line height is stored as a multiplier of the size, never below 1.
        CHECK(style.lineHeight >= 1.0f);
    }
    CHECK(sizes.front() == 57.0f); // Display Large
    CHECK(sizes.back() == 11.0f);  // Label Small
    // The documented line boxes: 64 for 57, 16 for 11.
    CHECK(theme.typography(TypeScale::DisplayLarge).lineHeight == Catch::Approx(64.0f / 57.0f));
    CHECK(theme.typography(TypeScale::LabelSmall).lineHeight == Catch::Approx(16.0f / 11.0f));

    CHECK(theme.cornerRadius(ShapeScale::None) == 0.0f);
    CHECK(theme.cornerRadius(ShapeScale::Medium) == 12.0f);
    // Full is proportional to the control, not a fixed length.
    CHECK(theme.cornerRadius(ShapeScale::Full) == 0.0f);
    CHECK(theme.cornerRadius(ShapeScale::Full, 40.0f) == 20.0f);
}

TEST_CASE("Elevation tints the surface and carries a shadow", "[theme]") {
    const Theme light = Theme::light();
    const jewel::Color surface = light.color(ColorRole::Surface);
    const jewel::Color primary = light.color(ColorRole::Primary);

    const jewel::style::ElevationStyle flat = light.elevation(ElevationLevel::Level0);
    const jewel::style::ElevationStyle raised = light.elevation(ElevationLevel::Level3);

    REQUIRE(flat.surface.asSolid() != nullptr);
    REQUIRE(raised.surface.asSolid() != nullptr);
    CHECK(flat.surface != raised.surface);
    // Level 0 is the plain surface, higher levels blend the primary in.
    CHECK(flat.surface.asSolid()->color == surface);
    CHECK(raised.surface.asSolid()->color != surface);
    CHECK(raised.surface.asSolid()->color != primary);
    CHECK(raised.shadowBlur > flat.shadowBlur);
    CHECK(raised.surfaceTint > 0.0f);

    // Dark mode tints its own surface, not the light one.
    const Theme dark = Theme::dark();
    REQUIRE(dark.elevation(ElevationLevel::Level3).surface.asSolid() != nullptr);
    CHECK(dark.elevation(ElevationLevel::Level3).surface.asSolid()->color !=
          raised.surface.asSolid()->color);
}

TEST_CASE("State layers and window backdrop come from the pack", "[theme]") {
    const Theme theme = Theme::light();
    CHECK(theme.stateLayerOpacity(StateLayer::Hover) == 0.08f);
    CHECK(theme.stateLayerOpacity(StateLayer::Focus) == 0.12f);
    CHECK(theme.stateLayerOpacity(StateLayer::Pressed) == 0.12f);
    CHECK(theme.stateLayerOpacity(StateLayer::Dragged) == 0.16f);
    CHECK(theme.windowBackdrop() == WindowBackdrop::None);
    CHECK(theme.density() == 1.0f);
    CHECK(theme.withDensity(0.8f).density() == 0.8f);
}

TEST_CASE("Brushes follow the role colours", "[theme]") {
    const Theme theme = Theme::dark();
    const jewel::Brush brush = theme.brush(ColorRole::Primary);
    REQUIRE(brush.asSolid() != nullptr);
    CHECK(brush.asSolid()->color == theme.color(ColorRole::Primary));
    CHECK(brush.isNone() == false);
}

namespace {

/// The active pack's tokens with a material on one surface role, so the material path
/// is exercised without inventing a second pack.
DesignTokens tokensWithAcrylicSurface() {
    DesignTokens tokens = jewel::style::ActiveDesign::tokens();
    jewel::style::SurfaceMaterial acrylic;
    acrylic.kind = jewel::style::MaterialKind::Acrylic;
    acrylic.blurRadius = 24.0f;
    acrylic.tintOpacity = 0.7f;
    acrylic.noiseOpacity = 0.04f;
    acrylic.luminosity = -0.1f;
    acrylic.saturation = 1.4f;
    tokens.surfaceMaterials[ColorRole::Surface] = acrylic;

    jewel::style::SurfaceMaterial blur;
    blur.kind = jewel::style::MaterialKind::Blur;
    blur.blurRadius = 12.0f;
    tokens.surfaceMaterials[ColorRole::SurfaceContainer] = blur;
    return tokens;
}

} // namespace

TEST_CASE("Every baseline surface is opaque", "[theme]") {
    const Theme theme = Theme::light();
    for (std::size_t index = 0; index < jewel::style::kColorRoleCount; ++index) {
        const ColorRole role = static_cast<ColorRole>(index);
        CHECK_FALSE(theme.surfaceMaterial(role).isBackdrop());
        REQUIRE(theme.surfaceBrush(role).asSolid() != nullptr);
        CHECK(theme.surfaceBrush(role).asSolid()->color == theme.color(role));
    }
}

TEST_CASE("A pack can paint a surface with a material", "[theme]") {
    const DesignTokens tokens = tokensWithAcrylicSurface();
    const Theme theme = Theme::fromTokens(tokens, ThemeMode::Light);

    // Acrylic keeps the role colour as its tint, at the token's opacity.
    const jewel::Brush acrylic = theme.surfaceBrush(ColorRole::Surface);
    REQUIRE(acrylic.asAcrylic() != nullptr);
    const jewel::Color surface = theme.color(ColorRole::Surface);
    CHECK(acrylic.asAcrylic()->tint.r == surface.r);
    CHECK(acrylic.asAcrylic()->tint.g == surface.g);
    CHECK(acrylic.asAcrylic()->tint.b == surface.b);
    CHECK(acrylic.asAcrylic()->tint.a == Catch::Approx(0.7f));
    CHECK(acrylic.asAcrylic()->blurRadius == 24.0f);
    CHECK(acrylic.asAcrylic()->noiseOpacity == 0.04f);
    CHECK(acrylic.asAcrylic()->luminosity == -0.1f);
    CHECK(acrylic.asAcrylic()->saturation == 1.4f);
    CHECK(theme.surfaceMaterial(ColorRole::Surface).isBackdrop());

    const jewel::Brush blur = theme.surfaceBrush(ColorRole::SurfaceContainer);
    REQUIRE(blur.asBlur() != nullptr);
    CHECK(blur.asBlur()->radius == 12.0f);

    // Roles the pack left alone stay opaque.
    REQUIRE(theme.surfaceBrush(ColorRole::Primary).asSolid() != nullptr);
    CHECK_FALSE(theme.surfaceMaterial(ColorRole::Primary).isBackdrop());
}

TEST_CASE("The material follows the scheme and the colour layers stay solid", "[theme]") {
    const DesignTokens tokens = tokensWithAcrylicSurface();
    const Theme light = Theme::fromTokens(tokens, ThemeMode::Light);
    const Theme dark = Theme::fromTokens(tokens, ThemeMode::Dark);

    // Same recipe, different scheme: the tint tracks the theme.
    REQUIRE(dark.surfaceBrush(ColorRole::Surface).asAcrylic() != nullptr);
    CHECK(dark.surfaceBrush(ColorRole::Surface).asAcrylic()->tint.r !=
          light.surfaceBrush(ColorRole::Surface).asAcrylic()->tint.r);

    // `color()`/`brush()` keep reporting the plain colour: text on an acrylic
    // surface is drawn with the solid foreground, never with a backdrop brush.
    CHECK(light.color(ColorRole::Surface) == light.brush(ColorRole::Surface).asSolid()->color);
    CHECK(light.color(ColorRole::OnSurface) == light.brush(ColorRole::OnSurface).asSolid()->color);
}

TEST_CASE("High contrast paints surfaces flat", "[theme]") {
    const DesignTokens tokens = tokensWithAcrylicSurface();
    const Theme theme =
        Theme::fromTokens(tokens, ThemeMode::Light).withContrast(ContrastLevel::High);

    CHECK_FALSE(theme.surfaceMaterial(ColorRole::Surface).isBackdrop());
    REQUIRE(theme.surfaceBrush(ColorRole::Surface).asSolid() != nullptr);
    CHECK(theme.surfaceBrush(ColorRole::Surface).asSolid()->color ==
          theme.color(ColorRole::Surface));

    // Leaving high contrast brings the material back.
    const Theme back = theme.withContrast(ContrastLevel::Standard);
    CHECK(back.surfaceBrush(ColorRole::Surface).asAcrylic() != nullptr);
}
