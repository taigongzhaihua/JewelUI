// SVG 图标的黄金检查（设计 02 §4，S5.7）：解析 → 画刷 → 控件 → 离屏像素。
//
// 断言用解析量：圆的像素面积、渐变两端的通道差、裁剪后的角落与乘色后的通道。

#include <catch_amalgamated.hpp>

#include <jewel/graphics/svg_document.hpp>
#include <jewel/ui/controls/vector_image.hpp>

#include "support/golden_fixture.hpp"
#include "ui/scene_builder.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

using jewel::Color;
using jewel::Dispatcher;
using jewel::Ref;
using jewel::Result;
using jewel::SvgDocument;
using jewel::SvgPalette;
using jewel::VectorImage;
using jewel::detail::SceneBuildOptions;
using jewel::detail::SceneComposer;
using jewel::render::SceneSnapshot;

namespace {

SceneSnapshot paint(jewel::Widget& root) {
    SceneBuildOptions options;
    options.viewport = {static_cast<float>(jewel::golden::kTargetSize),
                        static_cast<float>(jewel::golden::kTargetSize)};
    SceneComposer composer;
    return composer.build(root, options);
}

SvgDocument load(std::string_view source) {
    const Result<SvgDocument> parsed = SvgDocument::parse(source);
    REQUIRE(parsed.hasValue());
    return parsed.value();
}

// 像素面积：`Image::area()` 假设形状是白色的，彩色图标要按自身亮度二值化后再数。
double pixelArea(const jewel::golden::Image& image, double threshold = 0.2) {
    double total = 0.0;
    for (std::uint32_t y = 0; y < image.height; ++y) {
        for (std::uint32_t x = 0; x < image.width; ++x) {
            if (image.mask(static_cast<int>(x), static_cast<int>(y)) > threshold) {
                total += 1.0;
            }
        }
    }
    return total;
}

} // namespace

