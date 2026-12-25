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

TEST_CASE("The Everyday palette uses the documented luminous jade accent", "[everyday]") {
    const DesignTokens& tokens = jewel::style::everyday::Design::tokens();
    const Color primary = tokens.light[ColorRole::Primary];
    const Color expected = Color::fromHex(0x0F6D69);
    CHECK(primary.r == expected.r);
    CHECK(primary.g == expected.g);
    CHECK(primary.b == expected.b);
    CHECK(tokens.light[ColorRole::Surface] == Color::fromHex(0xF5FAFB));
    CHECK(tokens.dark[ColorRole::Surface] == Color::fromHex(0x101C21));
    CHECK(tokens.light[ColorRole::Tertiary] != tokens.light[ColorRole::Primary]);
    CHECK(tokens.dark[ColorRole::Secondary] != tokens.dark[ColorRole::Primary]);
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

    // 高度：设计 10 §2.4 的中性柔光浮层阴影，冷墨色投影、无主色光晕或表面色调。
    const std::array<float, jewel::style::kElevationCount> blurs = {
        0.0f, 18.0f, 22.0f, 32.0f, 48.0f, 48.0f};
    const std::array<float, jewel::style::kElevationCount> offsets = {
        0.0f, 4.0f, 5.0f, 10.0f, 16.0f, 16.0f};
    const std::array<float, jewel::style::kElevationCount> alphas = {
        0.00f, 0.09f, 0.12f, 0.15f, 0.19f, 0.19f};
    const std::array<float, jewel::style::kElevationCount> tints = {
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    for (std::size_t index = 0; index < tokens.elevation.size(); ++index) {
        INFO("elevation " << index);
        CHECK(tokens.elevation[index].shadowBlur == Catch::Approx(blurs[index]));
        CHECK(tokens.elevation[index].shadowOffset.y == Catch::Approx(offsets[index]));
        CHECK(tokens.elevation[index].surfaceTint == Catch::Approx(tints[index]));
        REQUIRE(tokens.elevation[index].shadow.asSolid() != nullptr);
        CHECK(tokens.elevation[index].shadow.asSolid()->color.a == Catch::Approx(alphas[index]));
        CHECK(tokens.elevation[index].shadow.asSolid()->color.r == Catch::Approx(0.006f));
        CHECK(tokens.elevation[index].shadow.asSolid()->color.g == Catch::Approx(0.015f));
        CHECK(tokens.elevation[index].shadow.asSolid()->color.b == Catch::Approx(0.024f));
    }

    CHECK(tokens.motion[static_cast<std::size_t>(MotionToken::Emphasized)].duration.count() == 260);
    CHECK(tokens.motion[static_cast<std::size_t>(MotionToken::Standard)].duration.count() == 160);
    CHECK(tokens.motion[static_cast<std::size_t>(MotionToken::Linear)].easing.isLinear());
    // 除不插值标记外，每档动效都是非线性曲线，且各档曲线互不相同。
    std::vector<jewel::style::Easing> curves;
    for (std::size_t index = 0; index < jewel::style::kMotionTokenCount; ++index) {
        const jewel::style::MotionSpec& spec = tokens.motion[index];
        if (spec.easing.isLinear()) {
            CHECK(static_cast<MotionToken>(index) == MotionToken::Linear);
            continue;
        }
        CHECK(std::find(curves.begin(), curves.end(), spec.easing) == curves.end());
        curves.push_back(spec.easing);
    }
    CHECK(curves.size() >= 5);

    CHECK(tokens.densityScale == 1.0f);
    CHECK(tokens.defaultBackdrop == jewel::style::WindowBackdrop::None);
}

TEST_CASE("Everyday declares no window-level backdrop materials", "[everyday]") {
    const DesignTokens& tokens = jewel::style::everyday::Design::tokens();
    const Theme light = Theme::fromTokens(tokens, ThemeMode::Light);
    const Theme dark = Theme::fromTokens(tokens, ThemeMode::Dark);
    const Theme contrast = light.withContrast(ContrastLevel::High);
    // 分层浮层窗口由系统完成最终合成，无法提供窗口级模糊；本包不声明 Acrylic/Blur
    // 表面材质，所有角色保持纯色表面。
    for (std::size_t index = 0; index < kColorRoleCount; ++index) {
        const ColorRole role = static_cast<ColorRole>(index);
        INFO("role " << index);
        for (const Theme* theme : {&light, &dark, &contrast}) {
            const jewel::style::SurfaceMaterial& material = theme->surfaceMaterial(role);
            CHECK(material.kind == jewel::style::MaterialKind::Solid);
            CHECK_FALSE(material.isBackdrop());
            REQUIRE(theme->surfaceBrush(role).asSolid() != nullptr);
        }
    }
}

#else

TEST_CASE("Everyday pack tests are skipped outside everyday builds", "[everyday]") {
    SUCCEED("active design is not everyday");
}

#endif
