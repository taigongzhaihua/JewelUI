#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>

#include <catch_amalgamated.hpp>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "text/fallback.hpp"

using jewel::Font;
using jewel::FontFallbackPolicy;
using jewel::FontFamily;
using jewel::FontFamilyList;
using jewel::FontStyle;
using jewel::FontWeight;
using jewel::GenericFamily;
using jewel::detail::FaceStyleInfo;
using jewel::detail::FontResolver;
using jewel::detail::ItemizeOptions;
using jewel::detail::ItemizeResult;
using jewel::detail::ResolvedFace;
using jewel::detail::TextRun;

namespace {

/// Coverage table for one family, keyed by FontFamily::key() so the tests never
/// touch a real font file.
struct FakeFace {
    std::vector<std::pair<char32_t, char32_t>> ranges;
    FaceStyleInfo style;
    bool color = false;
};

class FakeResolver final : public FontResolver {
public:
    std::unordered_map<std::string, FakeFace> faces;

    void add(const FontFamily& family,
             std::vector<std::pair<char32_t, char32_t>> ranges,
             FaceStyleInfo style = {},
             bool color = false) {
        faces[std::string(family.key())] = FakeFace{std::move(ranges), style, color};
    }

    bool covers(const FontFamily& family, char32_t codepoint) override {
        const auto found = faces.find(std::string(family.key()));
        if (found == faces.end()) {
            return false;
        }
        for (const auto& [first, last] : found->second.ranges) {
            if (codepoint >= first && codepoint <= last) {
                return true;
            }
        }
        return false;
    }

    bool providesColorEmoji(const FontFamily& family, const Font&) override {
        const auto found = faces.find(std::string(family.key()));
        return found != faces.end() && found->second.color;
    }

    ResolvedFace matchFace(const FontFamily& family, const Font&) override {
        ResolvedFace resolved;
        resolved.family = family;
        if (const auto found = faces.find(std::string(family.key())); found != faces.end()) {
            resolved.style = found->second.style;
        }
        return resolved;
    }
};

constexpr char32_t kLatinFirst = 0x0020; // space
constexpr char32_t kLatinLast = 0x007E;
constexpr char32_t kGreekFirst = 0x0391;
constexpr char32_t kGreekLast = 0x03C9;
constexpr char32_t kHanFirst = 0x4E00;
constexpr char32_t kHanLast = 0x9FFF;
constexpr char32_t kEmojiFirst = 0x1F600;
constexpr char32_t kEmojiLast = 0x1F64F;

FontFamily sans() {
    return FontFamily::generic(GenericFamily::SansSerif);
}

FontFamily serif() {
    return FontFamily::generic(GenericFamily::Serif);
}

FontFamily mono() {
    return FontFamily::generic(GenericFamily::Monospace);
}

FontFamily emoji() {
    return FontFamily::generic(GenericFamily::Emoji);
}

Font makeFont(const FontFamily& primary) {
    return Font::fromFamily(primary, 16.0f);
}

ItemizeResult
itemize(std::string_view text, const Font& font, FontResolver& resolver, ItemizeOptions options) {
    return jewel::detail::itemizeText(text, font, resolver, options);
}

} // namespace

TEST_CASE("Script tags cover the common writing systems", "[fallback]") {
    using jewel::detail::scriptOf;
    CHECK(scriptOf(U'A') == "Latn");
    CHECK(scriptOf(U'z') == "Latn");
    CHECK(scriptOf(0x03A9) == "Grek");  // Ω
    CHECK(scriptOf(0x0416) == "Cyrl");  // Ж
    CHECK(scriptOf(0x4E2D) == "Hani");  // 中
    CHECK(scriptOf(0x3042) == "Hira");  // あ
    CHECK(scriptOf(0x30A2) == "Kana");  // ア
    CHECK(scriptOf(0xAC00) == "Hang");  // 가
    CHECK(scriptOf(0x0645) == "Arab");  // م
    CHECK(scriptOf(0x05D0) == "Hebr");  // א
    CHECK(scriptOf(0x0E01) == "Thai");  // ก
    CHECK(scriptOf(0x0301) == "Zinh");  // combining acute
    CHECK(scriptOf(0x1F600) == "Zsye"); // 😀
    CHECK(scriptOf(U' ') == "Zyyy");
    CHECK(scriptOf(U'7') == "Zyyy");
}

