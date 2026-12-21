// MD3 设计包是默认设计语言，因此直接检查它的各项表格：调色板完整性、
// 每个文本配对的 WCAG 对比度，以及文档规定的字号、形状、高度与动效取值。
// 设计 08 §5。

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

#if defined(JEWEL_DESIGN_IS_MD3)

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

namespace {

// 线性颜色的相对亮度，WCAG 对比度正是按它定义的。
float luminance(const Color& color) {
    return 0.2126f * color.r + 0.7152f * color.g + 0.0722f * color.b;
}

float contrastRatio(const Color& first, const Color& second) {
    const float lighter = std::max(luminance(first), luminance(second));
    const float darker = std::min(luminance(first), luminance(second));
    return (lighter + 0.05f) / (darker + 0.05f);
}

// 控件绘制文本时可能用到的全部前景/背景配对（设计 08 §5.1）。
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

TEST_CASE("The md3 pack names itself and matches the active design when selected", "[md3]") {
    static_assert(DesignPack<jewel::style::md3::Design>);
    CHECK(jewel::style::md3::Design::name() == "md3");
    // CMake 选项与生成的头文件必须一致。
    CHECK(jewel::style::kActiveDesignName == JEWEL_DESIGN_NAME);

    const DesignTokens& tokens = jewel::style::md3::Design::tokens();
    CHECK(tokens.name == "md3");
    // MD3 专项断言只在 MD3 构建成立；其他构建的默认包不是 MD3（设计 10 §9）。
    CHECK(jewel::style::ActiveDesign::name() == "md3");
    CHECK(jewel::style::kActiveDesignName == "md3");
    // 每个二进制只有一份表：设计包每次都交出同一个实例。
    CHECK(&tokens == &jewel::style::ActiveDesign::tokens());
}

TEST_CASE("Every MD3 scheme fills every role opaquely", "[md3]") {
    const DesignTokens& tokens = jewel::style::md3::Design::tokens();
    for (const NamedScheme& entry : schemes(tokens)) {
        INFO(entry.name);
        for (std::size_t index = 0; index < kColorRoleCount; ++index) {
            INFO("role index " << index);
            // 漏掉某个角色的设计包会留下默认的（透明）取值。
            CHECK(entry.scheme.roles[index].a >= 1.0f);
        }
        // 阴影与遮罩是三种方案中都保持黑色的仅有两个角色。
        CHECK(entry.scheme[ColorRole::Shadow].r == 0.0f);
        CHECK(entry.scheme[ColorRole::Scrim].b == 0.0f);
        // 前景与背景绝不会塌缩成同一个值。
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
            // 4.5:1 是正文文本的 AA 阈值。
            CHECK(contrastRatio(entry.scheme[foreground], entry.scheme[background]) >= 4.5f);
        }
        // 轮廓承载控件边界，因此需要 3:1 的图形阈值。
        CHECK(contrastRatio(entry.scheme[ColorRole::Outline], entry.scheme[ColorRole::Surface]) >=
              3.0f);
    }

    // 深色与浅色确实互换：文本落在色阶的另一端。
    CHECK(luminance(tokens.light[ColorRole::OnSurface]) <
          luminance(tokens.light[ColorRole::Surface]));
    CHECK(luminance(tokens.dark[ColorRole::OnSurface]) >
          luminance(tokens.dark[ColorRole::Surface]));
    // 高对比度是三者中正文对比最强的方案。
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
    // Primary 是紫色：蓝色最强，绿色是最小的通道。
    CHECK(primary.b > primary.r);
    CHECK(primary.r > primary.g);

    CHECK(tokens.accent.r == primary.r);
    CHECK(tokens.accent.g == primary.g);
    CHECK(tokens.accent.b == primary.b);

    // 直接用 MD3 的 token 表构造主题，结果不随编译期选中的默认包变化。
    const Theme light = Theme::fromTokens(tokens, jewel::ThemeMode::Light);
    CHECK(light.packName() == "md3");
    CHECK(light.color(ColorRole::Primary).b == primary.b);
}

