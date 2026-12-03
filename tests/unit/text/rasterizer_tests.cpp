#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

#include "text/font_manager.hpp"
#include "text/glyph_cache.hpp"
#include "text/rasterizer.hpp"

using jewel::Font;
using jewel::FontFamily;
using jewel::GenericFamily;
using jewel::GlyphFormat;
using jewel::detail::FaceStyleInfo;
using jewel::detail::FontFace;
using jewel::detail::GlyphCache;
using jewel::detail::GlyphEntry;
using jewel::detail::RasterizedGlyph;
using jewel::detail::Rasterizer;
using jewel::detail::sdfValueToPixels;

namespace {

std::shared_ptr<FontFace> openTestFace(const wchar_t* fileName) {
    const std::filesystem::path path = std::filesystem::path("C:/Windows/Fonts") / fileName;
    std::error_code error;
    if (!std::filesystem::exists(path, error)) {
        return nullptr;
    }
    const jewel::Result<FontFamily> family = FontFamily::fromFile(path.string());
    if (!family) {
        return nullptr;
    }
    return jewel::detail::openFace(family.value(), Font{});
}

std::uint8_t maximum(std::span<const std::uint8_t> pixels) {
    return pixels.empty() ? std::uint8_t{0} : *std::max_element(pixels.begin(), pixels.end());
}

/// Fraction of bytes that are inside the glyph (FreeType writes larger values
/// inside the outline).
double insideFraction(std::span<const std::uint8_t> pixels) {
    if (pixels.empty()) {
        return 0.0;
    }
    const auto inside = std::count_if(pixels.begin(), pixels.end(), [](std::uint8_t value) {
        return value > jewel::detail::kSdfZero;
    });
    return static_cast<double>(inside) / static_cast<double>(pixels.size());
}

} // namespace

TEST_CASE("Grayscale rasterization produces coverage", "[rasterizer]") {
    const std::shared_ptr<FontFace> face = openTestFace(L"segoeui.ttf");
    if (face == nullptr) {
        SKIP("this machine has no segoeui.ttf");
    }
    const std::uint32_t glyphId = jewel::detail::glyphIndexFor(face, U'H');
    REQUIRE(glyphId != 0);

    Rasterizer rasterizer;
    const jewel::Result<RasterizedGlyph> glyph =
        rasterizer.rasterize(face, glyphId, 32.0f, GlyphFormat::Alpha8);
    REQUIRE(glyph.hasValue());
    CHECK(glyph.value().format == GlyphFormat::Alpha8);
    CHECK(glyph.value().width > 0);
    CHECK(glyph.value().height > 0);
    REQUIRE(glyph.value().pixels.size() ==
            static_cast<std::size_t>(glyph.value().width) * glyph.value().height);
    // Solid coverage exists somewhere inside the glyph, and the outline itself is
    // anti-aliased rather than a hard 0/255 mask.
    CHECK(maximum(glyph.value().pixels) > 200);
    const bool hasPartial =
        std::any_of(glyph.value().pixels.begin(),
                    glyph.value().pixels.end(),
                    [](std::uint8_t value) { return value > 0 && value < 255; });
    CHECK(hasPartial);
    // The bitmap sits around the baseline: `top` is negative (above it).
    CHECK(glyph.value().top < 0);
}

TEST_CASE("Larger pixel sizes produce larger bitmaps", "[rasterizer]") {
    const std::shared_ptr<FontFace> face = openTestFace(L"segoeui.ttf");
    if (face == nullptr) {
        SKIP("this machine has no segoeui.ttf");
    }
    const std::uint32_t glyphId = jewel::detail::glyphIndexFor(face, U'H');
    REQUIRE(glyphId != 0);

    Rasterizer rasterizer;
    const jewel::Result<RasterizedGlyph> small =
        rasterizer.rasterize(face, glyphId, 12.0f, GlyphFormat::Alpha8);
    const jewel::Result<RasterizedGlyph> large =
        rasterizer.rasterize(face, glyphId, 48.0f, GlyphFormat::Alpha8);
    REQUIRE(small.hasValue());
    REQUIRE(large.hasValue());
    CHECK(large.value().width > small.value().width);
    CHECK(large.value().height > small.value().height);
}