TEST_CASE("UTF-8 decoding keeps offsets and repairs invalid bytes", "[fallback]") {
    using jewel::detail::DecodedCodepoint;
    using jewel::detail::decodeUtf8;

    const std::vector<DecodedCodepoint> ascii = decodeUtf8("ab");
    REQUIRE(ascii.size() == 2);
    CHECK(ascii[0].value == U'a');
    CHECK(ascii[1].begin == 1);
    CHECK(ascii[1].end == 2);

    const std::string mixed = std::string("a") + "\xE4\xB8\xAD" + "\xF0\x9F\x98\x80";
    const std::vector<DecodedCodepoint> wide = decodeUtf8(mixed);
    REQUIRE(wide.size() == 3);
    CHECK(wide[1].value == 0x4E2D);
    CHECK(wide[1].begin == 1);
    CHECK(wide[1].end == 4);
    CHECK(wide[2].value == 0x1F600);
    CHECK(wide[2].begin == 4);
    CHECK(wide[2].end == 8);

    // A truncated sequence yields one U+FFFD per leftover byte, so the offsets
    // still cover the whole input.
    const std::vector<DecodedCodepoint> broken = decodeUtf8("\xE4\xB8");
    REQUIRE(broken.size() == 2);
    for (const DecodedCodepoint& codepoint : broken) {
        CHECK(codepoint.value == 0xFFFD);
        CHECK_FALSE(codepoint.valid);
    }
    CHECK(broken.back().end == 2);

    // A stray continuation byte after a valid sequence is repaired in place.
    const std::vector<DecodedCodepoint> stray = decodeUtf8(std::string("\xE4\xB8\x80") + "\x80");
    REQUIRE(stray.size() == 2);
    CHECK(stray[0].value == 0x4E00);
    CHECK(stray[1].value == 0xFFFD);
    CHECK(stray[1].begin == 3);
    CHECK(stray[1].end == 4);

    CHECK(decodeUtf8("").empty());
}

TEST_CASE("Text in one covered family stays a single run", "[fallback]") {
    FakeResolver resolver;
    resolver.add(sans(), {{kLatinFirst, kLatinLast}});

    ItemizeOptions options;
    options.policy.lastResort.add(serif());
    resolver.add(serif(), {{kLatinFirst, kLatinLast}});

    const ItemizeResult result = itemize("Hello", makeFont(sans()), resolver, options);
    REQUIRE(result.runs.size() == 1);
    CHECK(result.runs[0].family == sans());
    CHECK(result.runs[0].script == "Latn");
    CHECK(result.runs[0].begin == 0);
    CHECK(result.runs[0].end == 5);
    CHECK_FALSE(result.runs[0].tofu);
    CHECK_FALSE(result.hasTofu());
}

TEST_CASE("Common and inherited codepoints merge into their neighbours", "[fallback]") {
    FakeResolver resolver;
    resolver.add(sans(), {{kLatinFirst, kLatinLast}, {0x0300, 0x036F}});

    ItemizeOptions options;
    const ItemizeResult result = itemize(" He, llo ", makeFont(sans()), resolver, options);
    REQUIRE(result.runs.size() == 1);
    CHECK(result.runs[0].script == "Latn");
    CHECK(result.runs[0].end == 9);

    // A combining mark inherits the Latin run instead of starting a new one.
    const ItemizeResult combined =
        itemize(std::string("e") + "\xCC\x81", makeFont(sans()), resolver, options);
    REQUIRE(combined.runs.size() == 1);
    CHECK(combined.runs[0].script == "Latn");
}

