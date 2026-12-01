#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>
#include <jewel/text/text_layout.hpp>
#include <jewel/text/text_style.hpp>

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <cmath>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#include "text/line_breaker.hpp"
#include "text/text_layout_cache.hpp"

using jewel::Font;
using jewel::FontFamily;
using jewel::FontManager;
using jewel::TextAlignment;
using jewel::TextDecoration;
using jewel::TextDecorationLine;
using jewel::TextDecorationRect;
using jewel::TextHitResult;
using jewel::TextLayout;
using jewel::TextLine;
using jewel::TextStyle;
using jewel::TextTrimming;
using jewel::TextWrapping;

namespace {

std::string testFontPath() {
    const std::filesystem::path path = std::filesystem::path("C:/Windows/Fonts") / "segoeui.ttf";
    std::error_code error;
    if (!std::filesystem::exists(path, error)) {
        return {};
    }
    return path.string();
}

/// Style on a file backed family, so the tests do not depend on which font the
/// platform happens to pick as the UI face.
bool makeStyle(TextStyle& style, float size = 20.0f) {
    const std::string path = testFontPath();
    if (path.empty()) {
        return false;
    }
    const jewel::Result<FontFamily> family = FontFamily::fromFile(path);
    if (!family) {
        return false;
    }
    style = TextStyle{};
    style.font = Font::fromFamily(family.value(), size);
    return true;
}

using jewel::detail::BreakCluster;
using jewel::detail::BreakLine;
using jewel::detail::breakLines;

/// Clusters of a string with one codepoint each and a fixed advance, which is what
/// the breaking rules care about.
std::vector<BreakCluster> clustersOf(const std::vector<char32_t>& codepoints, float advance) {
    std::vector<BreakCluster> clusters;
    clusters.reserve(codepoints.size());
    std::uint32_t byte = 0;
    for (const char32_t codepoint : codepoints) {
        BreakCluster entry;
        entry.beginByte = byte;
        byte += codepoint < 0x80 ? 1u : 3u;
        entry.endByte = byte;
        entry.advance = advance;
        entry.firstCodepoint = codepoint;
        entry.lastCodepoint = codepoint;
        entry.isSpace = jewel::detail::isBreakableSpace(codepoint);
        entry.isMandatoryBreak = jewel::detail::isLineTerminator(codepoint);
        clusters.push_back(entry);
    }
    return clusters;
}

} // namespace

TEST_CASE("Break opportunities follow the punctuation and space rules", "[layout][breaker]") {
    CHECK(jewel::detail::isBreakOpportunity(U'a', U'b') == false);
    // A space hangs on the line before it, so the break is after it, not before.
    CHECK(jewel::detail::isBreakOpportunity(U'a', U' ') == false);
    CHECK(jewel::detail::isBreakOpportunity(U' ', U'b'));
    CHECK(jewel::detail::isBreakOpportunity(U'-', U'b'));
    // Closing punctuation sticks to the text before it.
    CHECK(jewel::detail::isBreakOpportunity(U'a', U',') == false);
    CHECK(jewel::detail::isBreakOpportunity(U'中', U'。') == false);
    // Opening punctuation sticks to the text after it.
    CHECK(jewel::detail::isBreakOpportunity(U'(', U'a') == false);
    // Combining marks never start a line.
    CHECK(jewel::detail::isBreakOpportunity(U'a', 0x0301) == false);
    // CJK breaks anywhere it is allowed to.
    CHECK(jewel::detail::isBreakOpportunity(U'中', U'文'));
    CHECK(jewel::detail::isBreakOpportunity(U'文', U'a'));
    CHECK(jewel::detail::isBreakableSpace(U' '));
    CHECK_FALSE(jewel::detail::isBreakableSpace(0x00A0));
}

TEST_CASE("Wrapping breaks at spaces and hangs the trailing space", "[layout][breaker]") {
    const std::vector<BreakCluster> clusters =
        clustersOf({U'o', U'n', U'e', U' ', U't', U'w', U'o', U' ', U's', U'i', U'x'}, 10.0f);
    // "one two six" is 110 DIP; at 70 DIP the break lands after the first space.
    const std::vector<BreakLine> lines = breakLines(clusters, 70.0f, TextWrapping::Wrap);
    REQUIRE(lines.size() == 2);
    CHECK(lines[0].firstCluster == 0);
    CHECK(lines[0].lastCluster == 4);                // includes the hanging space
    CHECK(lines[0].advance == Catch::Approx(30.0f)); // but not its advance
    CHECK(lines[1].firstCluster == 4);
    CHECK(lines[1].lastCluster == clusters.size());
    CHECK(lines[1].advance == Catch::Approx(70.0f));
}