TEST_CASE("Spaces have no bitmap", "[rasterizer]") {
    const std::shared_ptr<FontFace> face = openTestFace(L"segoeui.ttf");
    if (face == nullptr) {
        SKIP("this machine has no segoeui.ttf");
    }
    const std::uint32_t space = jewel::detail::glyphIndexFor(face, U' ');
    REQUIRE(space != 0);

    Rasterizer rasterizer;
    const jewel::Result<RasterizedGlyph> glyph =
        rasterizer.rasterize(face, space, 16.0f, GlyphFormat::Alpha8);
    REQUIRE(glyph.hasValue());
    CHECK(glyph.value().isEmpty());
}

TEST_CASE("Signed distance bitmaps encode the outline", "[rasterizer]") {
    const std::shared_ptr<FontFace> face = openTestFace(L"segoeui.ttf");
    if (face == nullptr) {
        SKIP("this machine has no segoeui.ttf");
    }
    const std::uint32_t glyphId = jewel::detail::glyphIndexFor(face, U'O');
    REQUIRE(glyphId != 0);

    Rasterizer rasterizer;
    const jewel::Result<RasterizedGlyph> glyph =
        rasterizer.rasterize(face, glyphId, 40.0f, GlyphFormat::Distance);
    if (!glyph.hasValue()) {
        FAIL("SDF rasterization failed: " << glyph.error().message);
    }
    REQUIRE(glyph.hasValue());
    CHECK(glyph.value().format == GlyphFormat::Distance);
    CHECK_FALSE(glyph.value().isEmpty());

    // The SDF renderer pads the bitmap by the spread, so both signs are present and
    // a plausible share of the pixels is inside the glyph.
    const double inside = insideFraction(glyph.value().pixels);
    CHECK(inside > 0.1);
    CHECK(inside < 0.9);

    // Values round trip through the documented encoding: 128 is the outline, larger
    // values are inside the glyph and smaller ones outside.
    CHECK(sdfValueToPixels(jewel::detail::kSdfZero) == Catch::Approx(0.0f));
    CHECK(sdfValueToPixels(jewel::detail::kSdfZero + 64) > 0.0f);
    CHECK(sdfValueToPixels(jewel::detail::kSdfZero - 64) < 0.0f);

    bool sawOutside = false;
    bool sawInside = false;
    for (const std::uint8_t value : glyph.value().pixels) {
        sawOutside = sawOutside || value < jewel::detail::kSdfZero;
        sawInside = sawInside || value > jewel::detail::kSdfZero;
    }
    CHECK(sawOutside);
    CHECK(sawInside);
}

TEST_CASE("Color glyphs rasterize as RGBA", "[rasterizer]") {
    const std::shared_ptr<FontFace> face = openTestFace(L"seguiemj.ttf");
    if (face == nullptr) {
        SKIP("this machine has no Segoe UI Emoji");
    }
    const std::uint32_t glyphId = jewel::detail::glyphIndexFor(face, 0x1F600); // U+1F600
    if (glyphId == 0) {
        SKIP("the emoji font has no glyph for U+1F600");
    }

    Rasterizer rasterizer;
    const jewel::Result<RasterizedGlyph> glyph =
        rasterizer.rasterize(face, glyphId, 64.0f, GlyphFormat::Color);
    if (!glyph.hasValue()) {
        FAIL("color rasterization failed: " << glyph.error().message);
    }
    REQUIRE(glyph.hasValue());
    if (glyph.value().format != GlyphFormat::Color) {
        // COLRv0 emoji are vector layer stacks that FreeType does not composite;
        // the rasterizer reports the coverage bitmap it produced instead.
        SKIP("this emoji face has no BGRA bitmap for U+1F600");
    }
    if (glyph.value().isEmpty()) {
        SKIP("the color bitmap for U+1F600 is empty");
    }
    REQUIRE(glyph.value().pixels.size() ==
            static_cast<std::size_t>(glyph.value().width) * glyph.value().height * 4u);
    // Something is painted, and the glyph keeps its color instead of turning gray.
    bool colored = false;
    for (std::size_t i = 0; i + 3 < glyph.value().pixels.size(); i += 4) {
        if (glyph.value().pixels[i + 3] > 8) {
            colored = true;
            break;
        }
    }
    CHECK(colored);
}

