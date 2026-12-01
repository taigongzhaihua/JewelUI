// Golden checks for text decorations: the rules have to land on the positions the
// layout computed, stay under the glyphs, and keep their physical size at any DPI
// scale.
//
// Everything is asserted analytically: decorations are painted in a colour no glyph
// uses, so the rows they cover and their covered area can be measured directly. The
// rules straddle fractional pixel rows, so the checks use the first and last touched
// row plus the covered area instead of an exact row count.

#include <jewel/graphics/solid_brush.hpp>
#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>
#include <jewel/text/text_decoration.hpp>
#include <jewel/text/text_layout.hpp>
#include <jewel/text/text_style.hpp>

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <cmath>
#include <filesystem>
#include <string>
#include <vector>

#include "support/golden_fixture.hpp"
#include "text/glyph_cache.hpp"
#include "text/text_scene.hpp"

namespace {

namespace render = jewel::render;

using namespace jewel::golden;

using jewel::Point;
using jewel::TextDecoration;
using jewel::TextDecorationLine;
using jewel::TextDecorationRect;
using jewel::TextLayout;
using jewel::TextStyle;
using jewel::TextWrapping;
using jewel::detail::buildTextScene;
using jewel::detail::GlyphCache;
using jewel::detail::GlyphFormat;
using jewel::detail::TextPaintOptions;

const Color kGlyphColor = Color{1.0f, 1.0f, 1.0f, 1.0f};
const Color kRuleColor = Color{1.0f, 0.0f, 0.0f, 1.0f};

std::string testFontPath() {
    const std::filesystem::path path = std::filesystem::path("C:/Windows/Fonts") / "segoeui.ttf";
    std::error_code error;
    if (!std::filesystem::exists(path, error)) {
        return {};
    }
    return path.string();
}

TextStyle makeStyle(float size) {
    TextStyle style;
    const jewel::Result<jewel::FontFamily> family = jewel::FontFamily::fromFile(testFontPath());
    if (family) {
        style.font = jewel::Font::fromFamily(family.value(), size);
    }
    style.wrapping = TextWrapping::NoWrap;
    return style;
}

/// Scene with the glyphs of `layout` and one box per decoration rule, painted in
/// red. Glyphs paint after shapes, so the rules never cover them.
render::SceneSnapshot sceneWith(const TextLayout& layout, Point origin, GlyphCache& cache) {
    render::SceneSnapshot scene;
    for (const TextDecorationRect& decoration : layout.decorationRects()) {
        const Rect bounds{origin.x + decoration.bounds.x,
                          origin.y + decoration.bounds.y,
                          decoration.bounds.width,
                          decoration.bounds.height};
        scene.items.push_back(item(box(bounds), SolidBrush{kRuleColor}));
    }

    TextPaintOptions options;
    options.format = GlyphFormat::Alpha8;
    options.color = kGlyphColor;
    const jewel::Result<jewel::detail::TextSceneData> built =
        buildTextScene(layout, cache, origin, options);
    REQUIRE(built.hasValue());
    for (const render::GlyphItem& glyphItem : built.value().items) {
        scene.glyphs.push_back(glyphItem);
    }
    scene.atlasPages = built.value().pages;
    return scene;
}

bool isRule(const Image& image, int x, int y) {
    return image.channel(x, y, 0) > 20 && image.channel(x, y, 1) < 20 &&
           image.channel(x, y, 2) < 20;
}

bool isGlyph(const Image& image, int x, int y) {
    return image.channel(x, y, 0) > 20 && image.channel(x, y, 1) > 20;
}

/// What the red rules cover: first and last touched row, and the covered area in
/// pixels (each pixel weighted by its sRGB decoded red coverage).
struct RuleInk {
    int top = -1;
    int bottom = -1;
    double area = 0.0;
    int leftmost = -1;
    int rightmost = -1;

    bool empty() const { return top < 0; }

    int height() const { return bottom - top + 1; }
};

RuleInk measureRules(const Image& image) {
    RuleInk ink;
    for (int y = 0; y < static_cast<int>(image.height); ++y) {
        for (int x = 0; x < static_cast<int>(image.width); ++x) {
            if (!isRule(image, x, y)) {
                continue;
            }
            ink.top = ink.top < 0 ? y : std::min(ink.top, y);
            ink.bottom = std::max(ink.bottom, y);
            ink.leftmost = ink.leftmost < 0 ? x : std::min(ink.leftmost, x);
            ink.rightmost = std::max(ink.rightmost, x);
            ink.area += jewel::linearFromSrgb(static_cast<float>(image.channel(x, y, 0)) / 255.0f);
        }
    }
    return ink;
}

/// Distinct rows that contain at least one rule pixel, top to bottom.
std::vector<int> ruleRows(const Image& image) {
    std::vector<int> rows;
    for (int y = 0; y < static_cast<int>(image.height); ++y) {
        for (int x = 0; x < static_cast<int>(image.width); ++x) {
            if (isRule(image, x, y)) {
                rows.push_back(y);
                break;
            }
        }
    }
    return rows;
}

int countBands(const std::vector<int>& rows) {
    int bands = rows.empty() ? 0 : 1;
    for (std::size_t index = 1; index < rows.size(); ++index) {
        if (rows[index] != rows[index - 1] + 1) {
            ++bands;
        }
    }
    return bands;
}

} // namespace

