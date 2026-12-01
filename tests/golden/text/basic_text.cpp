// Golden checks for the glyph pipeline. Everything is analytic: the tests know
// the advance width and the baseline, so they assert where ink appears and how
// much of it there is instead of comparing against stored images.

#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "support/golden_fixture.hpp"
#include "text/font_manager.hpp"
#include "text/glyph_cache.hpp"
#include "text/shaper.hpp"

namespace {

namespace render = jewel::render;

using jewel::detail::GlyphCache;
using jewel::detail::GlyphEntry;
using jewel::detail::GlyphFormat;
using jewel::detail::Shaper;

std::string testFontPath() {
    const std::filesystem::path path = std::filesystem::path("C:/Windows/Fonts") / "segoeui.ttf";
    std::error_code error;
    if (!std::filesystem::exists(path, error)) {
        return {};
    }
    return path.string();
}

/// One line of text turned into a scene: the glyph item plus the atlas pages it
/// samples.
struct TextScene {
    render::GlyphItem item;
    std::vector<render::AtlasPageSnapshot> pages;
    /// Advance of the whole line in DIP.
    float advance = 0.0f;
};

render::GlyphFormat toRenderFormat(GlyphFormat format) {
    switch (format) {
    case GlyphFormat::Distance:
        return render::GlyphFormat::Distance;
    case GlyphFormat::Color:
        return render::GlyphFormat::Color;
    case GlyphFormat::Alpha8:
        break;
    }
    return render::GlyphFormat::Alpha8;
}

/// Lays out `text` as a single line with its baseline at `origin`, rasterizing
/// through `cache`. Subpixel position goes into the bitmap, so the quad snaps to
/// the device pixel grid.
TextScene layoutLine(const std::string& text,
                     float size,
                     jewel::Point origin,
                     float dpiScale,
                     GlyphFormat format,
                     GlyphCache& cache,
                     Shaper& shaper) {
    TextScene scene;
    const std::string path = testFontPath();
    if (path.empty()) {
        return scene;
    }
    const jewel::Result<jewel::FontFamily> family = jewel::FontFamily::fromFile(path);
    if (!family) {
        return scene;
    }
    const jewel::Font font = jewel::Font::fromFamily(family.value(), size);
    const std::shared_ptr<jewel::detail::FontFace> face =
        jewel::detail::openFace(family.value(), font);
    if (face == nullptr) {
        return scene;
    }
    const jewel::Result<jewel::detail::ShapedRun> shaped = shaper.shape(face, font, text, "Latn");
    if (!shaped) {
        return scene;
    }

    const auto pageSize = static_cast<float>(cache.atlas().pageSize());
    const float pixelSize = size * dpiScale;
    float pen = 0.0f;
    for (const jewel::detail::ShapedGlyph& glyph : shaped.value().glyphs) {
        const float devicePen = (origin.x + pen) * dpiScale;
        const float snapped = std::floor(devicePen);
        const float subpixelX = devicePen - snapped;

        const jewel::Result<GlyphEntry> entry =
            cache.acquire(face, glyph.glyphId, pixelSize, format, subpixelX, 0.0f);
        if (!entry) {
            FAIL("glyph " << glyph.glyphId << " could not be acquired: " << entry.error().message);
        }
        if (entry.value().width == 0 || entry.value().height == 0) {
            pen += glyph.xAdvance;
            continue;
        }

        render::GlyphQuad quad;
        quad.bounds = jewel::Rect{0.0f,
                                  0.0f,
                                  static_cast<float>(entry.value().width) / dpiScale,
                                  static_cast<float>(entry.value().height) / dpiScale};
        quad.uv = jewel::Rect{static_cast<float>(entry.value().rect.x) / pageSize,
                              static_cast<float>(entry.value().rect.y) / pageSize,
                              static_cast<float>(entry.value().rect.width) / pageSize,
                              static_cast<float>(entry.value().rect.height) / pageSize};
        quad.transform = jewel::Transform2D::identity();
        quad.transform.dx = (snapped + static_cast<float>(entry.value().left)) / dpiScale;
        quad.transform.dy = origin.y + static_cast<float>(entry.value().top) / dpiScale;
        quad.layer = (entry.value().page - 1) % render::kMaxAtlasLayers;
        quad.color = jewel::Color{1.0f, 1.0f, 1.0f, 1.0f};
        scene.item.glyphs.push_back(quad);

        pen += glyph.xAdvance;
    }

    scene.advance = shaped.value().advanceX;
    scene.item.format = toRenderFormat(format);
    for (const jewel::detail::AtlasPage& page : cache.atlas().pages()) {
        render::AtlasPageSnapshot snapshot;
        snapshot.id = page.id;
        snapshot.width = page.width;
        snapshot.height = page.height;
        snapshot.format = toRenderFormat(page.format);
        snapshot.layer = (page.id - 1) % render::kMaxAtlasLayers;
        snapshot.version = page.version;
        snapshot.pixels = std::make_shared<const std::vector<std::uint8_t>>(page.pixels);
        scene.pages.push_back(std::move(snapshot));
    }
    return scene;
}

render::SceneSnapshot sceneWith(const TextScene& text) {
    render::SceneSnapshot scene;
    scene.glyphs.push_back(text.item);
    scene.atlasPages = text.pages;
    return scene;
}

/// Bounding box and total coverage of all ink in the image.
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

TEST_CASE("A hand built glyph quad samples its atlas page", "[golden][text]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        SKIP("no render device: " << fixture.failure);
    }