TEST_CASE("Script chains receive the text the primary family cannot cover", "[fallback]") {
    FakeResolver resolver;
    resolver.add(sans(), {{kLatinFirst, kLatinLast}});
    resolver.add(serif(), {{kHanFirst, kHanLast}});

    ItemizeOptions options;
    options.scriptFallback = [](std::string_view script) {
        FontFamilyList chain;
        if (script == "Hani") {
            chain.add(serif());
        }
        return chain;
    };

    const ItemizeResult result =
        itemize(std::string("a") + "\xE4\xB8\xAD" + "b", makeFont(sans()), resolver, options);
    REQUIRE(result.runs.size() == 3);
    CHECK(result.runs[0].family == sans());
    CHECK(result.runs[0].script == "Latn");
    CHECK(result.runs[1].family == serif());
    CHECK(result.runs[1].script == "Hani");
    CHECK(result.runs[1].begin == 1);
    CHECK(result.runs[1].end == 4);
    CHECK(result.runs[2].family == sans());
    CHECK(result.runs[2].end == 5);
    CHECK_FALSE(result.hasTofu());
}

TEST_CASE("Explicit fallbacks win over the global chain", "[fallback]") {
    FakeResolver resolver;
    resolver.add(sans(), {{kLatinFirst, kLatinLast}});
    resolver.add(mono(), {{kGreekFirst, kGreekLast}});
    resolver.add(serif(), {{kGreekFirst, kGreekLast}});

    Font font = Font::fromFamily(sans(), 16.0f).withFallback(mono());

    ItemizeOptions options;
    options.globalFallback.add(serif());

    const ItemizeResult result = itemize(std::string("a") + "\xCE\xA9", font, resolver, options);
    REQUIRE(result.runs.size() == 2);
    CHECK(result.runs[1].family == mono());
    CHECK(result.runs[1].script == "Grek");
    CHECK_FALSE(result.runs[1].tofu);
}

TEST_CASE("Uncovered codepoints become tofu and are reported", "[fallback]") {
    FakeResolver resolver;
    resolver.add(sans(), {{kLatinFirst, kLatinLast}});

    const ItemizeResult result =
        itemize(std::string("a") + "\xE4\xB8\xAD", makeFont(sans()), resolver, ItemizeOptions{});
    REQUIRE(result.runs.size() == 2);
    CHECK(result.runs[1].tofu);
    CHECK(result.runs[1].family == sans());
    CHECK(result.hasTofu());

    REQUIRE(result.missing.size() == 1);
    CHECK(result.missing[0].codepoint == 0x4E2D);
    CHECK(result.missing[0].script == "Hani");
    CHECK(result.missing[0].offset == 1);

    // Consecutive tofu codepoints form one run and are listed once each.
    const ItemizeResult repeated = itemize(
        std::string("\xE4\xB8\xAD\xE4\xB8\xAD"), makeFont(sans()), resolver, ItemizeOptions{});
    REQUIRE(repeated.runs.size() == 1);
    CHECK(repeated.runs[0].tofu);
    CHECK(repeated.missing.size() == 1);
}

TEST_CASE("The last resort chain is tried last", "[fallback]") {
    FakeResolver resolver;
    resolver.add(sans(), {{kLatinFirst, kLatinLast}});
    resolver.add(emoji(), {{kEmojiFirst, kEmojiLast}});

    ItemizeOptions options;
    options.policy.lastResort.add(emoji());

    const ItemizeResult result =
        itemize(std::string("a") + "\xF0\x9F\x98\x80", makeFont(sans()), resolver, options);
    REQUIRE(result.runs.size() == 2);
    CHECK(result.runs[1].family == emoji());
    CHECK(result.runs[1].script == "Zsye");
    CHECK_FALSE(result.hasTofu());
}