TEST_CASE("An underline paints below the baseline", "[golden][text]") {
    if (testFontPath().empty()) {
        SKIP("this machine has no segoeui.ttf");
    }
    Fixture& fixture = ::jewel::golden::fixture();
    if (!fixture.ready()) {
        SKIP("no render device: " << fixture.failure);
    }

    const Point origin{10.0f, 10.0f};
    TextStyle style = makeStyle(24.0f);
    TextDecoration underline;
    underline.line = TextDecorationLine::Underline;
    underline.thickness = 3.0f;
    underline.offset = 4.0f;
    style.decorations = {underline};

    const TextLayout layout = TextLayout::create("HI", style, 0.0f, 1.0f);
    REQUIRE_FALSE(layout.empty());
    REQUIRE(layout.decorationRects().size() == 1);

    const float baseline = origin.y + layout.metrics().baseline;
    const TextDecorationRect rule = layout.decorationRects()[0];
    CHECK(rule.bounds.y == Catch::Approx(layout.metrics().baseline + 4.0f));
    CHECK(rule.bounds.height == Catch::Approx(3.0f));

    GlyphCache cache;
    cache.beginFrame(1);
    const Image image = fixture.render(sceneWith(layout, origin, cache));
    dump(image, "text_underline");

    const RuleInk ink = measureRules(image);
    REQUIRE_FALSE(ink.empty());
    const float ruleTop = origin.y + rule.bounds.y;
    const float ruleBottom = ruleTop + rule.bounds.height;
    CHECK(ink.top == static_cast<int>(std::floor(ruleTop)));
    CHECK(ink.bottom == static_cast<int>(std::ceil(ruleBottom)) - 1);
    // No ink between the baseline and the rule: the offset is respected.
    for (int y = static_cast<int>(std::floor(baseline)) + 1; y < ink.top; ++y) {
        CHECK_FALSE(isRule(image, ink.leftmost, y));
    }
    // The covered area is the rule box, giving or taking anti-aliased edges.
    CHECK(ink.area ==
          Catch::Approx(static_cast<double>(rule.bounds.width) * rule.bounds.height).epsilon(0.12));
    // One pixel of anti-aliasing may hang off each end of the rule box.
    CHECK(ink.leftmost >= static_cast<int>(std::floor(origin.x + rule.bounds.x)) - 1);
    CHECK(ink.rightmost <= static_cast<int>(std::ceil(origin.x + rule.bounds.right())));

    // Glyphs paint above the rule.
    bool sawGlyph = false;
    for (int y = 0; y < ink.top && !sawGlyph; ++y) {
        for (int x = ink.leftmost; x <= ink.rightmost && !sawGlyph; ++x) {
            sawGlyph = isGlyph(image, x, y);
        }
    }
    CHECK(sawGlyph);
    CHECK(fixture.device->validationErrorCount() == 0);
}

TEST_CASE("A strikethrough crosses the glyph body above the baseline", "[golden][text]") {
    if (testFontPath().empty()) {
        SKIP("this machine has no segoeui.ttf");
    }
    Fixture& fixture = ::jewel::golden::fixture();
    if (!fixture.ready()) {
        SKIP("no render device: " << fixture.failure);
    }

    const Point origin{10.0f, 10.0f};
    TextStyle style = makeStyle(32.0f);
    TextDecoration strike;
    strike.line = TextDecorationLine::Strikethrough;
    strike.thickness = 2.0f;
    style.decorations = {strike};

    const TextLayout layout = TextLayout::create("HI", style, 0.0f, 1.0f);
    REQUIRE_FALSE(layout.empty());
    REQUIRE(layout.decorationRects().size() == 1);
    const float baseline = origin.y + layout.metrics().baseline;
    const TextDecorationRect rule = layout.decorationRects()[0];
    CHECK(rule.bounds.bottom() < layout.metrics().baseline);

    GlyphCache cache;
    cache.beginFrame(1);
    const Image image = fixture.render(sceneWith(layout, origin, cache));
    dump(image, "text_strikethrough");

    const RuleInk ink = measureRules(image);
    REQUIRE_FALSE(ink.empty());
    CHECK(ink.bottom < static_cast<int>(std::lround(baseline)));
    CHECK(ink.top >= static_cast<int>(std::floor(origin.y + rule.bounds.y)));
    CHECK(ink.bottom <= static_cast<int>(std::ceil(origin.y + rule.bounds.bottom())) - 1);

    // Columns where glyph ink sits both above and below the rule prove it crosses
    // the glyph body instead of floating beside it.
    int crossingColumns = 0;
    for (int x = 0; x < static_cast<int>(image.width); ++x) {
        if (isGlyph(image, x, ink.top - 2) && isGlyph(image, x, ink.bottom + 2)) {
            ++crossingColumns;
        }
    }
    CHECK(crossingColumns > 0);
}