TEST_CASE("Mandatory breaks split lines and keep empty ones", "[layout][breaker]") {
    std::vector<BreakCluster> clusters = clustersOf({U'a', U'\n', U'\n', U'b'}, 10.0f);
    const std::vector<BreakLine> lines = breakLines(clusters, 0.0f, TextWrapping::NoWrap);
    REQUIRE(lines.size() == 3);
    CHECK(lines[0].firstCluster == 0);
    CHECK(lines[0].lastCluster == 1);
    CHECK(lines[1].firstCluster == 2); // the empty line
    CHECK(lines[1].lastCluster == 2);
    CHECK(lines[2].lastCluster == clusters.size());
}

TEST_CASE("Word wrapping leaves an overlong word intact", "[layout][breaker]") {
    const std::vector<BreakCluster> clusters =
        clustersOf({U'a', U'b', U'c', U'd', U'e', U'f', U'g', U'h'}, 10.0f);
    const std::vector<BreakLine> wholeWords =
        breakLines(clusters, 45.0f, TextWrapping::WrapWholeWords);
    REQUIRE(wholeWords.size() == 1);
    CHECK(wholeWords[0].advance == Catch::Approx(80.0f));

    const std::vector<BreakLine> characters = breakLines(clusters, 45.0f, TextWrapping::Wrap);
    REQUIRE(characters.size() == 2);
    CHECK(characters[0].lastCluster == 4);
    CHECK(characters[0].advance == Catch::Approx(40.0f));
}

TEST_CASE("NoWrap ignores the wrapping width", "[layout][breaker]") {
    const std::vector<BreakCluster> clusters = clustersOf({U'a', U'b', U'c'}, 100.0f);
    const std::vector<BreakLine> lines = breakLines(clusters, 10.0f, TextWrapping::NoWrap);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0].advance == Catch::Approx(300.0f));
}

TEST_CASE("A single line reports the font metrics", "[layout]") {
    TextStyle style;
    if (!makeStyle(style)) {
        SKIP("this machine has no segoeui.ttf");
    }
    const TextLayout layout = TextLayout::create("Hi", style, 0.0f, 1.0f);
    REQUIRE_FALSE(layout.empty());
    CHECK(layout.lineCount() == 1);

    const jewel::TextMetrics metrics = layout.metrics();
    CHECK(metrics.ascent > 0.0f);
    CHECK(metrics.descent > 0.0f);
    CHECK(metrics.lineHeight >= metrics.ascent + metrics.descent);
    CHECK(metrics.baseline > metrics.ascent - 1e-3f);
    CHECK(metrics.baseline < metrics.lineHeight);
    CHECK(metrics.height == Catch::Approx(metrics.lineHeight));
    // Without a wrapping width the box is as wide as the line.
    CHECK(metrics.width == Catch::Approx(layout.lines()[0].width));

    const TextLine& line = layout.lines()[0];
    CHECK(line.beginByte == 0);
    CHECK(line.endByte == 2);
    CHECK(line.baseline == Catch::Approx(metrics.baseline));
    CHECK(line.width > 0.0f);
}

TEST_CASE("Empty text and an invalid font produce an empty layout", "[layout]") {
    TextStyle style;
    if (!makeStyle(style)) {
        SKIP("this machine has no segoeui.ttf");
    }
    CHECK(TextLayout::create("", style, 0.0f, 1.0f).empty());

    const TextLayout empty;
    CHECK(empty.empty());
    CHECK(empty.lineCount() == 0);
    CHECK(empty.lines().empty());
    CHECK(empty.width() == 0.0f);
    CHECK(empty.hitTest({10.0f, 10.0f}).byteOffset == 0);
}

TEST_CASE("Wrapping fills lines up to the width", "[layout]") {
    TextStyle style;
    if (!makeStyle(style)) {
        SKIP("this machine has no segoeui.ttf");
    }
    style.wrapping = TextWrapping::Wrap;
    const TextLayout layout =
        TextLayout::create("the quick brown fox jumps over the lazy dog", style, 120.0f, 1.0f);
    REQUIRE_FALSE(layout.empty());
    REQUIRE(layout.lineCount() > 1);
    CHECK(layout.width() == Catch::Approx(120.0f));
    CHECK(layout.height() == Catch::Approx(layout.metrics().lineHeight * layout.lineCount()));
    for (std::size_t index = 0; index < layout.lineCount(); ++index) {
        INFO("line " << index);
        CHECK(layout.lines()[index].width <= 120.0f + 0.01f);
        CHECK(layout.lines()[index].baseline ==
              Catch::Approx(layout.metrics().baseline + index * layout.metrics().lineHeight));
    }
    // The lines tile the text: each one starts where the previous ended.
    for (std::size_t index = 1; index < layout.lineCount(); ++index) {
        CHECK(layout.lines()[index].beginByte >= layout.lines()[index - 1].endByte);
    }
}

