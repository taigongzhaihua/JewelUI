// Material 3 baseline colour schemes (design 08 §5.1). Every role of the semantic
// table is filled here, so a control can read any role in any mode; the values are the
// MD3 baseline palette, which is why no hex literal appears outside this file.

#include "md3_tokens.hpp"

namespace jewel::style::md3::detail {

namespace {

ColorScheme makeLightScheme() {
    ColorScheme scheme;
    scheme[ColorRole::Primary] = hex(0x6750A4);
    scheme[ColorRole::OnPrimary] = hex(0xFFFFFF);
    scheme[ColorRole::PrimaryContainer] = hex(0xEADDFF);
    scheme[ColorRole::OnPrimaryContainer] = hex(0x21005D);
    scheme[ColorRole::Secondary] = hex(0x625B71);
    scheme[ColorRole::OnSecondary] = hex(0xFFFFFF);
    scheme[ColorRole::SecondaryContainer] = hex(0xE8DEF8);
    scheme[ColorRole::OnSecondaryContainer] = hex(0x1D192B);
    scheme[ColorRole::Tertiary] = hex(0x7D5260);
    scheme[ColorRole::OnTertiary] = hex(0xFFFFFF);
    scheme[ColorRole::TertiaryContainer] = hex(0xFFD8E4);
    scheme[ColorRole::OnTertiaryContainer] = hex(0x31111D);
    scheme[ColorRole::Surface] = hex(0xFEF7FF);
    scheme[ColorRole::OnSurface] = hex(0x1D1B20);
    scheme[ColorRole::SurfaceVariant] = hex(0xE7E0EC);
    scheme[ColorRole::OnSurfaceVariant] = hex(0x49454F);
    scheme[ColorRole::SurfaceDim] = hex(0xDED8E1);
    scheme[ColorRole::SurfaceBright] = hex(0xFEF7FF);
    scheme[ColorRole::SurfaceContainerLowest] = hex(0xFFFFFF);
    scheme[ColorRole::SurfaceContainerLow] = hex(0xF7F2FA);
    scheme[ColorRole::SurfaceContainer] = hex(0xF3EDF7);
    scheme[ColorRole::SurfaceContainerHigh] = hex(0xECE6F0);
    scheme[ColorRole::SurfaceContainerHighest] = hex(0xE6E0E9);
    scheme[ColorRole::Outline] = hex(0x79747E);
    scheme[ColorRole::OutlineVariant] = hex(0xCAC4D0);
    scheme[ColorRole::Error] = hex(0xB3261E);
    scheme[ColorRole::OnError] = hex(0xFFFFFF);
    scheme[ColorRole::ErrorContainer] = hex(0xF9DEDC);
    scheme[ColorRole::OnErrorContainer] = hex(0x410E0B);
    scheme[ColorRole::Shadow] = hex(0x000000);
    scheme[ColorRole::Scrim] = hex(0x000000);
    scheme[ColorRole::InverseSurface] = hex(0x322F35);
    scheme[ColorRole::InverseOnSurface] = hex(0xF5EFF7);
    scheme[ColorRole::InversePrimary] = hex(0xD0BCFF);
    return scheme;
}

ColorScheme makeDarkScheme() {
    ColorScheme scheme;
    scheme[ColorRole::Primary] = hex(0xD0BCFF);
    scheme[ColorRole::OnPrimary] = hex(0x381E72);
    scheme[ColorRole::PrimaryContainer] = hex(0x4F378B);
    scheme[ColorRole::OnPrimaryContainer] = hex(0xEADDFF);
    scheme[ColorRole::Secondary] = hex(0xCCC2DC);
    scheme[ColorRole::OnSecondary] = hex(0x332D41);
    scheme[ColorRole::SecondaryContainer] = hex(0x4A4458);
    scheme[ColorRole::OnSecondaryContainer] = hex(0xE8DEF8);
    scheme[ColorRole::Tertiary] = hex(0xEFB8C8);
    scheme[ColorRole::OnTertiary] = hex(0x492532);
    scheme[ColorRole::TertiaryContainer] = hex(0x633B48);
    scheme[ColorRole::OnTertiaryContainer] = hex(0xFFD8E4);
    scheme[ColorRole::Surface] = hex(0x141218);
    scheme[ColorRole::OnSurface] = hex(0xE6E0E9);
    scheme[ColorRole::SurfaceVariant] = hex(0x49454F);
    scheme[ColorRole::OnSurfaceVariant] = hex(0xCAC4D0);
    scheme[ColorRole::SurfaceDim] = hex(0x141218);
    scheme[ColorRole::SurfaceBright] = hex(0x3B383E);
    scheme[ColorRole::SurfaceContainerLowest] = hex(0x0F0D13);
    scheme[ColorRole::SurfaceContainerLow] = hex(0x1D1B20);
    scheme[ColorRole::SurfaceContainer] = hex(0x211F26);
    scheme[ColorRole::SurfaceContainerHigh] = hex(0x2B2930);
    scheme[ColorRole::SurfaceContainerHighest] = hex(0x36343B);
    scheme[ColorRole::Outline] = hex(0x938F99);
    scheme[ColorRole::OutlineVariant] = hex(0x49454F);
    scheme[ColorRole::Error] = hex(0xF2B8B5);
    scheme[ColorRole::OnError] = hex(0x601410);
    scheme[ColorRole::ErrorContainer] = hex(0x8C1D18);
    scheme[ColorRole::OnErrorContainer] = hex(0xF9DEDC);
    scheme[ColorRole::Shadow] = hex(0x000000);
    scheme[ColorRole::Scrim] = hex(0x000000);
    scheme[ColorRole::InverseSurface] = hex(0xE6E0E9);
    scheme[ColorRole::InverseOnSurface] = hex(0x313033);
    scheme[ColorRole::InversePrimary] = hex(0x6750A4);
    return scheme;
}

/// MD3 does not publish a high-contrast scheme, so this one keeps the baseline hues and
/// pushes every pair to the extreme: maximum text contrast, containers dark enough for
/// white text, and outlines at full strength (design 08 §5.1, WCAG AA).
ColorScheme makeHighContrastScheme() {
    ColorScheme scheme;
    scheme[ColorRole::Primary] = hex(0x4F378B);
    scheme[ColorRole::OnPrimary] = hex(0xFFFFFF);
    scheme[ColorRole::PrimaryContainer] = hex(0x21005D);
    scheme[ColorRole::OnPrimaryContainer] = hex(0xFFFFFF);
    scheme[ColorRole::Secondary] = hex(0x4A4458);
    scheme[ColorRole::OnSecondary] = hex(0xFFFFFF);
    scheme[ColorRole::SecondaryContainer] = hex(0x1D192B);
    scheme[ColorRole::OnSecondaryContainer] = hex(0xFFFFFF);
    scheme[ColorRole::Tertiary] = hex(0x633B48);
    scheme[ColorRole::OnTertiary] = hex(0xFFFFFF);
    scheme[ColorRole::TertiaryContainer] = hex(0x31111D);
    scheme[ColorRole::OnTertiaryContainer] = hex(0xFFFFFF);
    scheme[ColorRole::Surface] = hex(0xFFFFFF);
    scheme[ColorRole::OnSurface] = hex(0x000000);
    scheme[ColorRole::SurfaceVariant] = hex(0xE7E0EC);
    scheme[ColorRole::OnSurfaceVariant] = hex(0x1D1B20);
    scheme[ColorRole::SurfaceDim] = hex(0xE7E0EC);
    scheme[ColorRole::SurfaceBright] = hex(0xFFFFFF);
    scheme[ColorRole::SurfaceContainerLowest] = hex(0xFFFFFF);
    scheme[ColorRole::SurfaceContainerLow] = hex(0xF7F2FA);
    scheme[ColorRole::SurfaceContainer] = hex(0xF3EDF7);
    scheme[ColorRole::SurfaceContainerHigh] = hex(0xECE6F0);
    scheme[ColorRole::SurfaceContainerHighest] = hex(0xE6E0E9);
    scheme[ColorRole::Outline] = hex(0x1D1B20);
    scheme[ColorRole::OutlineVariant] = hex(0x49454F);
    scheme[ColorRole::Error] = hex(0x8C1D18);
    scheme[ColorRole::OnError] = hex(0xFFFFFF);
    scheme[ColorRole::ErrorContainer] = hex(0x410E0B);
    scheme[ColorRole::OnErrorContainer] = hex(0xFFFFFF);
    scheme[ColorRole::Shadow] = hex(0x000000);
    scheme[ColorRole::Scrim] = hex(0x000000);
    scheme[ColorRole::InverseSurface] = hex(0x000000);
    scheme[ColorRole::InverseOnSurface] = hex(0xFFFFFF);
    scheme[ColorRole::InversePrimary] = hex(0xD0BCFF);
    return scheme;
}

} // namespace

ColorScheme lightScheme() {
    return makeLightScheme();
}

ColorScheme darkScheme() {
    return makeDarkScheme();
}

ColorScheme highContrastScheme() {
    return makeHighContrastScheme();
}

} // namespace jewel::style::md3::detail