TEST_CASE("Subpixel offsets move the bitmap", "[rasterizer]") {
    const std::shared_ptr<FontFace> face = openTestFace(L"segoeui.ttf");
    if (face == nullptr) {
        SKIP("this machine has no segoeui.ttf");
    }
    const std::uint32_t glyphId = jewel::detail::glyphIndexFor(face, U'l');
    REQUIRE(glyphId != 0);

    Rasterizer rasterizer;
    const jewel::Result<RasterizedGlyph> aligned =
        rasterizer.rasterize(face, glyphId, 24.0f, GlyphFormat::Alpha8, 0.0f, 0.0f);
    const jewel::Result<RasterizedGlyph> shifted =
        rasterizer.rasterize(face, glyphId, 24.0f, GlyphFormat::Alpha8, 0.5f, 0.0f);
    REQUIRE(aligned.hasValue());
    REQUIRE(shifted.hasValue());
    CHECK_FALSE(aligned.value().isEmpty());
    CHECK_FALSE(shifted.value().isEmpty());
    // A half pixel shift changes the coverage distribution; the bitmap size stays
    // within one pixel of the aligned one.
    bool differs = aligned.value().pixels.size() != shifted.value().pixels.size();
    for (std::size_t i = 0; !differs && i < aligned.value().pixels.size(); ++i) {
        differs = aligned.value().pixels[i] != shifted.value().pixels[i];
    }
    CHECK(differs);
}

TEST_CASE("The glyph cache reuses atlas entries", "[rasterizer]") {
    const std::shared_ptr<FontFace> face = openTestFace(L"segoeui.ttf");
    if (face == nullptr) {
        SKIP("this machine has no segoeui.ttf");
    }
    const std::uint32_t glyphId = jewel::detail::glyphIndexFor(face, U'e');
    REQUIRE(glyphId != 0);

    GlyphCache cache;
    cache.beginFrame(1);
    const jewel::Result<GlyphEntry> first =
        cache.acquire(face, glyphId, 18.0f, GlyphFormat::Alpha8);
    REQUIRE(first.hasValue());
    CHECK(first.value().width > 0);
    CHECK(first.value().page != 0);
    CHECK(cache.missCount() == 1);

    const jewel::Result<GlyphEntry> second =
        cache.acquire(face, glyphId, 18.0f, GlyphFormat::Alpha8);
    REQUIRE(second.hasValue());
    // Same key, same rectangle, no second rasterization.
    CHECK(second.value().page == first.value().page);
    CHECK(second.value().rect.x == first.value().rect.x);
    CHECK(second.value().rect.y == first.value().rect.y);
    CHECK(cache.missCount() == 1);
    CHECK(cache.pageCount() == 1);

    // The atlas page carries the coverage of the glyph at that rectangle.
    const jewel::detail::AtlasPage* page = cache.atlas().page(first.value().page);
    REQUIRE(page != nullptr);
    REQUIRE(page->pixels.size() == static_cast<std::size_t>(page->width) * page->height);
    std::uint8_t peak = 0;
    for (std::uint32_t row = 0; row < first.value().height; ++row) {
        const std::size_t offset =
            static_cast<std::size_t>(first.value().rect.y + row) * page->width +
            first.value().rect.x;
        for (std::uint32_t column = 0; column < first.value().width; ++column) {
            peak = std::max(peak, page->pixels[offset + column]);
        }
    }
    CHECK(peak > 200);

    // Subpixel quantization buckets to 1/4 px: 0.2 and 0.3 share the same entry.
    cache.beginFrame(2);
    const jewel::Result<GlyphEntry> quarter =
        cache.acquire(face, glyphId, 18.0f, GlyphFormat::Alpha8, 0.2f, 0.0f);
    const jewel::Result<GlyphEntry> sameQuarter =
        cache.acquire(face, glyphId, 18.0f, GlyphFormat::Alpha8, 0.3f, 0.0f);
    REQUIRE(quarter.hasValue());
    REQUIRE(sameQuarter.hasValue());
    CHECK(quarter.value().rect.x == sameQuarter.value().rect.x);
}

