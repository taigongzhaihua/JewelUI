// Jewel Everyday 设计包的表检查：调色板完整性、文本/边界对比度、字号、形状、
// 高度与动效 token 与文档表格一致（设计 10 §2）。

#include <jewel/graphics/color.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/active_design.hpp>
#include <jewel/style/everyday.hpp>
#include <jewel/style/theme.hpp>

#include <algorithm>
#include <array>
#include <catch_amalgamated.hpp>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#if defined(JEWEL_DESIGN_IS_EVERYDAY)

using jewel::Color;
using jewel::Theme;
using jewel::ThemeMode;
using jewel::style::ColorRole;
using jewel::style::ColorScheme;
using jewel::style::ContrastLevel;
using jewel::style::DesignPack;
using jewel::style::DesignTokens;
using jewel::style::ElevationLevel;
using jewel::style::kColorRoleCount;
using jewel::style::MotionToken;
using jewel::style::ShapeScale;
using jewel::style::TypeScale;

namespace {

float luminance(const Color& color) {
    return 0.2126f * color.r + 0.7152f * color.g + 0.0722f * color.b;
}

float contrastRatio(const Color& first, const Color& second) {
    const float lighter = std::max(luminance(first), luminance(second));
    const float darker = std::min(luminance(first), luminance(second));
    return (lighter + 0.05f) / (darker + 0.05f);
}

const std::vector<std::pair<ColorRole, ColorRole>>& textPairs() {
    static const std::vector<std::pair<ColorRole, ColorRole>> pairs = {
        {ColorRole::OnPrimary, ColorRole::Primary},
        {ColorRole::OnPrimaryContainer, ColorRole::PrimaryContainer},
        {ColorRole::OnSecondary, ColorRole::Secondary},
        {ColorRole::OnSecondaryContainer, ColorRole::SecondaryContainer},
        {ColorRole::OnTertiary, ColorRole::Tertiary},
        {ColorRole::OnTertiaryContainer, ColorRole::TertiaryContainer},
        {ColorRole::OnSurface, ColorRole::Surface},
        {ColorRole::OnSurfaceVariant, ColorRole::SurfaceVariant},
        {ColorRole::OnError, ColorRole::Error},
        {ColorRole::OnErrorContainer, ColorRole::ErrorContainer},
        {ColorRole::InverseOnSurface, ColorRole::InverseSurface},
    };
    return pairs;
}

struct NamedScheme {
    const char* name;
    const ColorScheme& scheme;
};

std::array<NamedScheme, 3> schemes(const DesignTokens& tokens) {
    return {NamedScheme{"light", tokens.light},
            NamedScheme{"dark", tokens.dark},
            NamedScheme{"highContrast", tokens.highContrast}};
}

} // namespace

TEST_CASE("The everyday pack names itself and is active in everyday builds", "[everyday]") {
    static_assert(DesignPack<jewel::style::everyday::Design>);
    CHECK(jewel::style::everyday::Design::name() == "everyday");
    CHECK(jewel::style::kActiveDesignName == JEWEL_DESIGN_NAME);

    const DesignTokens& tokens = jewel::style::everyday::Design::tokens();
    CHECK(tokens.name == "everyday");
#if defined(JEWEL_DESIGN_IS_EVERYDAY)
    CHECK(jewel::style::ActiveDesign::name() == "everyday");
    CHECK(jewel::style::kActiveDesignName == "everyday");
    CHECK(&tokens == &jewel::style::ActiveDesign::tokens());
#else
    CHECK(jewel::style::ActiveDesign::name() != "everyday");
#endif
}

TEST_CASE("Every Everyday scheme fills every role opaquely", "[everyday]") {
    const DesignTokens& tokens = jewel::style::everyday::Design::tokens();
    for (const NamedScheme& entry : schemes(tokens)) {
        INFO(entry.name);
        for (std::size_t index = 0; index < kColorRoleCount; ++index) {
            INFO("role index " << index);
            CHECK(entry.scheme.roles[index].a >= 1.0f);
        }
        CHECK(entry.scheme[ColorRole::Shadow].r == 0.0f);
        CHECK(entry.scheme[ColorRole::Scrim].b == 0.0f);
        CHECK(entry.scheme[ColorRole::OnSurface] != entry.scheme[ColorRole::Surface]);
        CHECK(entry.scheme[ColorRole::OnPrimary] != entry.scheme[ColorRole::Primary]);
    }
}

TEST_CASE("Everyday text pairs meet WCAG AA and boundaries meet 3:1", "[everyday]") {
    const DesignTokens& tokens = jewel::style::everyday::Design::tokens();
    for (const NamedScheme& entry : schemes(tokens)) {
        INFO(entry.name);
        for (const auto& [foreground, background] : textPairs()) {
            INFO("pair " << static_cast<int>(foreground) << " on "
                         << static_cast<int>(background));
            CHECK(contrastRatio(entry.scheme[foreground], entry.scheme[background]) >= 4.5f);
        }
        CHECK(contrastRatio(entry.scheme[ColorRole::Outline], entry.scheme[ColorRole::Surface]) >=
              3.0f);
        CHECK(contrastRatio(entry.scheme[ColorRole::Outline],
                            entry.scheme[ColorRole::SurfaceContainerLowest]) >= 3.0f);
        CHECK(contrastRatio(entry.scheme[ColorRole::Primary], entry.scheme[ColorRole::Surface]) >=
              3.0f);
    }
    // 浅色与深色确实互换：文本落在色阶的另一端。
    CHECK(luminance(tokens.light[ColorRole::OnSurface]) <
          luminance(tokens.light[ColorRole::Surface]));
    CHECK(luminance(tokens.dark[ColorRole::OnSurface]) >
          luminance(tokens.dark[ColorRole::Surface]));
}

