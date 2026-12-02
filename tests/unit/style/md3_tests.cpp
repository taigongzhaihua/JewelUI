// The MD3 pack is the default design language, so its tables are checked directly:
// palette completeness, WCAG contrast of every text pair, and the documented type,
// shape, elevation and motion values. Design 08 §5.

#include <jewel/graphics/color.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/active_design.hpp>
#include <jewel/style/md3.hpp>
#include <jewel/style/theme.hpp>

#include <algorithm>
#include <array>
#include <catch_amalgamated.hpp>
#include <cstddef>
#include <utility>
#include <vector>

using jewel::Color;
using jewel::Theme;
using jewel::style::ColorRole;
using jewel::style::ColorScheme;
using jewel::style::DesignPack;
using jewel::style::DesignTokens;
using jewel::style::ElevationLevel;
using jewel::style::kColorRoleCount;
using jewel::style::MotionToken;
using jewel::style::ShapeScale;
using jewel::style::StateLayer;

namespace {

/// Relative luminance of a linear colour, the rule WCAG contrast is defined on.
float luminance(const Color& color) {
    return 0.2126f * color.r + 0.7152f * color.g + 0.0722f * color.b;
}

float contrastRatio(const Color& first, const Color& second) {
    const float lighter = std::max(luminance(first), luminance(second));
    const float darker = std::min(luminance(first), luminance(second));
    return (lighter + 0.05f) / (darker + 0.05f);
}

/// Every foreground/background pair a control can paint text with (design 08 §5.1).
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

TEST_CASE("The md3 pack names itself and is the active design", "[md3]") {
    static_assert(DesignPack<jewel::style::md3::Design>);
    CHECK(jewel::style::md3::Design::name() == "md3");
    CHECK(jewel::style::ActiveDesign::name() == "md3");
    CHECK(jewel::style::kActiveDesignName == "md3");
    // The CMake selection and the generated header have to agree.
    CHECK(jewel::style::kActiveDesignName == JEWEL_DESIGN_NAME);

    const DesignTokens& tokens = jewel::style::md3::Design::tokens();
    CHECK(tokens.name == "md3");
    // One table per binary: the pack hands out the same instance every time.
    CHECK(&tokens == &jewel::style::ActiveDesign::tokens());
}

TEST_CASE("Every MD3 scheme fills every role opaquely", "[md3]") {
    const DesignTokens& tokens = jewel::style::md3::Design::tokens();
    for (const NamedScheme& entry : schemes(tokens)) {
        INFO(entry.name);
        for (std::size_t index = 0; index < kColorRoleCount; ++index) {
            INFO("role index " << index);
            // A pack that forgot a role would leave the default (transparent) value in.
            CHECK(entry.scheme.roles[index].a >= 1.0f);
        }
        // Shadow and scrim are the only roles that stay black in every scheme.
        CHECK(entry.scheme[ColorRole::Shadow].r == 0.0f);
        CHECK(entry.scheme[ColorRole::Scrim].b == 0.0f);
        // Foreground and background never collapse onto the same value.
        CHECK(entry.scheme[ColorRole::OnSurface] != entry.scheme[ColorRole::Surface]);
        CHECK(entry.scheme[ColorRole::OnPrimary] != entry.scheme[ColorRole::Primary]);
    }
}

TEST_CASE("MD3 text pairs meet WCAG AA in all three schemes", "[md3]") {
    const DesignTokens& tokens = jewel::style::md3::Design::tokens();
    for (const NamedScheme& entry : schemes(tokens)) {
        INFO(entry.name);
        for (const auto& [foreground, background] : textPairs()) {
            INFO("pair " << static_cast<int>(foreground) << " on " << static_cast<int>(background));
            // 4.5:1 is the AA threshold for body text.
            CHECK(contrastRatio(entry.scheme[foreground], entry.scheme[background]) >= 4.5f);
        }
        // Outlines carry control boundaries, so they need the 3:1 graphic threshold.
        CHECK(contrastRatio(entry.scheme[ColorRole::Outline], entry.scheme[ColorRole::Surface]) >=
              3.0f);
    }

    // Dark and light genuinely swap: text sits on the opposite end of the ramp.
    CHECK(luminance(tokens.light[ColorRole::OnSurface]) <
          luminance(tokens.light[ColorRole::Surface]));
    CHECK(luminance(tokens.dark[ColorRole::OnSurface]) >
          luminance(tokens.dark[ColorRole::Surface]));
    // High contrast is the strongest of the three for body text.
    const float light =
        contrastRatio(tokens.light[ColorRole::OnSurface], tokens.light[ColorRole::Surface]);
    const float high = contrastRatio(tokens.highContrast[ColorRole::OnSurface],
                                     tokens.highContrast[ColorRole::Surface]);
    CHECK(high > light);
}

TEST_CASE("The MD3 palette is the baseline purple family", "[md3]") {
    const DesignTokens& tokens = jewel::style::md3::Design::tokens();
    const Color primary = tokens.light[ColorRole::Primary];
    const Color expected = Color::fromHex(0x6750A4);
    CHECK(primary.r == expected.r);
    CHECK(primary.g == expected.g);
    CHECK(primary.b == expected.b);
    // Primary is a violet: blue dominates and green is the smallest channel.
    CHECK(primary.b > primary.r);
    CHECK(primary.r > primary.g);

    CHECK(tokens.accent.r == primary.r);
    CHECK(tokens.accent.g == primary.g);
    CHECK(tokens.accent.b == primary.b);

    // `Theme::light()` is the pack's light scheme, not a neutral grey stand-in.
    const Theme light = Theme::light();
    CHECK(light.packName() == "md3");
    CHECK(light.color(ColorRole::Primary).b == primary.b);
}

TEST_CASE("MD3 type, shape, elevation and motion match the documented table", "[md3]") {
    const DesignTokens& tokens = jewel::style::md3::Design::tokens();

    // Design 08 §5.2 sizes, in enum order.
    const std::array<float, jewel::style::kTypeScaleCount> sizes = {
        57.0f,
        45.0f,
        36.0f,
        32.0f,
        28.0f,
        24.0f,
        22.0f,
        16.0f,
        14.0f,
        16.0f,
        14.0f,
        12.0f,
        14.0f,
        12.0f,
        11.0f,
    };
    for (std::size_t index = 0; index < sizes.size(); ++index) {
        INFO("type step " << index);
        CHECK(tokens.typography[index].font.size() == sizes[index]);
        CHECK(tokens.typography[index].lineHeight >= 1.0f);
    }
    // Display large is 57/64 and label small 11/16.
    CHECK(tokens.typography[0].lineHeight == Catch::Approx(64.0f / 57.0f));
    CHECK(tokens.typography[14].lineHeight == Catch::Approx(16.0f / 11.0f));
    CHECK(tokens.typography[6].font.weight() == jewel::FontWeight::Regular); // TitleLarge
    CHECK(tokens.typography[7].font.weight() == jewel::FontWeight::Medium);  // TitleMedium

    // Shape: 0/4/8/12/16/28 and a proportional Full.
    CHECK(tokens.shape.radius(ShapeScale::None) == 0.0f);
    CHECK(tokens.shape.radius(ShapeScale::ExtraSmall) == 4.0f);
    CHECK(tokens.shape.radius(ShapeScale::Small) == 8.0f);
    CHECK(tokens.shape.radius(ShapeScale::Medium) == 12.0f);
    CHECK(tokens.shape.radius(ShapeScale::Large) == 16.0f);
    CHECK(tokens.shape.radius(ShapeScale::ExtraLarge) == 28.0f);
    CHECK(tokens.shape.radius(ShapeScale::Full, 40.0f) == 20.0f);

    // Elevation: the tonal ratio grows with the level, shadows grow with it too.
    const std::array<float, jewel::style::kElevationCount> tints = {
        0.0f, 0.05f, 0.08f, 0.11f, 0.12f, 0.14f};
    for (std::size_t index = 0; index < tints.size(); ++index) {
        INFO("elevation " << index);
        CHECK(tokens.elevation[index].surfaceTint == Catch::Approx(tints[index]));
        if (index > 0) {
            CHECK(tokens.elevation[index].shadowBlur > tokens.elevation[index - 1].shadowBlur);
        }
    }
    CHECK(tokens.elevation[0].shadowBlur == 0.0f);

    // Motion: 500/400/200/300/250/200/200 with the documented curves.
    CHECK(tokens.motion[static_cast<std::size_t>(MotionToken::Emphasized)].duration.count() == 500);
    CHECK(tokens.motion[static_cast<std::size_t>(MotionToken::Standard)].duration.count() == 300);
    CHECK(tokens.motion[static_cast<std::size_t>(MotionToken::Linear)].easing.isLinear());
    const jewel::style::Easing emphasized =
        tokens.motion[static_cast<std::size_t>(MotionToken::Emphasized)].easing;
    CHECK(emphasized.x1 == 0.2f);
    CHECK(emphasized.y1 == 0.0f);
    CHECK(emphasized.x2 == 0.0f);
    CHECK(emphasized.y2 == 1.0f);

    // State layers, density and the window backdrop are the MD3 defaults.
    CHECK(tokens.stateLayers.opacity(StateLayer::Hover) == 0.08f);
    CHECK(tokens.stateLayers.opacity(StateLayer::Focus) == 0.12f);
    CHECK(tokens.stateLayers.opacity(StateLayer::Pressed) == 0.12f);
    CHECK(tokens.stateLayers.opacity(StateLayer::Dragged) == 0.16f);
    CHECK(tokens.densityScale == 1.0f);
    CHECK(tokens.defaultBackdrop == jewel::style::WindowBackdrop::None);
}

TEST_CASE("MD3 surfaces stay flat", "[md3]") {
    const Theme light = Theme::light();
    for (std::size_t index = 0; index < kColorRoleCount; ++index) {
        const ColorRole role = static_cast<ColorRole>(index);
        CHECK_FALSE(light.surfaceMaterial(role).isBackdrop());
    }
    // Surface fills are plain colours, so this pack leaves the material layer unused.
    const jewel::Brush surface = light.surfaceBrush(ColorRole::Surface);
    REQUIRE(surface.asSolid() != nullptr);
    CHECK(surface.asSolid()->color == light.color(ColorRole::Surface));

    // The dark snapshot tints its own scheme's surface, not the light one.
    const Theme dark = Theme::dark();
    REQUIRE(light.elevation(ElevationLevel::Level3).surface.asSolid() != nullptr);
    REQUIRE(dark.elevation(ElevationLevel::Level3).surface.asSolid() != nullptr);
    CHECK(dark.elevation(ElevationLevel::Level3).surface.asSolid()->color !=
          light.elevation(ElevationLevel::Level3).surface.asSolid()->color);
}
