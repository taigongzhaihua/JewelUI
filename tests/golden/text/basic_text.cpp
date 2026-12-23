// 字形管线的黄金检查。所有断言都基于解析计算：测试知道推进宽度与基线，因此直接
// 断言墨迹出现的位置与数量，不与存储的图像比较。

#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>
#include <jewel/text/text_layout.hpp>
#include <jewel/text/text_style.hpp>

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "support/golden_fixture.hpp"
#include "support/test_font.hpp"
#include "text/glyph_cache.hpp"
#include "text/text_scene.hpp"

namespace {

namespace render = jewel::render;

using jewel::GlyphFormat;
using jewel::TextLayout;
using jewel::TextStyle;
using jewel::detail::buildTextScene;
using jewel::detail::GlyphCache;
using jewel::detail::TextPaintOptions;
using jewel::test::testFontPath;


// 单行文本转换成的场景：由 TextLayout 排版出的字形条目及其采样的图集页。
struct TextScene {
    TextLayout layout;
    std::vector<render::GlyphItem> items;
    std::vector<render::AtlasPageSnapshot> pages;
    // 基线位置，单位为设备无关像素，从场景顶部量起。
    float baseline = 0.0f;
    // 整行的推进宽度，单位 DIP。
    float advance = 0.0f;
};

// 把 `text` 排成单行，左上角位于 `origin`，并经 `cache` 光栅化。亚像素位置被
// 写入位图，因此四边形会对齐到设备像素网格。
TextScene layoutLine(const std::string& text,
                     float size,
                     jewel::Point origin,
                     float dpiScale,
                     GlyphFormat format,
                     GlyphCache& cache) {
    TextScene scene;
    const std::string path = testFontPath();
    if (path.empty()) {
        return scene;
    }
    const jewel::Result<jewel::FontFamily> family = jewel::FontFamily::fromFile(path);
    if (!family) {
        return scene;
    }

    TextStyle style;
    style.font = jewel::Font::fromFamily(family.value(), size);
    style.wrapping = jewel::TextWrapping::NoWrap;
    scene.layout = TextLayout::create(text, style, 0.0f, dpiScale);
    if (scene.layout.empty()) {
        return scene;
    }

    TextPaintOptions options;
    options.format = format;
    options.color = jewel::Color{1.0f, 1.0f, 1.0f, 1.0f};
    jewel::Result<jewel::detail::TextSceneData> built =
        buildTextScene(scene.layout, cache, origin, options);
    if (!built) {
        FAIL("text could not be turned into a scene: " << built.error().message);
        return scene;
    }
    scene.items = std::move(built.value().items);
    scene.pages = std::move(built.value().pages);
    scene.baseline = origin.y + scene.layout.metrics().baseline;
    scene.advance = scene.layout.width();
    return scene;
}

render::SceneSnapshot sceneWith(const TextScene& text) {
    render::SceneSnapshot scene;
    for (const render::GlyphItem& item : text.items) {
        scene.glyphs.push_back(item);
    }
    scene.atlasPages = text.pages;
    return scene;
}

// 图像中全部墨迹的包围盒与总覆盖率。
struct InkBounds {
    int left = 1 << 20;
    int top = 1 << 20;
    int right = -1;
    int bottom = -1;
    double area = 0.0;

    bool empty() const { return right < left || bottom < top; }
};

InkBounds measureInk(const jewel::golden::Image& image) {
    InkBounds bounds;
    for (std::uint32_t y = 0; y < image.height; ++y) {
        for (std::uint32_t x = 0; x < image.width; ++x) {
            const double coverage = image.coverage(static_cast<int>(x), static_cast<int>(y));
            if (coverage <= 0.02) {
                continue;
            }
            bounds.area += coverage;
            bounds.left = std::min(bounds.left, static_cast<int>(x));
            bounds.top = std::min(bounds.top, static_cast<int>(y));
            bounds.right = std::max(bounds.right, static_cast<int>(x));
            bounds.bottom = std::max(bounds.bottom, static_cast<int>(y));
        }
    }
    return bounds;
}

} // namespace