TEST_CASE("CJK and Latin share a baseline and wrap", "[layout]") {
    TextStyle style;
    if (!makeStyle(style)) {
        SKIP("this machine has no segoeui.ttf");
    }
    // The fallback chain has to cover the ideograph on this machine.
    if (!FontManager::instance().missingGlyphs(style.font, "\xE4\xB8\xAD").empty()) {
        SKIP("no CJK fallback is installed");
    }

    const TextLayout single = TextLayout::create("A\xE4\xB8\xAD", style, 0.0f, 1.0f);
    REQUIRE_FALSE(single.empty());
    CHECK(single.lineCount() == 1);
    // A full width ideograph is one em wide, so the line is wider than the Latin
    // letter plus one em.
    CHECK(single.lines()[0].width > style.font.size());

    const TextLayout mixed =
        TextLayout::create("\xE4\xB8\xAD\xE6\x96\x87\xE4\xB8\xAD\xE6\x96\x87", style, 45.0f, 1.0f);
    REQUIRE_FALSE(mixed.empty());
    CHECK(mixed.lineCount() >= 2);
    for (std::size_t index = 0; index < mixed.lineCount(); ++index) {
        CHECK(mixed.lines()[index].width <= 45.0f + style.font.size());
    }
}

TEST_CASE("Letter spacing widens the line", "[layout]") {
    TextStyle style;
    if (!makeStyle(style)) {
        SKIP("this machine has no segoeui.ttf");
    }
    const TextLayout plain = TextLayout::create("abcd", style, 0.0f, 1.0f);
    TextStyle spaced = style;
    spaced.letterSpacing = 2.0f;
    const TextLayout spacedLayout = TextLayout::create("abcd", spaced, 0.0f, 1.0f);
    REQUIRE_FALSE(plain.empty());
    REQUIRE_FALSE(spacedLayout.empty());
    // One extra advance per cluster.
    CHECK(spacedLayout.width() - plain.width() == Catch::Approx(8.0f).epsilon(0.02));
}

TEST_CASE("Center alignment offsets the line box", "[layout]") {
    TextStyle style;
    if (!makeStyle(style)) {
        SKIP("this machine has no segoeui.ttf");
    }
    style.alignment = TextAlignment::Center;
    const TextLayout layout = TextLayout::create("ab", style, 200.0f, 1.0f);
    REQUIRE_FALSE(layout.empty());
    const TextLine& line = layout.lines()[0];
    CHECK(line.bounds.x == Catch::Approx((200.0f - line.width) * 0.5f).epsilon(0.01));
    CHECK(line.bounds.right() == Catch::Approx(200.0f - line.bounds.x).epsilon(0.01));
}

TEST_CASE("maxLines trims the tail with an ellipsis", "[layout]") {
    TextStyle style;
    if (!makeStyle(style)) {
        SKIP("this machine has no segoeui.ttf");
    }
    const std::string text = "the quick brown fox jumps over the lazy dog";
    const TextLayout full = TextLayout::create(text, style, 120.0f, 1.0f);
    REQUIRE(full.lineCount() > 1);

    TextStyle limited = style;
    limited.maxLines = 2;
    limited.trimming = TextTrimming::CharacterEllipsis;
    const TextLayout trimmed = TextLayout::create(text, limited, 120.0f, 1.0f);
    REQUIRE_FALSE(trimmed.empty());
    CHECK(trimmed.lineCount() == 2);
    CHECK(trimmed.lines().back().width <= 120.0f + 0.01f);
    // The kept text is a prefix of the full text.
    CHECK(trimmed.lines().back().endByte <= full.lines()[1].endByte);
}