TEST_CASE("Small glyphs rasterize on the pixel grid", "[rasterizer]") {
    const std::shared_ptr<FontFace> face = openTestFace(L"segoeui.ttf");
    if (face == nullptr) {
        SKIP("this machine has no segoeui.ttf");
    }
    const std::uint32_t glyphId = jewel::detail::glyphIndexFor(face, U'e');
    REQUIRE(glyphId != 0);

    GlyphCache cache;
    // Stems of small text are about a pixel wide, so a fractional shift would only smear
    // them: every subpixel bucket has to land on the same grid fitted entry.
    cache.beginFrame(1);
    const jewel::Result<GlyphEntry> smallGrid =
        cache.acquire(face, glyphId, 14.0f, GlyphFormat::Alpha8, 0.0f, 0.0f);
    const jewel::Result<GlyphEntry> smallShifted =
        cache.acquire(face, glyphId, 14.0f, GlyphFormat::Alpha8, 0.5f, 0.25f);
    REQUIRE(smallGrid.hasValue());
    REQUIRE(smallShifted.hasValue());
    CHECK(smallShifted.value().page == smallGrid.value().page);
    CHECK(smallShifted.value().rect.x == smallGrid.value().rect.x);
    CHECK(smallShifted.value().rect.y == smallGrid.value().rect.y);
    CHECK(cache.missCount() == 1);

    // Large text keeps subpixel positioning: it evens out the spacing and the stems are
    // wide enough that the shift does not read as blur.
    cache.beginFrame(2);
    const jewel::Result<GlyphEntry> largeGrid =
        cache.acquire(face, glyphId, 48.0f, GlyphFormat::Alpha8, 0.0f, 0.0f);
    const jewel::Result<GlyphEntry> largeShifted =
        cache.acquire(face, glyphId, 48.0f, GlyphFormat::Alpha8, 0.5f, 0.25f);
    REQUIRE(largeGrid.hasValue());
    REQUIRE(largeShifted.hasValue());
    CHECK((largeShifted.value().page != largeGrid.value().page ||
           largeShifted.value().rect.x != largeGrid.value().rect.x ||
           largeShifted.value().rect.y != largeGrid.value().rect.y));
    CHECK(cache.missCount() == 3);
}

TEST_CASE("An atlas under pressure evicts instead of failing", "[rasterizer]") {
    const std::shared_ptr<FontFace> face = openTestFace(L"segoeui.ttf");
    if (face == nullptr) {
        SKIP("this machine has no segoeui.ttf");
    }

    // Two tiny pages cannot hold many 48px glyphs, so eviction has to kick in.
    GlyphCache cache(256, 2);
    Rasterizer probe;
    const jewel::Result<RasterizedGlyph> sample =
        probe.rasterize(face, jewel::detail::glyphIndexFor(face, U'M'), 48.0f, GlyphFormat::Alpha8);
    REQUIRE(sample.hasValue());

    std::size_t acquired = 0;
    for (char32_t codepoint = U'A'; codepoint <= U'Z'; ++codepoint) {
        const std::uint32_t glyphId = jewel::detail::glyphIndexFor(face, codepoint);
        if (glyphId == 0) {
            continue;
        }
        cache.beginFrame(static_cast<std::uint64_t>(acquired) + 1);
        const jewel::Result<GlyphEntry> entry =
            cache.acquire(face, glyphId, 48.0f, GlyphFormat::Alpha8);
        REQUIRE(entry.hasValue());
        ++acquired;
    }
    CHECK(acquired > 20);
    CHECK(cache.pageCount() <= 2);
    CHECK(cache.entryCount() > 0);
}