TEST_CASE("Line terminators split lines without painting glyphs", "[golden][text]") {
    if (testFontPath().empty()) {
        SKIP("no test font");
    }
    GlyphCache cache;
    const auto scene = layoutLine("H\n\nH", 24.0f, {}, 1.0f, GlyphFormat::Alpha8, cache);
    REQUIRE(scene.layout.lineCount() == 3);
    REQUIRE(scene.items.size() == 1);
    CHECK(scene.items.front().glyphs.size() == 2);
}

TEST_CASE("A hand built glyph quad samples its atlas page", "[golden][text]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        SKIP("no render device: " << fixture.failure);
    }

    // 在其余为空白的 1024 图集页角落放一个 8x8 的白色块。
    constexpr std::uint32_t kPage = 1024;
    auto pixels = std::make_shared<std::vector<std::uint8_t>>(kPage * kPage, std::uint8_t{0});
    for (std::uint32_t y = 0; y < 8; ++y) {
        for (std::uint32_t x = 0; x < 8; ++x) {
            (*pixels)[y * kPage + x] = 255;
        }
    }

    render::AtlasPageSnapshot page;
    page.id = 1;
    page.layer = 0;
    page.width = kPage;
    page.height = kPage;
    page.format = GlyphFormat::Alpha8;
    page.version = 1;
    page.pixels = pixels;

    render::GlyphItem item;
    item.format = GlyphFormat::Alpha8;
    render::GlyphQuad quad;
    quad.bounds = jewel::Rect{0.0f, 0.0f, 8.0f, 8.0f};
    quad.uv = jewel::Rect{0.0f, 0.0f, 8.0f / kPage, 8.0f / kPage};
    quad.transform = jewel::Transform2D::identity();
    quad.transform.dx = 16.0f;
    quad.transform.dy = 24.0f;
    quad.layer = 0;
    quad.color = jewel::Color{1.0f, 1.0f, 1.0f, 1.0f};
    item.glyphs.push_back(quad);

    render::SceneSnapshot scene;
    scene.glyphs.push_back(item);
    scene.atlasPages.push_back(page);

    const jewel::golden::Image image = fixture.render(scene);
    jewel::golden::dump(image, "text_handbuilt");
    const InkBounds ink = measureInk(image);
    REQUIRE_FALSE(ink.empty());
    CHECK(ink.left == 16);
    CHECK(ink.top == 24);
    CHECK(ink.right == 23);
    CHECK(ink.bottom == 31);
    CHECK(ink.area == Catch::Approx(64.0).epsilon(0.1));
    CHECK(fixture.device->validationErrorCount() == 0);
}

TEST_CASE("Grayscale glyphs paint inside their advance box", "[golden][text]") {
    if (testFontPath().empty()) {
        SKIP("this machine has no segoeui.ttf");
    }
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        SKIP("no render device: " << fixture.failure);
    }

    GlyphCache cache;
    cache.beginFrame(1);
    const TextScene text =
        layoutLine("Hi", 24.0f, jewel::Point{12.0f, 12.0f}, 1.0f, GlyphFormat::Alpha8, cache);
    REQUIRE(text.items.size() == 1);
    REQUIRE(text.items[0].glyphs.size() == 2);
    REQUIRE(text.advance > 0.0f);

    const jewel::golden::Image image = fixture.render(sceneWith(text));
    jewel::golden::dump(image, "text_alpha8");

    const InkBounds ink = measureInk(image);
    REQUIRE_FALSE(ink.empty());
    // 墨迹留在推进框内，允许一像素的抗锯齿溢出。
    CHECK(ink.left >= 11);
    CHECK(ink.right <= static_cast<int>(std::ceil(12.0f + text.advance)) + 1);
    // 字形升到基线之上，几乎不下探到基线以下。
    const float baseline = text.baseline;
    CHECK(ink.top < static_cast<int>(baseline));
    CHECK(ink.top > static_cast<int>(baseline) - 32);
    CHECK(ink.bottom <= static_cast<int>(std::ceil(baseline)) + 2);
    // 两个约大写高度的字形在 24px 下覆盖面积合理：既不空，也远小于实心矩形。
    CHECK(ink.area > 60.0);
    CHECK(ink.area < 400.0);
}