TEST_CASE("MD3 type, shape, elevation and motion match the documented table", "[md3]") {
    const DesignTokens& tokens = jewel::style::md3::Design::tokens();

    // 设计 08 §5.2 的字号，按枚举顺序排列。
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
    // Display Large 为 57/64，Label Small 为 11/16。
    CHECK(tokens.typography[0].lineHeight == Catch::Approx(64.0f / 57.0f));
    CHECK(tokens.typography[14].lineHeight == Catch::Approx(16.0f / 11.0f));
    CHECK(tokens.typography[6].font.weight() == jewel::FontWeight::Regular); // `TitleLarge`
    CHECK(tokens.typography[7].font.weight() == jewel::FontWeight::Medium);  // `TitleMedium`

    // 形状：0/4/8/12/16/28，以及按比例的 Full。
    CHECK(tokens.shape.radius(ShapeScale::None) == 0.0f);
    CHECK(tokens.shape.radius(ShapeScale::ExtraSmall) == 4.0f);
    CHECK(tokens.shape.radius(ShapeScale::Small) == 8.0f);
    CHECK(tokens.shape.radius(ShapeScale::Medium) == 12.0f);
    CHECK(tokens.shape.radius(ShapeScale::Large) == 16.0f);
    CHECK(tokens.shape.radius(ShapeScale::ExtraLarge) == 28.0f);
    CHECK(tokens.shape.radius(ShapeScale::Full, 40.0f) == 20.0f);

    // 高度：色调比例随层级增长，阴影随之增大。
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

    // 动效：500/400/200/300/250/200/200，曲线与文档一致。
    CHECK(tokens.motion[static_cast<std::size_t>(MotionToken::Emphasized)].duration.count() == 500);
    CHECK(tokens.motion[static_cast<std::size_t>(MotionToken::Standard)].duration.count() == 300);
    CHECK(tokens.motion[static_cast<std::size_t>(MotionToken::Linear)].easing.isLinear());
    const jewel::style::Easing emphasized =
        tokens.motion[static_cast<std::size_t>(MotionToken::Emphasized)].easing;
    CHECK(emphasized.x1 == 0.2f);
    CHECK(emphasized.y1 == 0.0f);
    CHECK(emphasized.x2 == 0.0f);
    CHECK(emphasized.y2 == 1.0f);

    // 密度与窗口背景都是 MD3 的默认值。
    CHECK(tokens.densityScale == 1.0f);
    CHECK(tokens.defaultBackdrop == jewel::style::WindowBackdrop::None);
}

TEST_CASE("MD3 surfaces stay flat", "[md3]") {
    const DesignTokens& tokens = jewel::style::md3::Design::tokens();
    const Theme light = Theme::fromTokens(tokens, jewel::ThemeMode::Light);
    for (std::size_t index = 0; index < kColorRoleCount; ++index) {
        const ColorRole role = static_cast<ColorRole>(index);
        CHECK_FALSE(light.surfaceMaterial(role).isBackdrop());
    }
    // 表面填充是纯色，因此该设计包不启用材质层。
    const jewel::Brush surface = light.surfaceBrush(ColorRole::Surface);
    REQUIRE(surface.asSolid() != nullptr);
    CHECK(surface.asSolid()->color == light.color(ColorRole::Surface));

    // 深色快照给自身方案的表面着色，而不是浅色方案的表面。
    const Theme dark = Theme::fromTokens(tokens, jewel::ThemeMode::Dark);
    REQUIRE(light.elevation(ElevationLevel::Level3).surface.asSolid() != nullptr);
    REQUIRE(dark.elevation(ElevationLevel::Level3).surface.asSolid() != nullptr);
    CHECK(dark.elevation(ElevationLevel::Level3).surface.asSolid()->color !=
          light.elevation(ElevationLevel::Level3).surface.asSolid()->color);
}

#else

// MD3 专项测试只在 MD3 构建运行；其他构建不链接 MD3 设计包（设计 10 §9）。
TEST_CASE("MD3 pack tests are skipped outside MD3 builds", "[md3]") {
    SUCCEED("active design is not md3");
}

#endif