TEST_CASE("Emoji prefer color faces when the policy allows it", "[fallback]") {
    FakeResolver resolver;
    resolver.add(sans(), {{kLatinFirst, kLatinLast}});
    resolver.add(serif(), {{kEmojiFirst, kEmojiLast}});
    resolver.add(emoji(), {{kEmojiFirst, kEmojiLast}}, FaceStyleInfo{}, true);

    const std::string text = std::string("a") + "\xF0\x9F\x98\x80";

    ItemizeOptions colored;
    colored.scriptFallback = [](std::string_view script) {
        FontFamilyList chain;
        if (script == "Zsye") {
            chain.add(serif()); // monochrome symbols first
            chain.add(emoji());
        }
        return chain;
    };
    const ItemizeResult withColor = itemize(text, makeFont(sans()), resolver, colored);
    REQUIRE(withColor.runs.size() == 2);
    CHECK(withColor.runs[1].family == emoji());

    ItemizeOptions monochrome = colored;
    monochrome.policy.preferColorEmoji = false;
    const ItemizeResult withoutColor = itemize(text, makeFont(sans()), resolver, monochrome);
    REQUIRE(withoutColor.runs.size() == 2);
    CHECK(withoutColor.runs[1].family == serif());
}

TEST_CASE("Synthesis follows the matched face and the policy", "[fallback]") {
    FakeResolver resolver;
    resolver.add(sans(), {{kLatinFirst, kLatinLast}}, FaceStyleInfo{400, 5, false, false});

    ItemizeOptions options;
    const Font bold = makeFont(sans()).withWeight(FontWeight::Bold);
    const ItemizeResult boldRun = itemize("a", bold, resolver, options);
    REQUIRE(boldRun.runs.size() == 1);
    CHECK(boldRun.runs[0].syntheticBold);
    CHECK_FALSE(boldRun.runs[0].syntheticOblique);

    // A medium request is close enough to the regular face: nothing is faked.
    const ItemizeResult mediumRun =
        itemize("a", makeFont(sans()).withWeight(FontWeight::Medium), resolver, options);
    REQUIRE(mediumRun.runs.size() == 1);
    CHECK_FALSE(mediumRun.runs[0].syntheticBold);

    // The policy and the font can both veto synthesis.
    ItemizeOptions noSynthesis = options;
    noSynthesis.policy.allowSyntheticBold = false;
    const ItemizeResult vetoed = itemize("a", bold, resolver, noSynthesis);
    REQUIRE(vetoed.runs.size() == 1);
    CHECK_FALSE(vetoed.runs[0].syntheticBold);

    const ItemizeResult fontVetoed = itemize("a", bold.withSyntheticBold(false), resolver, options);
    REQUIRE(fontVetoed.runs.size() == 1);
    CHECK_FALSE(fontVetoed.runs[0].syntheticBold);

    const ItemizeResult italic =
        itemize("a", makeFont(sans()).withStyle(FontStyle::Italic), resolver, options);
    REQUIRE(italic.runs.size() == 1);
    CHECK(italic.runs[0].syntheticOblique);

    // An italic face needs no synthesis.
    FakeResolver italicResolver;
    italicResolver.add(sans(), {{kLatinFirst, kLatinLast}}, FaceStyleInfo{400, 5, true, false});
    const ItemizeResult realItalic =
        itemize("a", makeFont(sans()).withStyle(FontStyle::Italic), italicResolver, options);
    REQUIRE(realItalic.runs.size() == 1);
    CHECK_FALSE(realItalic.runs[0].syntheticOblique);
}

TEST_CASE("Fallback can be switched off for diagnostics", "[fallback]") {
    FakeResolver resolver;
    resolver.add(sans(), {{kLatinFirst, kLatinLast}});
    resolver.add(serif(), {{kHanFirst, kHanLast}});

    ItemizeOptions options;
    options.policy.perRun = false;
    options.scriptFallback = [](std::string_view) {
        FontFamilyList chain;
        chain.add(serif());
        return chain;
    };

    const ItemizeResult result =
        itemize(std::string("a") + "\xE4\xB8\xAD", makeFont(sans()), resolver, options);
    REQUIRE(result.runs.size() == 1);
    CHECK(result.runs[0].family == sans());
    CHECK_FALSE(result.runs[0].tofu);
    CHECK(result.missing.empty());

    // The master switch behaves the same way.
    options.policy.perRun = true;
    options.policy.enabled = false;
    const ItemizeResult disabled =
        itemize(std::string("a") + "\xE4\xB8\xAD", makeFont(sans()), resolver, options);
    REQUIRE(disabled.runs.size() == 1);
    CHECK(disabled.runs[0].family == sans());
}