TEST_CASE("The Everyday palette uses the documented serene teal accent", "[everyday]") {
    const DesignTokens& tokens = jewel::style::everyday::Design::tokens();
    const Color primary = tokens.light[ColorRole::Primary];
    const Color expected = Color::fromHex(0x456F67);
    CHECK(primary.r == expected.r);
    CHECK(primary.g == expected.g);
    CHECK(primary.b == expected.b);
    CHECK(tokens.light[ColorRole::Surface] == Color::fromHex(0xFAFBFC));
    CHECK(tokens.dark[ColorRole::Surface] == Color::fromHex(0x252C30));
    CHECK(tokens.accent.r == primary.r);
    CHECK(tokens.accent.g == primary.g);
    CHECK(tokens.accent.b == primary.b);

    const Theme light = Theme::fromTokens(tokens, ThemeMode::Light);
    CHECK(light.packName() == "everyday");
    CHECK(light.color(ColorRole::Primary).b == primary.b);
}

TEST_CASE("Everyday type, shape, elevation and motion match the documented table", "[everyday]") {
    const DesignTokens& tokens = jewel::style::everyday::Design::tokens();

    const std::array<float, jewel::style::kTypeScaleCount> sizes = {
        40.0f, 36.0f, 32.0f, 28.0f, 24.0f, 20.0f, 18.0f, 16.0f,
        14.0f, 16.0f, 14.0f, 12.0f, 14.0f, 12.0f, 11.0f,
    };
    const std::array<float, jewel::style::kTypeScaleCount> lineHeights = {
        48.0f, 44.0f, 40.0f, 36.0f, 32.0f, 28.0f, 26.0f, 24.0f,
        20.0f, 24.0f, 20.0f, 18.0f, 20.0f, 18.0f, 14.0f,
    };
    for (std::size_t index = 0; index < sizes.size(); ++index) {
        INFO("type step " << index);
        CHECK(tokens.typography[index].font.size() == sizes[index]);
        CHECK(tokens.typography[index].lineHeight ==
              Catch::Approx(lineHeights[index] / sizes[index]));
        CHECK(tokens.typography[index].letterSpacing == 0.0f);
    }

    CHECK(tokens.shape.radius(ShapeScale::None) == 0.0f);
    CHECK(tokens.shape.radius(ShapeScale::ExtraSmall) == 4.0f);
    CHECK(tokens.shape.radius(ShapeScale::Small) == 6.0f);
    CHECK(tokens.shape.radius(ShapeScale::Medium) == 8.0f);
    CHECK(tokens.shape.radius(ShapeScale::Large) == 10.0f);
    CHECK(tokens.shape.radius(ShapeScale::ExtraLarge) == 12.0f);
    CHECK(tokens.shape.radius(ShapeScale::Full, 40.0f) == 20.0f);

    // 高度：设计 10 §2.4 的四档浮层阴影，表面不做色调。
    CHECK(tokens.elevation[0].shadowBlur == 0.0f);
    CHECK(tokens.elevation[1].shadowBlur == 8.0f);
    CHECK(tokens.elevation[1].shadowOffset.y == 2.0f);
    CHECK(tokens.elevation[2].shadowBlur == 8.0f);
    CHECK(tokens.elevation[3].shadowBlur == 16.0f);
    CHECK(tokens.elevation[3].shadowOffset.y == 6.0f);
    CHECK(tokens.elevation[4].shadowBlur == 24.0f);
    CHECK(tokens.elevation[4].shadowOffset.y == 8.0f);
    for (std::size_t index = 0; index < tokens.elevation.size(); ++index) {
        CHECK(tokens.elevation[index].surfaceTint == 0.0f);
    }

    CHECK(tokens.motion[static_cast<std::size_t>(MotionToken::Emphasized)].duration.count() == 220);
    CHECK(tokens.motion[static_cast<std::size_t>(MotionToken::Standard)].duration.count() == 120);
    CHECK(tokens.motion[static_cast<std::size_t>(MotionToken::Linear)].easing.isLinear());

    CHECK(tokens.densityScale == 1.0f);
    CHECK(tokens.defaultBackdrop == jewel::style::WindowBackdrop::None);
}

TEST_CASE("Everyday surfaces stay flat and elevation shadows match the table", "[everyday]") {
    const DesignTokens& tokens = jewel::style::everyday::Design::tokens();
    const Theme light = Theme::fromTokens(tokens, ThemeMode::Light);
    for (std::size_t index = 0; index < kColorRoleCount; ++index) {
        const ColorRole role = static_cast<ColorRole>(index);
        CHECK_FALSE(light.surfaceMaterial(role).isBackdrop());
    }
    const std::array<float, jewel::style::kElevationCount> alphas = {
        0.00f, 0.10f, 0.15f, 0.18f, 0.22f, 0.22f};
    for (std::size_t level = 0; level < jewel::style::kElevationCount; ++level) {
        const jewel::style::ElevationStyle& style =
            light.elevation(static_cast<ElevationLevel>(level));
        REQUIRE(style.shadow.asSolid() != nullptr);
        CHECK(style.shadow.asSolid()->color.a == Catch::Approx(alphas[level]));
    }
}

#else

TEST_CASE("Everyday pack tests are skipped outside everyday builds", "[everyday]") {
    SUCCEED("active design is not everyday");
}

#endif