    // A 8x8 white block in the corner of an otherwise empty 1024 page.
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
    page.format = render::GlyphFormat::Alpha8;
    page.version = 1;
    page.pixels = pixels;

    render::GlyphItem item;
    item.format = render::GlyphFormat::Alpha8;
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
    Shaper shaper;
    const TextScene text = layoutLine(
        "Hi", 24.0f, jewel::Point{12.0f, 60.0f}, 1.0f, GlyphFormat::Alpha8, cache, shaper);
    REQUIRE(text.item.glyphs.size() == 2);
    REQUIRE(text.advance > 0.0f);

    const jewel::golden::Image image = fixture.render(sceneWith(text));
    jewel::golden::dump(image, "text_alpha8");

    const InkBounds ink = measureInk(image);
    REQUIRE_FALSE(ink.empty());
    // Ink stays within the advance box, allowing one pixel of anti-aliasing.
    CHECK(ink.left >= 11);
    CHECK(ink.right <= static_cast<int>(std::ceil(12.0f + text.advance)) + 1);
    // The baseline sits at y = 60, so glyphs rise above it and barely descend.
    CHECK(ink.top < 60);
    CHECK(ink.top > 60 - 32);
    CHECK(ink.bottom <= 62);
    // Two capital-ish glyphs at 24px cover a plausible area: not empty, and far
    // from a filled rectangle.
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
    Shaper shaper;
    const TextScene text = layoutLine(
        "   ", 24.0f, jewel::Point{12.0f, 60.0f}, 1.0f, GlyphFormat::Alpha8, cache, shaper);
    CHECK(text.item.glyphs.empty());
    CHECK(text.advance > 0.0f);

    const jewel::golden::Image image = fixture.render(sceneWith(text));
    CHECK(measureInk(image).empty());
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
    Shaper coverageShaper;
    const TextScene coverage = layoutLine("Og",
                                          24.0f,
                                          jewel::Point{12.0f, 60.0f},
                                          1.0f,
                                          GlyphFormat::Alpha8,
                                          coverageCache,
                                          coverageShaper);
    REQUIRE_FALSE(coverage.item.glyphs.empty());

    GlyphCache distanceCache;
    distanceCache.beginFrame(1);
    Shaper distanceShaper;
    const TextScene distance = layoutLine("Og",
                                          24.0f,
                                          jewel::Point{12.0f, 60.0f},
                                          1.0f,
                                          GlyphFormat::Distance,
                                          distanceCache,
                                          distanceShaper);
    REQUIRE_FALSE(distance.item.glyphs.empty());

    const InkBounds coverageInk = measureInk(fixture.render(sceneWith(coverage)));
    const jewel::golden::Image distanceImage = fixture.render(sceneWith(distance));
    jewel::golden::dump(distanceImage, "text_sdf");
    const InkBounds distanceInk = measureInk(distanceImage);

    REQUIRE_FALSE(coverageInk.empty());
    REQUIRE_FALSE(distanceInk.empty());
    // The SDF bitmap is padded by the spread, but the ink lands on the same pixels:
    // same box within a pixel, and a similar covered area.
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
    Shaper smallShaper;
    const TextScene small = layoutLine(
        "O", 20.0f, jewel::Point{20.0f, 80.0f}, 1.0f, GlyphFormat::Alpha8, smallCache, smallShaper);
    REQUIRE_FALSE(small.item.glyphs.empty());

    GlyphCache largeCache;
    largeCache.beginFrame(1);
    Shaper largeShaper;
    const TextScene large = layoutLine(
        "O", 40.0f, jewel::Point{20.0f, 80.0f}, 1.0f, GlyphFormat::Alpha8, largeCache, largeShaper);
    REQUIRE_FALSE(large.item.glyphs.empty());

    const InkBounds smallInk = measureInk(fixture.render(sceneWith(small)));
    const InkBounds largeInk = measureInk(fixture.render(sceneWith(large)));
    REQUIRE_FALSE(smallInk.empty());
    REQUIRE_FALSE(largeInk.empty());

    const double widthRatio = static_cast<double>(largeInk.right - largeInk.left + 1) /
                              static_cast<double>(smallInk.right - smallInk.left + 1);
    CHECK(widthRatio == Catch::Approx(2.0).epsilon(0.2));
    CHECK(largeInk.area == Catch::Approx(smallInk.area * 4.0).epsilon(0.25));
}
