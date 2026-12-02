#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/design_pack.hpp>
#include <jewel/text/font_family.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace jewel::style {

namespace {

Color rgb(std::uint32_t value) {
    return Color::fromHex(value);
}

TypeStyle makeType(float size, float lineHeight, FontWeight weight) {
    TypeStyle style;
    style.font = Font::systemUI(size).withWeight(weight);
    style.lineHeight = lineHeight / size;
    style.letterSpacing = 0.0f;
    return style;
}

ElevationStyle makeElevation(float blur, float offsetY, float shadowAlpha, float tint) {
    ElevationStyle style;
    style.shadow = SolidBrush{Color{0.0f, 0.0f, 0.0f, shadowAlpha}};
    style.shadowBlur = blur;
    style.shadowOffset = Point{0.0f, offsetY};
    style.surfaceTint = tint;
    return style;
}

MotionSpec makeMotion(std::int64_t milliseconds, Easing easing) {
    return MotionSpec{Duration{milliseconds}, easing};
}

ColorScheme makeLightScheme() {
    ColorScheme scheme;
    scheme[ColorRole::Primary] = rgb(0x2C5AA0);
    scheme[ColorRole::OnPrimary] = rgb(0xFFFFFF);
    scheme[ColorRole::PrimaryContainer] = rgb(0xD6E2F5);
    scheme[ColorRole::OnPrimaryContainer] = rgb(0x0B1B33);
    scheme[ColorRole::Secondary] = rgb(0x52606D);
    scheme[ColorRole::OnSecondary] = rgb(0xFFFFFF);
    scheme[ColorRole::SecondaryContainer] = rgb(0xDDE3E8);
    scheme[ColorRole::OnSecondaryContainer] = rgb(0x14191F);
    scheme[ColorRole::Tertiary] = rgb(0x5B5EA6);
    scheme[ColorRole::OnTertiary] = rgb(0xFFFFFF);
    scheme[ColorRole::TertiaryContainer] = rgb(0xE0E0F5);
    scheme[ColorRole::OnTertiaryContainer] = rgb(0x161733);
    scheme[ColorRole::Surface] = rgb(0xFAFAFA);
    scheme[ColorRole::OnSurface] = rgb(0x1A1C1E);
    scheme[ColorRole::SurfaceVariant] = rgb(0xE2E2E6);
    scheme[ColorRole::OnSurfaceVariant] = rgb(0x44474A);
    scheme[ColorRole::SurfaceDim] = rgb(0xDADADC);
    scheme[ColorRole::SurfaceBright] = rgb(0xFAFAFA);
    scheme[ColorRole::SurfaceContainerLowest] = rgb(0xFFFFFF);
    scheme[ColorRole::SurfaceContainerLow] = rgb(0xF4F4F6);
    scheme[ColorRole::SurfaceContainer] = rgb(0xEEEEF1);
    scheme[ColorRole::SurfaceContainerHigh] = rgb(0xE8E8EC);
    scheme[ColorRole::SurfaceContainerHighest] = rgb(0xE2E2E6);
    scheme[ColorRole::Outline] = rgb(0x74777A);
    scheme[ColorRole::OutlineVariant] = rgb(0xC4C6CA);
    scheme[ColorRole::Error] = rgb(0xB3261E);
    scheme[ColorRole::OnError] = rgb(0xFFFFFF);
    scheme[ColorRole::ErrorContainer] = rgb(0xF9DEDC);
    scheme[ColorRole::OnErrorContainer] = rgb(0x410E0B);
    scheme[ColorRole::Shadow] = rgb(0x000000);
    scheme[ColorRole::Scrim] = rgb(0x000000);
    scheme[ColorRole::InverseSurface] = rgb(0x2F3033);
    scheme[ColorRole::InverseOnSurface] = rgb(0xF1F0F4);
    scheme[ColorRole::InversePrimary] = rgb(0xAEC6FF);
    return scheme;
}

ColorScheme makeDarkScheme() {
    ColorScheme scheme;
    scheme[ColorRole::Primary] = rgb(0xAEC6FF);
    scheme[ColorRole::OnPrimary] = rgb(0x10294D);
    scheme[ColorRole::PrimaryContainer] = rgb(0x2C4675);
    scheme[ColorRole::OnPrimaryContainer] = rgb(0xD6E2F5);
    scheme[ColorRole::Secondary] = rgb(0xBFC8D0);
    scheme[ColorRole::OnSecondary] = rgb(0x29313A);
    scheme[ColorRole::SecondaryContainer] = rgb(0x3F4750);
    scheme[ColorRole::OnSecondaryContainer] = rgb(0xDDE3E8);
    scheme[ColorRole::Tertiary] = rgb(0xC3C3F0);
    scheme[ColorRole::OnTertiary] = rgb(0x2D2E50);
    scheme[ColorRole::TertiaryContainer] = rgb(0x44456E);
    scheme[ColorRole::OnTertiaryContainer] = rgb(0xE0E0F5);
    scheme[ColorRole::Surface] = rgb(0x121316);
    scheme[ColorRole::OnSurface] = rgb(0xE3E2E6);
    scheme[ColorRole::SurfaceVariant] = rgb(0x44474A);
    scheme[ColorRole::OnSurfaceVariant] = rgb(0xC4C6CA);
    scheme[ColorRole::SurfaceDim] = rgb(0x121316);
    scheme[ColorRole::SurfaceBright] = rgb(0x38393C);
    scheme[ColorRole::SurfaceContainerLowest] = rgb(0x0D0E10);
    scheme[ColorRole::SurfaceContainerLow] = rgb(0x1A1B1E);
    scheme[ColorRole::SurfaceContainer] = rgb(0x1E1F22);
    scheme[ColorRole::SurfaceContainerHigh] = rgb(0x292A2D);
    scheme[ColorRole::SurfaceContainerHighest] = rgb(0x333437);
    scheme[ColorRole::Outline] = rgb(0x8E9093);
    scheme[ColorRole::OutlineVariant] = rgb(0x44474A);
    scheme[ColorRole::Error] = rgb(0xFFB4AB);
    scheme[ColorRole::OnError] = rgb(0x690005);
    scheme[ColorRole::ErrorContainer] = rgb(0x93000A);
    scheme[ColorRole::OnErrorContainer] = rgb(0xFFDAD6);
    scheme[ColorRole::Shadow] = rgb(0x000000);
    scheme[ColorRole::Scrim] = rgb(0x000000);
    scheme[ColorRole::InverseSurface] = rgb(0xE3E2E6);
    scheme[ColorRole::InverseOnSurface] = rgb(0x2F3033);
    scheme[ColorRole::InversePrimary] = rgb(0x2C5AA0);
    return scheme;
}

ColorScheme makeHighContrastScheme() {
    ColorScheme scheme;
    scheme[ColorRole::Primary] = rgb(0x00305F);
    scheme[ColorRole::OnPrimary] = rgb(0xFFFFFF);
    scheme[ColorRole::PrimaryContainer] = rgb(0x004A8F);
    scheme[ColorRole::OnPrimaryContainer] = rgb(0xFFFFFF);
    scheme[ColorRole::Secondary] = rgb(0x2A3138);
    scheme[ColorRole::OnSecondary] = rgb(0xFFFFFF);
    scheme[ColorRole::SecondaryContainer] = rgb(0x414A53);
    scheme[ColorRole::OnSecondaryContainer] = rgb(0xFFFFFF);
    scheme[ColorRole::Tertiary] = rgb(0x2C2D6B);
    scheme[ColorRole::OnTertiary] = rgb(0xFFFFFF);
    scheme[ColorRole::TertiaryContainer] = rgb(0x46478A);
    scheme[ColorRole::OnTertiaryContainer] = rgb(0xFFFFFF);
    scheme[ColorRole::Surface] = rgb(0xFFFFFF);
    scheme[ColorRole::OnSurface] = rgb(0x000000);
    scheme[ColorRole::SurfaceVariant] = rgb(0xE6E6E6);
    scheme[ColorRole::OnSurfaceVariant] = rgb(0x1A1A1A);
    scheme[ColorRole::SurfaceDim] = rgb(0xE6E6E6);
    scheme[ColorRole::SurfaceBright] = rgb(0xFFFFFF);
    scheme[ColorRole::SurfaceContainerLowest] = rgb(0xFFFFFF);
    scheme[ColorRole::SurfaceContainerLow] = rgb(0xF5F5F5);
    scheme[ColorRole::SurfaceContainer] = rgb(0xEFEFEF);
    scheme[ColorRole::SurfaceContainerHigh] = rgb(0xE9E9E9);
    scheme[ColorRole::SurfaceContainerHighest] = rgb(0xE3E3E3);
    scheme[ColorRole::Outline] = rgb(0x000000);
    scheme[ColorRole::OutlineVariant] = rgb(0x4D4D4D);
    scheme[ColorRole::Error] = rgb(0x8C0009);
    scheme[ColorRole::OnError] = rgb(0xFFFFFF);
    scheme[ColorRole::ErrorContainer] = rgb(0xB3261E);
    scheme[ColorRole::OnErrorContainer] = rgb(0xFFFFFF);
    scheme[ColorRole::Shadow] = rgb(0x000000);
    scheme[ColorRole::Scrim] = rgb(0x000000);
    scheme[ColorRole::InverseSurface] = rgb(0x000000);
    scheme[ColorRole::InverseOnSurface] = rgb(0xFFFFFF);
    scheme[ColorRole::InversePrimary] = rgb(0xAEC6FF);
    return scheme;
}

DesignTokens makeBaselineTokens() {
    DesignTokens tokens;
    tokens.name = "baseline";
    tokens.light = makeLightScheme();
    tokens.dark = makeDarkScheme();
    tokens.highContrast = makeHighContrastScheme();

    // Sizes and line heights follow design 08 §5.2; every step shares the platform
    // UI family, so a pack only swaps sizes/weights here.
    tokens.typography = {
        makeType(57.0f, 64.0f, FontWeight::Regular),
        makeType(45.0f, 52.0f, FontWeight::Regular),
        makeType(36.0f, 44.0f, FontWeight::Regular),
        makeType(32.0f, 40.0f, FontWeight::Regular),
        makeType(28.0f, 36.0f, FontWeight::Regular),
        makeType(24.0f, 32.0f, FontWeight::Regular),
        makeType(22.0f, 28.0f, FontWeight::Regular),
        makeType(16.0f, 24.0f, FontWeight::Medium),
        makeType(14.0f, 20.0f, FontWeight::Medium),
        makeType(16.0f, 24.0f, FontWeight::Regular),
        makeType(14.0f, 20.0f, FontWeight::Regular),
        makeType(12.0f, 16.0f, FontWeight::Regular),
        makeType(14.0f, 20.0f, FontWeight::Medium),
        makeType(12.0f, 16.0f, FontWeight::Medium),
        makeType(11.0f, 16.0f, FontWeight::Medium),
    };

    tokens.shape = ShapeTokens{0.0f, 4.0f, 8.0f, 12.0f, 16.0f, 28.0f, 0.5f};

    tokens.elevation = {
        makeElevation(0.0f, 0.0f, 0.0f, 0.0f),
        makeElevation(1.0f, 1.0f, 0.12f, 0.05f),
        makeElevation(3.0f, 2.0f, 0.16f, 0.08f),
        makeElevation(6.0f, 3.0f, 0.19f, 0.11f),
        makeElevation(8.0f, 4.0f, 0.21f, 0.12f),
        makeElevation(12.0f, 6.0f, 0.24f, 0.14f),
    };

    tokens.motion = {
        makeMotion(500, Easing{0.2f, 0.0f, 0.0f, 1.0f}),
        makeMotion(400, Easing{0.05f, 0.7f, 0.1f, 1.0f}),
        makeMotion(200, Easing{0.3f, 0.0f, 0.8f, 0.15f}),
        makeMotion(300, Easing{0.2f, 0.0f, 0.0f, 1.0f}),
        makeMotion(250, Easing{0.0f, 0.0f, 0.0f, 1.0f}),
        makeMotion(200, Easing{0.3f, 0.0f, 1.0f, 1.0f}),
        makeMotion(200, Easing::linear()),
    };

    tokens.stateLayers = StateLayerTokens{0.08f, 0.12f, 0.12f, 0.16f};
    tokens.densityScale = 1.0f;
    tokens.defaultBackdrop = WindowBackdrop::None;
    tokens.accent = tokens.light[ColorRole::Primary];
    return tokens;
}

} // namespace