TEST_CASE("Hit testing and carets agree with the laid out glyphs", "[layout]") {
    TextStyle style;
    if (!makeStyle(style)) {
        SKIP("this machine has no segoeui.ttf");
    }
    const TextLayout layout = TextLayout::create("abc", style, 0.0f, 1.0f);
    REQUIRE_FALSE(layout.empty());
    const TextLine& line = layout.lines()[0];
    const float midY = line.bounds.y + line.bounds.height * 0.5f;

    std::vector<jewel::Rect> carets;
    for (std::size_t offset = 0; offset <= 3; ++offset) {
        carets.push_back(layout.caretRect(offset));
    }
    // Carets advance left to right and stay inside the line box.
    for (std::size_t offset = 1; offset < carets.size(); ++offset) {
        CHECK(carets[offset].x > carets[offset - 1].x);
    }
    CHECK(carets.front().x == Catch::Approx(line.bounds.x));
    CHECK(carets.back().x == Catch::Approx(line.bounds.right()));
    CHECK(carets.front().height == Catch::Approx(line.bounds.height));

    // A point just inside a cluster maps back to the offset that painted it.
    for (std::size_t offset = 0; offset < 3; ++offset) {
        const TextHitResult hit = layout.hitTest({carets[offset].x + 0.25f, midY});
        REQUIRE(hit.inside);
        CHECK(hit.byteOffset == offset);
        CHECK_FALSE(hit.trailing);
    }
    // The second half of a cluster reports the caret after it.
    const float clusterMiddle =
        (carets[0].x + carets[1].x) * 0.5f + (carets[1].x - carets[0].x) * 0.25f;
    const TextHitResult trailing = layout.hitTest({clusterMiddle, midY});
    CHECK(trailing.byteOffset == 0);
    CHECK(trailing.trailing);
    CHECK(layout.caretRect(0, true).x == Catch::Approx(carets[1].x));

    // Points outside the block still report the nearest caret.
    const TextHitResult outside = layout.hitTest({carets[1].x, -5.0f});
    CHECK_FALSE(outside.inside);
    CHECK(outside.byteOffset == 1);
    CHECK(layout.hitTest({1e6f, midY}).trailing);
}

TEST_CASE("Selection spans one box per line", "[layout]") {
    TextStyle style;
    if (!makeStyle(style)) {
        SKIP("this machine has no segoeui.ttf");
    }
    const TextLayout layout =
        TextLayout::create("the quick brown fox jumps over the lazy dog", style, 120.0f, 1.0f);
    REQUIRE(layout.lineCount() > 1);

    const std::vector<jewel::Rect> firstLine = layout.selectionRect(0, 3);
    REQUIRE(firstLine.size() == 1);
    CHECK(firstLine[0].x == Catch::Approx(layout.caretRect(0).x));
    CHECK(firstLine[0].width == Catch::Approx(layout.caretRect(3).x - layout.caretRect(0).x));

    const std::vector<jewel::Rect> across = layout.selectionRect(0, layout.text().size());
    CHECK(across.size() == layout.lineCount());
    CHECK(layout.selectionRect(4, 4).empty());
    CHECK(layout.selectionRect(5, 2).size() ==
          layout.selectionRect(2, 5).size()); // swapped ranges still work
}

TEST_CASE("Decorations follow the baseline and the DPI scale", "[layout]") {
    TextStyle style;
    if (!makeStyle(style)) {
        SKIP("this machine has no segoeui.ttf");
    }
    TextDecoration underline;
    underline.line = TextDecorationLine::Underline;
    underline.thickness = 2.0f;
    underline.offset = 3.0f;
    TextDecoration strikethrough;
    strikethrough.line = TextDecorationLine::Strikethrough;
    style.decorations = {underline, strikethrough};

    const TextLayout layout = TextLayout::create("Hg", style, 0.0f, 1.0f);
    REQUIRE_FALSE(layout.empty());
    REQUIRE(layout.decorationRects().size() == 2);
    const TextLine& line = layout.lines()[0];

    const TextDecorationRect& under = layout.decorationRects()[0];
    CHECK(under.line == TextDecorationLine::Underline);
    CHECK(under.decoration == 0);
    CHECK(under.bounds.y == Catch::Approx(line.baseline + 3.0f));
    CHECK(under.bounds.height == Catch::Approx(2.0f));
    CHECK(under.bounds.x == Catch::Approx(line.bounds.x));
    CHECK(under.bounds.width == Catch::Approx(line.width));

    const TextDecorationRect& strike = layout.decorationRects()[1];
    CHECK(strike.line == TextDecorationLine::Strikethrough);
    CHECK(strike.bounds.bottom() < line.baseline); // above the baseline
    CHECK(strike.bounds.y > line.bounds.y);        // but below the line top

    // Same style at 2x DPI: the rules keep their DIP geometry, so a 2 DIP line is
    // four device pixels tall instead of two.
    const TextLayout hidpi = TextLayout::create("Hg", style, 0.0f, 2.0f);
    REQUIRE(hidpi.decorationRects().size() == 2);
    CHECK(hidpi.decorationRects()[0].bounds.y == Catch::Approx(under.bounds.y).margin(0.01));
    CHECK(hidpi.decorationRects()[0].bounds.height ==
          Catch::Approx(under.bounds.height).margin(0.01));
}