TEST_CASE("A currentColor icon follows the palette", "[golden][svg]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    Ref<VectorImage> icon(new VectorImage(dispatcher));
    icon->document(load(R"svg(
        <svg viewBox="0 0 32 32">
          <circle cx="16" cy="16" r="12" fill="currentColor"/>
        </svg>)svg"));
    SvgPalette palette;
    palette.currentColor = Color::fromArgb(0xFFCC0000);
    icon->palette(palette);
    icon->stretch(jewel::Stretch::Fill);
    icon->horizontalAlignment(jewel::HorizontalAlignment::Stretch);
    icon->verticalAlignment(jewel::VerticalAlignment::Stretch);
    jewel::detail::arrangeWidget(*icon, jewel::Rect{0.0f, 0.0f, 128.0f, 128.0f});

    const jewel::golden::Image image = fixture.render(paint(*icon));
    jewel::golden::dump(image, "svg_icon_current_color");

    // 半径 12 的圆按 viewBox 32 缩放到 128 见方后半径 48，面积是 π·48²，四角必须为空。
    CHECK(pixelArea(image) == Catch::Approx(3.14159265 * 48.0 * 48.0).epsilon(0.03));
    CHECK(image.channel(64, 64, 0) > 150);
    CHECK(image.channel(64, 64, 1) < 40);
    CHECK(image.mask(4, 4) < 0.05);
    CHECK(image.mask(124, 124) < 0.05);
}

TEST_CASE("A scaled SVG stroke keeps its proportional width", "[golden][svg]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    Ref<VectorImage> icon(new VectorImage(dispatcher));
    icon->document(load(R"svg(
        <svg viewBox="0 0 24 24">
          <path d="M12 4 V20" fill="none" stroke="currentColor" stroke-width="2"/>
        </svg>)svg"));
    SvgPalette palette;
    palette.currentColor = Color::fromArgb(0xFFFFFFFF);
    icon->palette(palette);
    icon->stretch(jewel::Stretch::Fill);
    icon->horizontalAlignment(jewel::HorizontalAlignment::Stretch);
    icon->verticalAlignment(jewel::VerticalAlignment::Stretch);
    jewel::detail::arrangeWidget(*icon, jewel::Rect{0.0f, 0.0f, 96.0f, 96.0f});

    const jewel::golden::Image image = fixture.render(paint(*icon));
    jewel::golden::dump(image, "svg_icon_scaled_stroke");

    // viewBox 24 → 96 的四倍缩放下，2 DIP 描边应变成 8 像素宽，而不是停在 2 像素。
    double covered = 0.0;
    for (std::uint32_t y = 24; y < 72; ++y) {
        for (std::uint32_t x = 32; x < 64; ++x) {
            covered += image.mask(static_cast<int>(x), static_cast<int>(y));
        }
    }
    const double expected = 8.0 * 48.0;
    CHECK(covered == Catch::Approx(expected).epsilon(0.1));
}

TEST_CASE("A scaled multi-contour SVG stroke stays seamless", "[golden][svg]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    Ref<VectorImage> icon(new VectorImage(dispatcher));
    icon->document(load(R"svg(
        <svg viewBox="0 0 24 24">
          <path d="M4 11L12 4l8 7M6 10v9a1 1 0 0 0 1 1h10a1 1 0 0 0 1-1v-9"
                fill="none" stroke="currentColor" stroke-width="2"
                stroke-linecap="round" stroke-linejoin="round"/>
        </svg>)svg"));
    SvgPalette palette;
    palette.currentColor = Color::fromArgb(0xFFFFFFFF);
    icon->palette(palette);
    icon->stretch(jewel::Stretch::Fill);
    icon->horizontalAlignment(jewel::HorizontalAlignment::Stretch);
    icon->verticalAlignment(jewel::VerticalAlignment::Stretch);
    jewel::detail::arrangeWidget(*icon, jewel::Rect{0.0f, 0.0f, 96.0f, 96.0f});

    const jewel::golden::Image image = fixture.render(paint(*icon));
    jewel::golden::dump(image, "svg_icon_home_96");

    CHECK(image.mask(24, 60) > 0.9);
    CHECK(image.mask(48, 55) < 0.05);
    CHECK(image.mask(48, 80) > 0.9);
    // 放大后屋顶与屋身的描边在交叉处应是一整块白色；若内部轮廓边仍留在距离场里，
    // 这些被白色包围的交叉点会变成半覆盖的细接缝。
    int interiorSeams = 0;
    for (int y = 2; y + 2 < static_cast<int>(image.height); ++y) {
        for (int x = 2; x + 2 < static_cast<int>(image.width); ++x) {
            const double coverage = image.mask(x, y);
            if (!(coverage > 0.05 && coverage < 0.8)) {
                continue;
            }
            bool surrounded = true;
            for (int dy = -1; dy <= 1 && surrounded; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    if ((dx != 0 || dy != 0) && image.mask(x + dx, y + dy) <= 0.9) {
                        surrounded = false;
                        break;
                    }
                }
            }
            if (surrounded) {
                ++interiorSeams;
            }
        }
    }
    CHECK(interiorSeams == 0);
}

TEST_CASE("Two stroked SVG paths merge without bottom-edge seams", "[golden][svg]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    Ref<VectorImage> icon(new VectorImage(dispatcher));
    icon->document(load(
        R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M15 21v-8a1 1 0 0 0-1-1h-4a1 1 0 0 0-1 1v8" /> <path d="M3 10a2 2 0 0 1 .709-1.528l7-6a2 2 0 0 1 2.582 0l7 6A2 2 0 0 1 21 10v9a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z" /></svg>)svg"));
    SvgPalette palette;
    palette.currentColor = Color::fromArgb(0xFFFFFFFF);
    icon->palette(palette);
    icon->stretch(jewel::Stretch::Fill);
    icon->horizontalAlignment(jewel::HorizontalAlignment::Stretch);
    icon->verticalAlignment(jewel::VerticalAlignment::Stretch);
    jewel::detail::arrangeWidget(*icon, jewel::Rect{0.0f, 0.0f, 96.0f, 96.0f});

    const jewel::golden::Image image = fixture.render(paint(*icon));
    jewel::golden::dump(image, "svg_icon_home_two_paths");

    // 门洞仍保持镂空，说明两条描边合并为一条轮廓时没有把内部门框填实。
    CHECK(image.mask(48, 66) < 0.05);
    // 底部两扇门框圆帽与外框底线重合成一条边：底边的抗锯齿过渡行不应在门腿
    // 位置出现二次覆盖形成的凸起，整条底边应与其他位置一致。
    REQUIRE(image.mask(48, 87) > 0.4);
    for (int x = 28; x <= 68; ++x) {
        CHECK(image.mask(x, 87) == Catch::Approx(image.mask(48, 87)).margin(0.03));
    }
}

TEST_CASE("A diagonal SVG stroke keeps a steady cross-section", "[golden][svg]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    Ref<VectorImage> icon(new VectorImage(dispatcher));
    icon->document(load(R"svg(
        <svg viewBox="0 0 24 24">
          <path d="M4 20 L20 4" fill="none" stroke="currentColor" stroke-width="2"
                stroke-linecap="butt"/>
        </svg>)svg"));
    SvgPalette palette;
    palette.currentColor = Color::fromArgb(0xFFFFFFFF);
    icon->palette(palette);
    icon->stretch(jewel::Stretch::Fill);
    icon->horizontalAlignment(jewel::HorizontalAlignment::Stretch);
    icon->verticalAlignment(jewel::VerticalAlignment::Stretch);
    jewel::detail::arrangeWidget(*icon, jewel::Rect{0.0f, 0.0f, 96.0f, 96.0f});

    const jewel::golden::Image image = fixture.render(paint(*icon));
    jewel::golden::dump(image, "svg_icon_diagonal_stroke");

    double lightest = 1e9;
    double heaviest = 0.0;
    for (int y = 25; y <= 70; ++y) {
        double sum = 0.0;
        for (int x = 0; x < static_cast<int>(image.width); ++x) {
            sum += image.mask(x, y);
        }
        lightest = std::min(lightest, sum);
        heaviest = std::max(heaviest, sum);
    }
    // 斜边横截面积应等于线宽 / sin(45°)，不随次像素相位出现周期性的线宽抖动。
    CHECK(heaviest == Catch::Approx(8.0 * std::sqrt(2.0)).margin(0.15));
    CHECK(heaviest - lightest < 0.06);
}

TEST_CASE("A dark diagonal stroke stays steady on a light surface", "[golden][svg]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    Ref<VectorImage> icon(new VectorImage(dispatcher));
    icon->document(load(R"svg(
        <svg viewBox="0 0 24 24">
          <rect width="24" height="24" fill="#ffffff"/>
          <path d="M4 20 L20 4" fill="none" stroke="#000000" stroke-width="2"
                stroke-linecap="butt"/>
        </svg>)svg"));
    icon->stretch(jewel::Stretch::Fill);
    icon->horizontalAlignment(jewel::HorizontalAlignment::Stretch);
    icon->verticalAlignment(jewel::VerticalAlignment::Stretch);
    jewel::detail::arrangeWidget(*icon, jewel::Rect{0.0f, 0.0f, 96.0f, 96.0f});

    const jewel::golden::Image image = fixture.render(paint(*icon));
    jewel::golden::dump(image, "svg_icon_diagonal_stroke_light");

    double lightest = 1e9;
    double heaviest = 0.0;
    for (int y = 25; y <= 70; ++y) {
        double sum = 0.0;
        for (int x = 0; x < 96; ++x) {
            sum += (255.0 - static_cast<double>(image.channel(x, y, 0))) / 255.0;
        }
        lightest = std::min(lightest, sum);
        heaviest = std::max(heaviest, sum);
    }
    // 亮底深色描边按 sRGB 空间呈现：显示空间里的横截面积同样不随后次像素相位抖动。
    CHECK(heaviest == Catch::Approx(8.0 * std::sqrt(2.0)).margin(0.15));
    CHECK(heaviest - lightest < 0.06);
}

TEST_CASE("A gradient fill varies along its axis", "[golden][svg]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    Ref<VectorImage> icon(new VectorImage(dispatcher));
    icon->document(load(R"svg(
        <svg viewBox="0 0 32 32">
          <defs>
            <linearGradient id="shade" x1="0" y1="0" x2="0" y2="1">
              <stop offset="0" stop-color="#ff0000"/>
              <stop offset="1" stop-color="#0000ff"/>
            </linearGradient>
          </defs>
          <rect width="32" height="32" fill="url(#shade)"/>
        </svg>)svg"));
    icon->stretch(jewel::Stretch::Fill);
    icon->horizontalAlignment(jewel::HorizontalAlignment::Stretch);
    icon->verticalAlignment(jewel::VerticalAlignment::Stretch);
    jewel::detail::arrangeWidget(*icon, jewel::Rect{0.0f, 0.0f, 128.0f, 128.0f});

    const jewel::golden::Image image = fixture.render(paint(*icon));
    jewel::golden::dump(image, "svg_icon_gradient");

    // 上端偏红、下端偏蓝，中段是两者的混合。渐变覆盖整个 viewBox，因此 128 像素的
    // 目标上第 8 行对应 t = 0.0625，另一个通道还剩约 6% 的线性强度。
    CHECK(image.channel(64, 8, 0) > 200);
    CHECK(image.channel(64, 8, 2) < 90);
    CHECK(image.channel(64, 120, 2) > 200);
    CHECK(image.channel(64, 120, 0) < 90);
    const std::uint8_t middleRed = image.channel(64, 64, 0);
    const std::uint8_t middleBlue = image.channel(64, 64, 2);
    CHECK(middleRed > 60);
    CHECK(middleRed < 200);
    CHECK(middleBlue > 60);
    CHECK(middleBlue < 200);
}

TEST_CASE("A clip path cuts the icon to its shape", "[golden][svg]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    Ref<VectorImage> icon(new VectorImage(dispatcher));
    icon->document(load(R"svg(
        <svg viewBox="0 0 32 32">
          <defs>
            <clipPath id="round"><circle cx="16" cy="16" r="12"/></clipPath>
          </defs>
          <g clip-path="url(#round)">
            <rect width="32" height="32" fill="#ffffff"/>
          </g>
        </svg>)svg"));
    icon->stretch(jewel::Stretch::Fill);
    icon->horizontalAlignment(jewel::HorizontalAlignment::Stretch);
    icon->verticalAlignment(jewel::VerticalAlignment::Stretch);
    jewel::detail::arrangeWidget(*icon, jewel::Rect{0.0f, 0.0f, 128.0f, 128.0f});

    const jewel::golden::Image image = fixture.render(paint(*icon));
    jewel::golden::dump(image, "svg_icon_clip");

    // 整幅方块被圆裁掉：面积等于圆，四角为空。
    CHECK(pixelArea(image) == Catch::Approx(3.14159265 * 48.0 * 48.0).epsilon(0.03));
    CHECK(image.mask(64, 64) > 0.95);
    CHECK(image.mask(4, 4) < 0.05);
    CHECK(image.mask(124, 124) < 0.05);
}

TEST_CASE("Tint multiplies every painted colour", "[golden][svg]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    Ref<VectorImage> icon(new VectorImage(dispatcher));
    icon->document(load(R"svg(
        <svg viewBox="0 0 32 32">
          <rect width="32" height="32" fill="#ffffff"/>
        </svg>)svg"));
    icon->tint(Color::fromArgb(0xFF00CC00));
    icon->stretch(jewel::Stretch::Fill);
    icon->horizontalAlignment(jewel::HorizontalAlignment::Stretch);
    icon->verticalAlignment(jewel::VerticalAlignment::Stretch);
    jewel::detail::arrangeWidget(*icon, jewel::Rect{0.0f, 0.0f, 128.0f, 128.0f});

    const jewel::golden::Image image = fixture.render(paint(*icon));
    jewel::golden::dump(image, "svg_icon_tint");

    // 白色乘绿色 → 纯绿。
    CHECK(image.channel(64, 64, 1) > 150);
    CHECK(image.channel(64, 64, 0) < 40);
    CHECK(image.channel(64, 64, 2) < 40);
}
