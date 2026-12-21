// Jewel Everyday 配色方案（设计 10 §2.3）。语义表的每个角色都在此填充，色值来自
// 文档表格；本文件之外不出现调色板字面量。

#include "everyday_tokens.hpp"

namespace jewel::style::everyday::detail {

namespace {

ColorScheme makeLightScheme() {
    ColorScheme scheme;
    scheme[ColorRole::Primary] = hex(0x456F67);
    scheme[ColorRole::OnPrimary] = hex(0xFFFFFF);
    scheme[ColorRole::PrimaryContainer] = hex(0xDCEBE6);
    scheme[ColorRole::OnPrimaryContainer] = hex(0x35675D);
    scheme[ColorRole::Secondary] = hex(0x526C65);
    scheme[ColorRole::OnSecondary] = hex(0xFFFFFF);
    scheme[ColorRole::SecondaryContainer] = hex(0xDEEAE5);
    scheme[ColorRole::OnSecondaryContainer] = hex(0x314D42);
    scheme[ColorRole::Tertiary] = hex(0x59667A);
    scheme[ColorRole::OnTertiary] = hex(0xFFFFFF);
    scheme[ColorRole::TertiaryContainer] = hex(0xE2E9F4);
    scheme[ColorRole::OnTertiaryContainer] = hex(0x34445A);
    scheme[ColorRole::Surface] = hex(0xFAFBFC);
    scheme[ColorRole::OnSurface] = hex(0x252B31);
    scheme[ColorRole::SurfaceVariant] = hex(0xF0F2F4);
    scheme[ColorRole::OnSurfaceVariant] = hex(0x5E6A71);
    scheme[ColorRole::SurfaceDim] = hex(0xE8EDEE);
    scheme[ColorRole::SurfaceBright] = hex(0xFFFFFF);
    scheme[ColorRole::SurfaceContainerLowest] = hex(0xFFFFFF);
    scheme[ColorRole::SurfaceContainerLow] = hex(0xF7F8F9);
    scheme[ColorRole::SurfaceContainer] = hex(0xF0F2F4);
    scheme[ColorRole::SurfaceContainerHigh] = hex(0xEDF1F1);
    scheme[ColorRole::SurfaceContainerHighest] = hex(0xE5EBE9);
    scheme[ColorRole::Outline] = hex(0x71807E);
    scheme[ColorRole::OutlineVariant] = hex(0xE3E7EA);
    scheme[ColorRole::Error] = hex(0xB44747);
    scheme[ColorRole::OnError] = hex(0xFFFFFF);
    scheme[ColorRole::ErrorContainer] = hex(0xFBE7E5);
    scheme[ColorRole::OnErrorContainer] = hex(0x812B2B);
    scheme[ColorRole::Shadow] = hex(0x000000);
    scheme[ColorRole::Scrim] = hex(0x000000);
    scheme[ColorRole::InverseSurface] = hex(0x293439);
    scheme[ColorRole::InverseOnSurface] = hex(0xF1F5F3);
    scheme[ColorRole::InversePrimary] = hex(0xB7DDD0);
    return scheme;
}

ColorScheme makeDarkScheme() {
    ColorScheme scheme;
    scheme[ColorRole::Primary] = hex(0x85B8A9);
    scheme[ColorRole::OnPrimary] = hex(0x132C25);
    scheme[ColorRole::PrimaryContainer] = hex(0x344D46);
    scheme[ColorRole::OnPrimaryContainer] = hex(0xB7DDD0);
    scheme[ColorRole::Secondary] = hex(0xAECABF);
    scheme[ColorRole::OnSecondary] = hex(0x1B332C);
    scheme[ColorRole::SecondaryContainer] = hex(0x354B43);
    scheme[ColorRole::OnSecondaryContainer] = hex(0xC2DED2);
    scheme[ColorRole::Tertiary] = hex(0xBAC8DF);
    scheme[ColorRole::OnTertiary] = hex(0x1D2D40);
    scheme[ColorRole::TertiaryContainer] = hex(0x354458);
    scheme[ColorRole::OnTertiaryContainer] = hex(0xD4E1F7);
    scheme[ColorRole::Surface] = hex(0x252C30);
    scheme[ColorRole::OnSurface] = hex(0xEDF2F0);
    scheme[ColorRole::SurfaceVariant] = hex(0x20272B);
    scheme[ColorRole::OnSurfaceVariant] = hex(0xAEBDB8);
    scheme[ColorRole::SurfaceDim] = hex(0x1C2225);
    scheme[ColorRole::SurfaceBright] = hex(0x354044);
    scheme[ColorRole::SurfaceContainerLowest] = hex(0x30383C);
    scheme[ColorRole::SurfaceContainerLow] = hex(0x293135);
    scheme[ColorRole::SurfaceContainer] = hex(0x30383C);
    scheme[ColorRole::SurfaceContainerHigh] = hex(0x354044);
    scheme[ColorRole::SurfaceContainerHighest] = hex(0x3B484B);
    scheme[ColorRole::Outline] = hex(0x82918C);
    scheme[ColorRole::OutlineVariant] = hex(0x3A4549);
    scheme[ColorRole::Error] = hex(0xFFB4AB);
    scheme[ColorRole::OnError] = hex(0x5C1111);
    scheme[ColorRole::ErrorContainer] = hex(0x5B3030);
    scheme[ColorRole::OnErrorContainer] = hex(0xFFDAD6);
    scheme[ColorRole::Shadow] = hex(0x000000);
    scheme[ColorRole::Scrim] = hex(0x000000);
    scheme[ColorRole::InverseSurface] = hex(0xDCE6E1);
    scheme[ColorRole::InverseOnSurface] = hex(0x23302A);
    scheme[ColorRole::InversePrimary] = hex(0x35675D);
    return scheme;
}

// 高对比度是固定的系统色基线：黑底、黄主色、青第三色，所有内容取极值对比。
ColorScheme makeHighContrastScheme() {
    ColorScheme scheme;
    scheme[ColorRole::Primary] = hex(0xFFFF00);
    scheme[ColorRole::OnPrimary] = hex(0x000000);
    scheme[ColorRole::PrimaryContainer] = hex(0xFFFF00);
    scheme[ColorRole::OnPrimaryContainer] = hex(0x000000);
    scheme[ColorRole::Secondary] = hex(0xFFFFFF);
    scheme[ColorRole::OnSecondary] = hex(0x000000);
    scheme[ColorRole::SecondaryContainer] = hex(0xFFFFFF);
    scheme[ColorRole::OnSecondaryContainer] = hex(0x000000);
    scheme[ColorRole::Tertiary] = hex(0x00FFFF);
    scheme[ColorRole::OnTertiary] = hex(0x000000);
    scheme[ColorRole::TertiaryContainer] = hex(0x00FFFF);
    scheme[ColorRole::OnTertiaryContainer] = hex(0x000000);
    scheme[ColorRole::Surface] = hex(0x000000);
    scheme[ColorRole::OnSurface] = hex(0xFFFFFF);
    scheme[ColorRole::SurfaceVariant] = hex(0x000000);
    scheme[ColorRole::OnSurfaceVariant] = hex(0xFFFFFF);
    scheme[ColorRole::SurfaceDim] = hex(0x000000);
    scheme[ColorRole::SurfaceBright] = hex(0x000000);
    scheme[ColorRole::SurfaceContainerLowest] = hex(0x000000);
    scheme[ColorRole::SurfaceContainerLow] = hex(0x000000);
    scheme[ColorRole::SurfaceContainer] = hex(0x000000);
    scheme[ColorRole::SurfaceContainerHigh] = hex(0x000000);
    scheme[ColorRole::SurfaceContainerHighest] = hex(0x000000);
    scheme[ColorRole::Outline] = hex(0xFFFFFF);
    scheme[ColorRole::OutlineVariant] = hex(0xFFFFFF);
    scheme[ColorRole::Error] = hex(0xFF8080);
    scheme[ColorRole::OnError] = hex(0x000000);
    scheme[ColorRole::ErrorContainer] = hex(0xFF8080);
    scheme[ColorRole::OnErrorContainer] = hex(0x000000);
    scheme[ColorRole::Shadow] = hex(0x000000);
    scheme[ColorRole::Scrim] = hex(0x000000);
    scheme[ColorRole::InverseSurface] = hex(0xFFFFFF);
    scheme[ColorRole::InverseOnSurface] = hex(0x000000);
    scheme[ColorRole::InversePrimary] = hex(0x000000);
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

} // namespace jewel::style::everyday::detail