float ShapeTokens::radius(ShapeScale scale) const noexcept {
    switch (scale) {
    case ShapeScale::None:
        return none;
    case ShapeScale::ExtraSmall:
        return extraSmall;
    case ShapeScale::Small:
        return small;
    case ShapeScale::Medium:
        return medium;
    case ShapeScale::Large:
        return large;
    case ShapeScale::ExtraLarge:
        return extraLarge;
    case ShapeScale::Full:
        break;
    }
    return 0.0f;
}

float ShapeTokens::radius(ShapeScale scale, float shorterSide) const noexcept {
    if (scale == ShapeScale::Full) {
        return (std::max)(shorterSide, 0.0f) * fullFactor;
    }
    return radius(scale);
}

float StateLayerTokens::opacity(StateLayer layer) const noexcept {
    switch (layer) {
    case StateLayer::Hover:
        return hover;
    case StateLayer::Focus:
        return focus;
    case StateLayer::Pressed:
        return pressed;
    case StateLayer::Dragged:
        return dragged;
    }
    return 0.0f;
}

const DesignTokens& baselineDesignTokens() noexcept {
    // Function local static: no global construction order dependency (design 08 §3.2).
    static const DesignTokens tokens = makeBaselineTokens();
    return tokens;
}

} // namespace jewel::style