TEST_CASE("Decoration thickness keeps its physical size across DPI", "[golden][text]") {
    if (testFontPath().empty()) {
        SKIP("this machine has no segoeui.ttf");
    }
    Fixture& fixture = ::jewel::golden::fixture();
    if (!fixture.ready()) {
        SKIP("no render device: " << fixture.failure);
    }

    TextStyle style = makeStyle(20.0f);
    TextDecoration underline;
    underline.thickness = 1.0f; // DIP
    underline.offset = 3.0f;
    style.decorations = {underline};

    const Point origin{8.0f, 8.0f};
    const TextLayout standard = TextLayout::create("HI", style, 0.0f, 1.0f);
    REQUIRE_FALSE(standard.empty());
    GlyphCache standardCache;
    standardCache.beginFrame(1);
    const Image oneX = fixture.render(sceneWith(standard, origin, standardCache), 128, 1.0f);
    dump(oneX, "text_underline_dpi1");

    const TextLayout hidpi = TextLayout::create("HI", style, 0.0f, 2.0f);
    REQUIRE_FALSE(hidpi.empty());
    GlyphCache hidpiCache;
    hidpiCache.beginFrame(1);
    const Image twoX = fixture.render(sceneWith(hidpi, origin, hidpiCache), 128, 2.0f);
    dump(twoX, "text_underline_dpi2");

    const RuleInk oneXInk = measureRules(oneX);
    const RuleInk twoXInk = measureRules(twoX);
    REQUIRE_FALSE(oneXInk.empty());
    REQUIRE_FALSE(twoXInk.empty());

    // Same DIP geometry: twice the device pixels per DIP means four times the area
    // and a band that starts twice as far down the image.
    CHECK(twoXInk.area == Catch::Approx(oneXInk.area * 4.0).epsilon(0.12));
    CHECK(twoXInk.top == Catch::Approx(oneXInk.top * 2.0).margin(1.0));
    CHECK(twoXInk.bottom == Catch::Approx(oneXInk.bottom * 2.0 + 1.0).margin(1.0));
    // One DIP of thickness touches one device row at 1x (two once anti-aliasing
    // reaches a neighbour) and twice as many at 2x.
    CHECK(oneXInk.height() <= 2);
    CHECK(twoXInk.height() == Catch::Approx(oneXInk.height() * 2).margin(1));
}

TEST_CASE("Every line gets its own decorations", "[golden][text]") {
    if (testFontPath().empty()) {
        SKIP("this machine has no segoeui.ttf");
    }
    Fixture& fixture = ::jewel::golden::fixture();
    if (!fixture.ready()) {
        SKIP("no render device: " << fixture.failure);
    }

    TextStyle style = makeStyle(16.0f);
    style.wrapping = TextWrapping::Wrap;
    TextDecoration underline;
    underline.thickness = 2.0f;
    underline.offset = 2.0f;
    style.decorations = {underline};

    const TextLayout layout = TextLayout::create("one two three four", style, 70.0f, 1.0f);
    REQUIRE_FALSE(layout.empty());
    REQUIRE(layout.lineCount() >= 2);
    REQUIRE(layout.decorationRects().size() == layout.lineCount());
    for (std::size_t index = 0; index < layout.lineCount(); ++index) {
        CHECK(layout.decorationRects()[index].bounds.y ==
              Catch::Approx(layout.lines()[index].baseline + 2.0f));
        CHECK(layout.decorationRects()[index].bounds.x ==
              Catch::Approx(layout.lines()[index].bounds.x));
        CHECK(layout.decorationRects()[index].bounds.width ==
              Catch::Approx(layout.lines()[index].width));
    }

    GlyphCache cache;
    cache.beginFrame(1);
    const Point origin{6.0f, 6.0f};
    const Image image = fixture.render(sceneWith(layout, origin, cache), 128, 1.0f);
    dump(image, "text_underline_lines");

    const std::vector<int> rows = ruleRows(image);
    REQUIRE_FALSE(rows.empty());
    CHECK(countBands(rows) == static_cast<int>(layout.lineCount()));
    // Every band starts where its line's rule starts.
    std::vector<int> bandStarts;
    bandStarts.push_back(rows.front());
    for (std::size_t index = 1; index < rows.size(); ++index) {
        if (rows[index] != rows[index - 1] + 1) {
            bandStarts.push_back(rows[index]);
        }
    }
    for (std::size_t index = 0; index < bandStarts.size() && index < layout.lineCount(); ++index) {
        const float expected = origin.y + layout.lines()[index].baseline + 2.0f;
        CHECK(bandStarts[index] == Catch::Approx(expected).margin(1.0));
    }
}