TEST_CASE("Spaces advance without painting", "[golden][text]") {
    if (testFontPath().empty()) {
        SKIP("this machine has no segoeui.ttf");
    }
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        SKIP("no render device: " << fixture.failure);
    }

    GlyphCache cache;
    cache.beginFrame(1);
    const TextScene text =
        layoutLine("   ", 24.0f, jewel::Point{12.0f, 12.0f}, 1.0f, GlyphFormat::Alpha8, cache);
    REQUIRE(text.items.empty()); // 没有位图的字形不产生绘制段

    const jewel::golden::Image image = fixture.render(sceneWith(text));
    CHECK(measureInk(image).empty());

    // 中间的空格确实推进：`"a  b"` 比 `"ab"` 更宽。
    const TextScene tight =
        layoutLine("ab", 24.0f, jewel::Point{12.0f, 12.0f}, 1.0f, GlyphFormat::Alpha8, cache);
    const TextScene spaced =
        layoutLine("a  b", 24.0f, jewel::Point{12.0f, 12.0f}, 1.0f, GlyphFormat::Alpha8, cache);
    CHECK(spaced.advance > tight.advance);
}

TEST_CASE("Distance glyphs match the coverage footprint", "[golden][text]") {
    if (testFontPath().empty()) {
        SKIP("this machine has no segoeui.ttf");
    }
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        SKIP("no render device: " << fixture.failure);
    }

    GlyphCache coverageCache;
    coverageCache.beginFrame(1);
    const TextScene coverage = layoutLine(
        "Og", 24.0f, jewel::Point{12.0f, 12.0f}, 1.0f, GlyphFormat::Alpha8, coverageCache);
    REQUIRE_FALSE(coverage.items.empty());

    GlyphCache distanceCache;
    distanceCache.beginFrame(1);
    const TextScene distance = layoutLine(
        "Og", 24.0f, jewel::Point{12.0f, 12.0f}, 1.0f, GlyphFormat::Distance, distanceCache);
    REQUIRE_FALSE(distance.items.empty());

    const InkBounds coverageInk = measureInk(fixture.render(sceneWith(coverage)));
    const jewel::golden::Image distanceImage = fixture.render(sceneWith(distance));
    jewel::golden::dump(distanceImage, "text_sdf");
    const InkBounds distanceInk = measureInk(distanceImage);

    REQUIRE_FALSE(coverageInk.empty());
    REQUIRE_FALSE(distanceInk.empty());
    // SDF 位图按扩散半径加了边距，但墨迹落在同样的像素上：包围盒相差一像素
    // 以内，覆盖面积相近。
    CHECK(std::abs(distanceInk.left - coverageInk.left) <= 1);
    CHECK(std::abs(distanceInk.right - coverageInk.right) <= 1);
    CHECK(std::abs(distanceInk.top - coverageInk.top) <= 1);
    CHECK(std::abs(distanceInk.bottom - coverageInk.bottom) <= 1);
    CHECK(distanceInk.area == Catch::Approx(coverageInk.area).epsilon(0.15));
}

TEST_CASE("Doubling the size roughly quadruples the ink", "[golden][text]") {
    if (testFontPath().empty()) {
        SKIP("this machine has no segoeui.ttf");
    }
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        SKIP("no render device: " << fixture.failure);
    }

    GlyphCache smallCache;
    smallCache.beginFrame(1);
    const TextScene small =
        layoutLine("O", 20.0f, jewel::Point{20.0f, 8.0f}, 1.0f, GlyphFormat::Alpha8, smallCache);
    REQUIRE_FALSE(small.items.empty());

    GlyphCache largeCache;
    largeCache.beginFrame(1);
    const TextScene large =
        layoutLine("O", 40.0f, jewel::Point{20.0f, 8.0f}, 1.0f, GlyphFormat::Alpha8, largeCache);
    REQUIRE_FALSE(large.items.empty());

    const InkBounds smallInk = measureInk(fixture.render(sceneWith(small)));
    const InkBounds largeInk = measureInk(fixture.render(sceneWith(large)));
    REQUIRE_FALSE(smallInk.empty());
    REQUIRE_FALSE(largeInk.empty());

    const double widthRatio = static_cast<double>(largeInk.right - largeInk.left + 1) /
                              static_cast<double>(smallInk.right - smallInk.left + 1);
    CHECK(widthRatio == Catch::Approx(2.0).epsilon(0.2));
    CHECK(largeInk.area == Catch::Approx(smallInk.area * 4.0).epsilon(0.25));
}
