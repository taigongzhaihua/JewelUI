// Jewel Everyday 配色方案（设计 10 §2.3）。语义表的每个角色都在此填充，色值来自
// 文档表格；本文件之外不出现调色板字面量。

#include "everyday_tokens.hpp"

namespace jewel::style::everyday::detail {

namespace {

ColorScheme makeLightScheme() {
    ColorScheme scheme;
    scheme[ColorRole::Primary] = hex(0x0F6D69);
    scheme[ColorRole::OnPrimary] = hex(0xFFFFFF);
    scheme[ColorRole::PrimaryContainer] = hex(0xC7F2EC);
    scheme[ColorRole::OnPrimaryContainer] = hex(0x06433F);
    scheme[ColorRole::Secondary] = hex(0x445C9C);
    scheme[ColorRole::OnSecondary] = hex(0xFFFFFF);
    scheme[ColorRole::SecondaryContainer] = hex(0xDCE5FF);
    scheme[ColorRole::OnSecondaryContainer] = hex(0x23396D);
    scheme[ColorRole::Tertiary] = hex(0x6B4DA8);
    scheme[ColorRole::OnTertiary] = hex(0xFFFFFF);
    scheme[ColorRole::TertiaryContainer] = hex(0xEDE1FF);
    scheme[ColorRole::OnTertiaryContainer] = hex(0x432A73);
    scheme[ColorRole::Surface] = hex(0xF5FAFB);
    scheme[ColorRole::OnSurface] = hex(0x102227);
    scheme[ColorRole::SurfaceVariant] = hex(0xE8F1F4);
    scheme[ColorRole::OnSurfaceVariant] = hex(0x465F67);
    scheme[ColorRole::SurfaceDim] = hex(0xDCE8EC);
    scheme[ColorRole::SurfaceBright] = hex(0xFFFFFF);
    scheme[ColorRole::SurfaceContainerLowest] = hex(0xFFFFFF);
    scheme[ColorRole::SurfaceContainerLow] = hex(0xEFF7F9);
    scheme[ColorRole::SurfaceContainer] = hex(0xE6F1F4);
    scheme[ColorRole::SurfaceContainerHigh] = hex(0xDEECF0);
    scheme[ColorRole::SurfaceContainerHighest] = hex(0xD4E6EB);
    scheme[ColorRole::Outline] = hex(0x627B83);
    scheme[ColorRole::OutlineVariant] = hex(0xC4D8DE);
    scheme[ColorRole::Error] = hex(0xB3261E);
    scheme[ColorRole::OnError] = hex(0xFFFFFF);
    scheme[ColorRole::ErrorContainer] = hex(0xFFE2DF);
    scheme[ColorRole::OnErrorContainer] = hex(0x7A1414);
    scheme[ColorRole::Shadow] = hex(0x000000);
    scheme[ColorRole::Scrim] = hex(0x000000);
    scheme[ColorRole::InverseSurface] = hex(0x142B31);
    scheme[ColorRole::InverseOnSurface] = hex(0xE8F4F3);
    scheme[ColorRole::InversePrimary] = hex(0x7DDAD0);
    return scheme;
}

ColorScheme makeDarkScheme() {
    ColorScheme scheme;
    scheme[ColorRole::Primary] = hex(0x5ED8C7);
    scheme[ColorRole::OnPrimary] = hex(0x003732);
    scheme[ColorRole::PrimaryContainer] = hex(0x1D4B46);
    scheme[ColorRole::OnPrimaryContainer] = hex(0xA8F2E8);
    scheme[ColorRole::Secondary] = hex(0xB8C8FF);
    scheme[ColorRole::OnSecondary] = hex(0x1B2D5E);
    scheme[ColorRole::SecondaryContainer] = hex(0x33477A);
    scheme[ColorRole::OnSecondaryContainer] = hex(0xDCE5FF);
    scheme[ColorRole::Tertiary] = hex(0xD4B8FF);
    scheme[ColorRole::OnTertiary] = hex(0x3B1F66);
    scheme[ColorRole::TertiaryContainer] = hex(0x4E3580);
    scheme[ColorRole::OnTertiaryContainer] = hex(0xEDDFFF);
    scheme[ColorRole::Surface] = hex(0x101C21);
    scheme[ColorRole::OnSurface] = hex(0xE1F0F1);
    scheme[ColorRole::SurfaceVariant] = hex(0x0C181D);
    scheme[ColorRole::OnSurfaceVariant] = hex(0xA3BEC3);
    scheme[ColorRole::SurfaceDim] = hex(0x0A1216);
    scheme[ColorRole::SurfaceBright] = hex(0x28414A);
    scheme[ColorRole::SurfaceContainerLowest] = hex(0x132228);
    scheme[ColorRole::SurfaceContainerLow] = hex(0x17282F);
    scheme[ColorRole::SurfaceContainer] = hex(0x1B2F36);
    scheme[ColorRole::SurfaceContainerHigh] = hex(0x20363E);
    scheme[ColorRole::SurfaceContainerHighest] = hex(0x263F48);
    scheme[ColorRole::Outline] = hex(0x7E9CA3);
    scheme[ColorRole::OutlineVariant] = hex(0x344E57);
    scheme[ColorRole::Error] = hex(0xFFB3AD);
    scheme[ColorRole::OnError] = hex(0x680D0D);
    scheme[ColorRole::ErrorContainer] = hex(0x6B2424);
    scheme[ColorRole::OnErrorContainer] = hex(0xFFDAD7);
    scheme[ColorRole::Shadow] = hex(0x000000);
    scheme[ColorRole::Scrim] = hex(0x000000);
    scheme[ColorRole::InverseSurface] = hex(0xE1F0F1);
    scheme[ColorRole::InverseOnSurface] = hex(0x102227);
    scheme[ColorRole::InversePrimary] = hex(0x0F6D69);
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
