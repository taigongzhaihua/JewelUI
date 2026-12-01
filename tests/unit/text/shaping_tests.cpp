#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "text/font_manager.hpp"
#include "text/shaper.hpp"

using jewel::Font;
using jewel::FontFamily;
using jewel::FontFeature;
using jewel::FontManager;
using jewel::GenericFamily;
using jewel::detail::FontFace;
using jewel::detail::ShapedRun;
using jewel::detail::Shaper;

namespace {

std::string fontFile(const wchar_t* name) {
    const std::filesystem::path path = std::filesystem::path("C:/Windows/Fonts") / name;
    std::error_code error;
    if (!std::filesystem::exists(path, error)) {
        return {};
    }
    return path.string();
}

/// Opens a face straight from a file, bypassing name resolution.
std::shared_ptr<FontFace> openTestFace(const std::wstring& fileName) {
    const std::string path = fontFile(fileName.c_str());
    if (path.empty()) {
        return nullptr;
    }
    const jewel::Result<FontFamily> family = FontFamily::fromFile(path);
    if (!family) {
        return nullptr;
    }
    return jewel::detail::openFace(family.value(), Font{});
}

} // namespace

TEST_CASE("Latin shaping produces advances and byte clusters", "[shaping]") {
    const std::shared_ptr<FontFace> face = openTestFace(L"segoeui.ttf");
    if (face == nullptr) {
        SKIP("this machine has no segoeui.ttf");
    }

    Shaper shaper;
    const Font font = Font::fromFamily(FontFamily::generic(GenericFamily::SansSerif), 16.0f);
    const jewel::Result<ShapedRun> run = shaper.shape(face, font, "Hi", "Latn");
    REQUIRE(run.hasValue());
    REQUIRE(run.value().glyphs.size() == 2);
    CHECK(run.value().glyphs[0].glyphId != 0);
    CHECK(run.value().glyphs[1].glyphId != 0);
    CHECK(run.value().glyphs[0].cluster == 0);
    CHECK(run.value().glyphs[1].cluster == 1);
    CHECK(run.value().glyphs[0].xAdvance > 0.0f);
    CHECK(run.value().advanceX > 0.0f);
    CHECK_FALSE(run.value().hasMissingGlyphs);

    // The reported advance is the sum of the glyph advances.
    float sum = 0.0f;
    for (const auto& glyph : run.value().glyphs) {
        sum += glyph.xAdvance;
    }
    CHECK(run.value().advanceX == Catch::Approx(sum));

    // Shaping is deterministic, so layout caching can rely on the result.
    const jewel::Result<ShapedRun> again = shaper.shape(face, font, "Hi", "Latn");
    REQUIRE(again.hasValue());
    REQUIRE(again.value().glyphs.size() == 2);
    CHECK(again.value().glyphs[0].glyphId == run.value().glyphs[0].glyphId);
    CHECK(again.value().advanceX == Catch::Approx(run.value().advanceX));
}

TEST_CASE("Shaping scales with the font size", "[shaping]") {
    const std::shared_ptr<FontFace> face = openTestFace(L"segoeui.ttf");
    if (face == nullptr) {
        SKIP("this machine has no segoeui.ttf");
    }

    Shaper shaper;
    const Font small = Font::fromFamily(FontFamily::generic(GenericFamily::SansSerif), 16.0f);
    const Font large = small.withSize(32.0f);
    const jewel::Result<ShapedRun> narrow = shaper.shape(face, small, "Wg", "Latn");
    const jewel::Result<ShapedRun> wide = shaper.shape(face, large, "Wg", "Latn");
    REQUIRE(narrow.hasValue());
    REQUIRE(wide.hasValue());
    CHECK(wide.value().advanceX > narrow.value().advanceX);
    // Twice the size is twice the advance, within a rounding step.
    CHECK(wide.value().advanceX == Catch::Approx(narrow.value().advanceX * 2.0f).epsilon(0.02));
}

TEST_CASE("CJK text shapes into real glyphs", "[shaping]") {
    const std::shared_ptr<FontFace> face = openTestFace(L"msyh.ttc");
    if (face == nullptr) {
        SKIP("this machine has no Microsoft YaHei");
    }

    Shaper shaper;
    const Font font = Font::fromFamily(FontFamily::generic(GenericFamily::SansSerif), 20.0f);
    const jewel::Result<ShapedRun> run =
        shaper.shape(face, font, "\xE4\xB8\xAD\xE6\x96\x87", "Hani");
    REQUIRE(run.hasValue());
    REQUIRE(run.value().glyphs.size() == 2);
    for (const auto& glyph : run.value().glyphs) {
        CHECK(glyph.glyphId != 0);
        CHECK(glyph.xAdvance > 0.0f);
    }
    CHECK_FALSE(run.value().hasMissingGlyphs);
    CHECK(run.value().advanceX == Catch::Approx(40.0f).margin(2.0f));
}

TEST_CASE("Uncovered characters shape to .notdef", "[shaping]") {
    const std::shared_ptr<FontFace> face = openTestFace(L"segoeui.ttf");
    if (face == nullptr) {
        SKIP("this machine has no segoeui.ttf");
    }

    Shaper shaper;
    const Font font = Font::fromFamily(FontFamily::generic(GenericFamily::SansSerif), 16.0f);
    const jewel::Result<ShapedRun> run = shaper.shape(face, font, "\xE4\xB8\xAD", "Hani");
    REQUIRE(run.hasValue());
    CHECK(run.value().hasMissingGlyphs);
}

TEST_CASE("Features reach HarfBuzz", "[shaping]") {
    const std::shared_ptr<FontFace> face = openTestFace(L"segoeui.ttf");
    if (face == nullptr) {
        SKIP("this machine has no segoeui.ttf");
    }

    Shaper shaper;
    const Font base = Font::fromFamily(FontFamily::generic(GenericFamily::SansSerif), 24.0f);
    const std::vector<FontFeature> disabled{{jewel::makeFontTag('l', 'i', 'g', 'a'), 0}};
    const Font noLigatures = base.withFeatures(disabled);

    const jewel::Result<ShapedRun> plain = shaper.shape(face, base, "ffi", "Latn");
    const jewel::Result<ShapedRun> split = shaper.shape(face, noLigatures, "ffi", "Latn");
    REQUIRE(plain.hasValue());
    REQUIRE(split.hasValue());
    // Disabling `liga` must never produce more glyphs than the default.
    CHECK(split.value().glyphs.size() == 3);
    CHECK(plain.value().glyphs.size() <= split.value().glyphs.size());
}

TEST_CASE("Empty text and invalid requests are handled", "[shaping]") {
    const std::shared_ptr<FontFace> face = openTestFace(L"segoeui.ttf");
    if (face == nullptr) {
        SKIP("this machine has no segoeui.ttf");
    }

    Shaper shaper;
    const Font font = Font::fromFamily(FontFamily::generic(GenericFamily::SansSerif), 16.0f);
    const jewel::Result<ShapedRun> empty = shaper.shape(face, font, "", "Latn");
    REQUIRE(empty.hasValue());
    CHECK(empty.value().glyphs.empty());
    CHECK(empty.value().advanceX == 0.0f);

    CHECK_FALSE(shaper.shape(nullptr, font, "Hi", "Latn").hasValue());
    CHECK_FALSE(shaper.shape(face, Font{}, "Hi", "Latn").hasValue());
}
