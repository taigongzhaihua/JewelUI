// SVG 图标的黄金检查（设计 02 §4，S5.7）：解析 → 画刷 → 控件 → 离屏像素。
//
// 断言用解析量：圆的像素面积、渐变两端的通道差、裁剪后的角落与乘色后的通道。

#include <catch_amalgamated.hpp>

#include <jewel/graphics/svg_document.hpp>
#include <jewel/ui/controls/vector_image.hpp>

#include "support/golden_fixture.hpp"
#include "ui/scene_builder.hpp"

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