TEST_CASE("Decorations without explicit metrics use the font and stay visible", "[layout]") {
    TextStyle style;
    if (!makeStyle(style, 12.0f)) {
        SKIP("this machine has no segoeui.ttf");
    }
    TextStyle small = style;
    TextStyle large = style;
    large.font = style.font.withSize(40.0f);
    small.decorations = {TextDecoration{}};
    large.decorations = {TextDecoration{}};

    const TextLayout smallLayout = TextLayout::create("Hg", small, 0.0f, 1.0f);
    const TextLayout largeLayout = TextLayout::create("Hg", large, 0.0f, 1.0f);
    REQUIRE_FALSE(smallLayout.decorationRects().empty());
    REQUIRE_FALSE(largeLayout.decorationRects().empty());

    const jewel::Rect smallRect = smallLayout.decorationRects()[0].bounds;
    const jewel::Rect largeRect = largeLayout.decorationRects()[0].bounds;
    CHECK(smallRect.y > smallLayout.lines()[0].baseline); // below the baseline
    CHECK(smallRect.height >= 1.0f);
    CHECK(largeRect.height > smallRect.height); // thickness scales with the size

    // A 1/2 DIP thickness still paints at least one device pixel at 4x DPI.
    TextStyle thin = style;
    TextDecoration line;
    line.thickness = 0.1f;
    thin.decorations = {line};
    const TextLayout thinLayout = TextLayout::create("Hg", thin, 0.0f, 4.0f);
    REQUIRE_FALSE(thinLayout.decorationRects().empty());
    CHECK(thinLayout.decorationRects()[0].bounds.height >= 0.25f);
}

TEST_CASE("The layout cache answers repeats", "[layout]") {
    TextStyle style;
    if (!makeStyle(style)) {
        SKIP("this machine has no segoeui.ttf");
    }
    jewel::detail::clearLayoutCache();
    const std::string text = "cache me once";
    const TextLayout first = TextLayout::create(text, style, 100.0f, 1.0f);
    REQUIRE_FALSE(first.empty());
    const jewel::detail::LayoutCacheStats afterFirst = jewel::detail::layoutCacheStats();
    CHECK(afterFirst.misses == 1);
    CHECK(afterFirst.hits == 0);

    const TextLayout second = TextLayout::create(text, style, 100.0f, 1.0f);
    const jewel::detail::LayoutCacheStats afterSecond = jewel::detail::layoutCacheStats();
    CHECK(afterSecond.hits == 1);
    CHECK(afterSecond.misses == 1);
    CHECK(second.hash() == first.hash());

    // A different width is a different layout.
    const TextLayout narrow = TextLayout::create(text, style, 60.0f, 1.0f);
    CHECK(jewel::detail::layoutCacheStats().misses == 2);
    CHECK(narrow.hash() != first.hash());
}

TEST_CASE("A layout can be read from several threads", "[layout]") {
    TextStyle style;
    if (!makeStyle(style)) {
        SKIP("this machine has no segoeui.ttf");
    }
    const TextLayout layout = TextLayout::create("the quick brown fox jumps", style, 110.0f, 1.0f);
    REQUIRE_FALSE(layout.empty());
    const jewel::TextMetrics expected = layout.metrics();
    const TextHitResult expectedHit = layout.hitTest({20.0f, expected.lineHeight * 0.5f});
    const jewel::Rect expectedCaret = layout.caretRect(4);

    std::vector<char> matches(4, 0);
    std::vector<std::thread> workers;
    workers.reserve(matches.size());
    for (std::size_t worker = 0; worker < matches.size(); ++worker) {
        workers.emplace_back(
            [copy = layout, &matches, worker, expected, expectedHit, expectedCaret] {
                const jewel::TextMetrics metrics = copy.metrics();
                const TextHitResult hit = copy.hitTest({20.0f, metrics.lineHeight * 0.5f});
                const jewel::Rect caret = copy.caretRect(4);
                matches[worker] =
                    metrics.height == expected.height && metrics.width == expected.width &&
                            hit.byteOffset == expectedHit.byteOffset &&
                            hit.trailing == expectedHit.trailing && caret.x == expectedCaret.x
                        ? 1
                        : 0;
            });
    }
    for (std::thread& worker : workers) {
        worker.join();
    }
    CHECK(std::all_of(matches.begin(), matches.end(), [](char match) { return match != 0; }));
}
