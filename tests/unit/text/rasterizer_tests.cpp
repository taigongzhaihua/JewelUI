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

// 位于字形内部的字节占比（FreeType 在轮廓内部写入更大的值）。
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
    // 字形内部存在完全不透明的覆盖，且轮廓本身经过抗锯齿，
    // 而不是硬性的 0/255 二值掩码。
    CHECK(maximum(glyph.value().pixels) > 200);
    const bool hasPartial =
        std::any_of(glyph.value().pixels.begin(),
                    glyph.value().pixels.end(),
                    [](std::uint8_t value) { return value > 0 && value < 255; });
    CHECK(hasPartial);
    // 位图围绕基线定位：`top` 为负值（位于基线之上）。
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

    // SDF 渲染器按扩散范围给位图加边，因此正负两种符号都存在，
    // 且内部像素占比落在合理区间。
    const double inside = insideFraction(glyph.value().pixels);
    CHECK(inside > 0.1);
    CHECK(inside < 0.9);

    // 取值按文档化的编码往返转换：128 表示轮廓，更大的值在字形内部，
    // 更小的值在字形外部。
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
        // COLRv0 emoji 是矢量图层堆叠，FreeType 不会把它们合成；
        // 光栅化器改为报告自己生成的覆盖率位图。
        SKIP("this emoji face has no BGRA bitmap for U+1F600");
    }
    if (glyph.value().isEmpty()) {
        SKIP("the color bitmap for U+1F600 is empty");
    }
    REQUIRE(glyph.value().pixels.size() ==
            static_cast<std::size_t>(glyph.value().width) * glyph.value().height * 4u);
    // 有像素被绘制，且字形保持彩色而不是变成灰度。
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
    // 半像素偏移会改变覆盖率分布；位图尺寸与对齐时最多相差一个像素。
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
    // 相同的键得到相同的矩形，不会二次光栅化。
    CHECK(second.value().page == first.value().page);
    CHECK(second.value().rect.x == first.value().rect.x);
    CHECK(second.value().rect.y == first.value().rect.y);
    CHECK(cache.missCount() == 1);
    CHECK(cache.pageCount() == 1);

    // 图集页在该矩形处保存着这个字形的覆盖率。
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

    // 子像素量化以 1/4 px 为一档：0.2 与 0.3 共用同一个条目。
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
    // 小字号文本的笔画约一个像素宽，小数位移只会让它变糊：
    // 每个子像素档位都必须落到同一个按网格对齐的条目上。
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

    // 大字号文本保留子像素定位：它能让间距更均匀，且笔画足够宽，
    // 位移不会被看成模糊。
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

    // 两个很小的页装不下太多 48px 字形，因此必然触发淘汰。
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
