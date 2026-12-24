#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "text/font_manager.hpp"

using jewel::Font;
using jewel::FontFamily;
using jewel::FontFamilyList;
using jewel::FontManager;
using jewel::FontStyle;
using jewel::FontWeight;
using jewel::GenericFamily;

namespace {

// 真实系统字体，测试因此也验证了平台字体库；机器上没有这些字体时用例跳过而非失败。
std::string systemFontPath(const wchar_t* fileName) {
    const std::filesystem::path path = std::filesystem::path("C:/Windows/Fonts") / fileName;
    std::error_code error;
    if (!std::filesystem::exists(path, error)) {
        return {};
    }
    return path.string();
}

bool hasInstalledFamily(const std::string& name) {
    const std::vector<std::string> families = FontManager::instance().installedFamilies();
    return std::find(families.begin(), families.end(), name) != families.end();
}

} // namespace

TEST_CASE("Font family names resolve canonically", "[font]") {
    if (!hasInstalledFamily("Segoe UI")) {
        SKIP("this machine has no Segoe UI");
    }

    const jewel::Result<FontFamily> upper = FontFamily::fromName("Segoe UI");
    const jewel::Result<FontFamily> lower = FontFamily::fromName("segoe ui");
    REQUIRE(upper.hasValue());
    REQUIRE(lower.hasValue());
    CHECK(upper.value().source() == FontFamily::Source::Name);
    CHECK(upper.value().name() == "Segoe UI");
    // 大小写不敏感的查找必须落到同一个身份上。
    CHECK(upper.value() == lower.value());
    CHECK(upper.value().hash() == lower.value().hash());
    CHECK(upper.value().key().rfind("name:", 0) == 0);
}

TEST_CASE("An unknown family name reports NotFound", "[font]") {
    const jewel::Result<FontFamily> missing = FontFamily::fromName("JewelUI Missing Family");
    REQUIRE_FALSE(missing.hasValue());
    CHECK(missing.error().code == jewel::ErrorCode::NotFound);
}

TEST_CASE("Loading a font file reads its family name", "[font]") {
    const std::string path = systemFontPath(L"segoeui.ttf");
    if (path.empty()) {
        SKIP("this machine has no segoeui.ttf");
    }

    const jewel::Result<FontFamily> family = FontFamily::fromFile(path);
    REQUIRE(family.hasValue());
    CHECK(family.value().source() == FontFamily::Source::File);
    CHECK_FALSE(family.value().name().empty());
    CHECK(family.value().filePath() == path);
    CHECK(family.value().faceIndex() == 0);
    CHECK(family.value().key().rfind("file:", 0) == 0);
}

TEST_CASE("Loading a font file reports IO and parse failures", "[font]") {
    CHECK(FontFamily::fromFile("").error().code == jewel::ErrorCode::InvalidArgument);

    const jewel::Result<FontFamily> missing = FontFamily::fromFile("does-not-exist.ttf");
    REQUIRE_FALSE(missing.hasValue());
    CHECK(missing.error().code == jewel::ErrorCode::IoError);

    const std::filesystem::path scratch =
        std::filesystem::temp_directory_path() / "jewel_not_a_font.ttf";
    {
        std::ofstream file(scratch, std::ios::binary | std::ios::trunc);
        file << "this is definitely not a font file";
    }
    const jewel::Result<FontFamily> invalid = FontFamily::fromFile(scratch.string());
    std::error_code ignored;
    std::filesystem::remove(scratch, ignored);
    REQUIRE_FALSE(invalid.hasValue());
    CHECK(invalid.error().code == jewel::ErrorCode::ParseError);
}

TEST_CASE("Generic families resolve to platform defaults", "[font]") {
    const FontFamily sans = FontFamily::generic(GenericFamily::SansSerif);
    CHECK(sans.isValid());
    CHECK(sans.source() == FontFamily::Source::Generic);
    CHECK_FALSE(sans.name().empty());
    CHECK(sans.key() == "generic:1");

    // 即使平台把两类映射到同一字体族，不同类别仍有不同身份。
    CHECK(sans.key() != FontFamily::generic(GenericFamily::SystemUI).key());

    const FontFamily ui = FontFamily::systemUI();
    CHECK(ui.isValid());
    CHECK_FALSE(ui.name().empty());
}

TEST_CASE("Font values are immutable and hash by content", "[font]") {
    const Font base = Font::fromFamily(FontFamily::generic(GenericFamily::SansSerif), 14.0f);
    REQUIRE(base.isValid());
    CHECK(base.size() == Catch::Approx(14.0f));

    const Font larger = base.withSize(20.0f);
    CHECK(larger.size() == Catch::Approx(20.0f));
    CHECK(base.size() == Catch::Approx(14.0f));

    const Font bold = base.withWeight(FontWeight::Bold);
    CHECK(bold.weight() == FontWeight::Bold);
    CHECK(base.weight() == FontWeight::Regular);
    CHECK(bold.key() != base.key());

    // 内容相等即身份相等，以字体为键的缓存因此行为正确。
    const Font same = Font::fromFamily(FontFamily::generic(GenericFamily::SansSerif), 14.0f);
    CHECK(same == base);
    CHECK(same.hash() == base.hash());

    const Font feature = base.withFeatures(
        std::vector<jewel::FontFeature>{{jewel::makeFontTag('l', 'i', 'g', 'a'), 0}});
    CHECK(feature.features().size() == 1);
    CHECK(feature != base);
    CHECK(base.features().empty());

    // 默认标志只允许合成，并不实际执行合成。
    CHECK(base.syntheticBold());
    CHECK(base.syntheticOblique());
    CHECK_FALSE(base.withSyntheticBold(false).syntheticBold());
}

TEST_CASE("A font needs a family and a positive size", "[font]") {
    CHECK_FALSE(Font{}.isValid());
    CHECK_FALSE(Font::fromFamilies(FontFamilyList{}, 12.0f).isValid());
    CHECK_FALSE(Font::fromFamily(FontFamily::generic(GenericFamily::Serif), 0.0f).isValid());

    const Font font = Font::fromFamily(FontFamily::generic(GenericFamily::Serif), 12.0f);
    REQUIRE(font.isValid());
    CHECK_FALSE(font.withSize(-1.0f).isValid());
    // 对无效字体的修改仍保持无效，而不会产生半成品的值。
    CHECK_FALSE(Font{}.withSize(12.0f).isValid());
}

TEST_CASE("The family chain keeps its order", "[font]") {
    const FontFamily first = FontFamily::generic(GenericFamily::SansSerif);
    const FontFamily second = FontFamily::generic(GenericFamily::Serif);
    const FontFamily third = FontFamily::generic(GenericFamily::Monospace);

    const Font font = Font::fromFamilies(FontFamilyList{first, second}, 12.0f);
    REQUIRE(font.isValid());
    REQUIRE(font.families().size() == 2);
    CHECK(font.primaryFamily() == first);
    CHECK(font.families().at(1) == second);

    const Font withAppended = font.withFallback(third);
    REQUIRE(withAppended.families().size() == 3);
    CHECK(withAppended.families().at(2) == third);

    // 替换主字体族时，显式回退仍排在它之后。
    const Font replaced = font.withPrimaryFamily(third);
    REQUIRE(replaced.families().size() == 2);
    CHECK(replaced.primaryFamily() == third);
    CHECK(replaced.families().at(1) == second);

    const Font replacedChain = font.withFallbacks(FontFamilyList{third});
    REQUIRE(replacedChain.families().size() == 2);
    CHECK(replacedChain.primaryFamily() == first);
    CHECK(replacedChain.families().at(1) == third);
}

TEST_CASE("Font loading is cached and thread safe", "[font]") {
    const std::string path = systemFontPath(L"segoeui.ttf");
    if (path.empty()) {
        SKIP("this machine has no segoeui.ttf");
    }

    const jewel::Result<FontFamily> first = FontManager::instance().loadFromFile(path);
    REQUIRE(first.hasValue());
    const jewel::Result<FontFamily> second = FontManager::instance().loadFromFile(path);
    REQUIRE(second.hasValue());
    // 同一文件、同一字面：缓存返回同一个身份，而不是第二份副本。
    CHECK(first.value() == second.value());

    const Font font = Font::fromFamily(first.value(), 16.0f);
    auto& engine = jewel::detail::TextEngine::instance();
    const jewel::detail::ResolvedFace one = engine.matchFace(first.value(), font);
    const jewel::detail::ResolvedFace two = engine.matchFace(second.value(), font);
    REQUIRE(one.face != nullptr);
    CHECK(one.face == two.face);

    // 并发加载同一文件也必须共享这同一个字面。
    std::vector<std::shared_ptr<jewel::detail::FontFace>> faces(8);
    std::vector<std::thread> workers;
    workers.reserve(faces.size());
    for (std::size_t i = 0; i < faces.size(); ++i) {
        workers.emplace_back([&faces, &path, i] {
            const jewel::Result<FontFamily> family = FontManager::instance().loadFromFile(path);
            if (family.hasValue()) {
                faces[i] =
                    jewel::detail::TextEngine::instance().matchFace(family.value(), Font{}).face;
            }
        });
    }
    for (std::thread& worker : workers) {
        worker.join();
    }
    for (const auto& face : faces) {
        CHECK(face == one.face);
    }
}

TEST_CASE("Installed font views and explicit copies outlive the font cache independently", "[font]") {
    if (!hasInstalledFamily("Segoe UI")) {
        SKIP("this machine has no Segoe UI");
    }
    const auto family = FontFamily::fromName("Segoe UI");
    REQUIRE(family);
    const auto& descriptors = jewel::detail::FontAccess::get(*family).faces;
    REQUIRE_FALSE(descriptors.empty());
    const auto& descriptor = descriptors.front();
    auto& engine = jewel::detail::TextEngine::instance();
    const auto installed = engine.faceFor(descriptor, family->source());
    REQUIRE(installed);
    const auto file = FontFamily::fromFile(descriptor.path, descriptor.faceIndex);
    REQUIRE(file);
    const auto copy = engine.matchFace(*file, Font{}).face;
    REQUIRE(copy);
    CHECK(copy != *installed);
    FontManager::instance().clearCache();
    const auto glyph = jewel::detail::glyphIndexFor(*installed, U'A');
    REQUIRE(glyph != 0);
    CHECK(jewel::detail::glyphIndexFor(copy, U'A') == glyph);
    const auto reopened = engine.faceFor(descriptor, family->source());
    REQUIRE(reopened);
    CHECK(*reopened != *installed);
    CHECK(jewel::detail::glyphIndexFor(*reopened, U'A') == glyph);
}

TEST_CASE("Mixed Latin, CJK and emoji itemize through the real chain", "[font]") {
    const Font font = Font::systemDefault(16.0f);
    REQUIRE(font.isValid());
    if (FontManager::instance().defaultFallback("Hani").empty()) {
        SKIP("this machine has no CJK font");
    }

    jewel::detail::TextEngine& engine = jewel::detail::TextEngine::instance();
    jewel::detail::ItemizeOptions options;
    options.policy = engine.policy();
    options.globalFallback = engine.globalFallback();
    options.scriptFallback = [](std::string_view script) {
        return jewel::detail::TextEngine::instance().defaultFallback(script);
    };

    const std::string text = std::string("Hi") + "\xE4\xB8\xAD" + "\xF0\x9F\x98\x80";
    const jewel::detail::ItemizeResult result =
        jewel::detail::itemizeText(text, font, engine, options);

    // 每个书写系统一段且没有缺字：CJK 回退链与 emoji 链在 Windows 上都存在。
    REQUIRE(result.runs.size() == 3);
    CHECK(result.runs[0].script == "Latn");
    CHECK(result.runs[1].script == "Hani");
    CHECK(result.runs[2].script == "Zsye");
    CHECK_FALSE(result.hasTofu());
    CHECK(result.runs[0].family == font.primaryFamily());
    CHECK(result.runs[1].family != font.primaryFamily());
    CHECK(result.runs[2].family != font.primaryFamily());
    CHECK(result.runs[0].begin == 0);
    CHECK(result.runs[2].end == text.size());
}

TEST_CASE("Missing glyphs are reported with their script", "[font]") {
    const FontFamily family = FontFamily::systemUI();
    const Font font = Font::fromFamily(family, 16.0f);
    REQUIRE(font.isValid());

    // UI 链覆盖拉丁文本，CJK 与 emoji 亦然：这些端到端检查用来证明
    // 平台链确实能解析出字面。
    CHECK(FontManager::instance().missingGlyphs(font, "Hello, world!").empty());
    CHECK(FontManager::instance().missingGlyphs(font, "\xE4\xB8\xAD\xE6\x96\x87").empty());
    CHECK(FontManager::instance().missingGlyphs(font, "\xF0\x9F\x98\x80").empty());

    // 第 16 平面的私用区没有任何已装字体映射，是稳定获得缺字码点的方式。
    const char* const uncovered = "\xF4\x8F\xBF\xBD"; // U+10FFFD
    const std::vector<FontManager::MissingGlyph> missing =
        FontManager::instance().missingGlyphs(font, uncovered);
    REQUIRE(missing.size() == 1);
    CHECK(missing.front().codepoint == 0x10FFFD);
    CHECK(missing.front().script == "Zyyy");

    CHECK(FontManager::instance().missingGlyphs(Font{}, uncovered).empty());
}

TEST_CASE("Fallback chains can be replaced per script", "[font]") {
    FontManager& manager = FontManager::instance();
    const jewel::FontFallbackPolicy original = manager.fallbackPolicy();

    const FontFamilyList chain = FontFamilyList{FontFamily::generic(GenericFamily::Monospace)};
    manager.setFallbackChain("Hani", chain);
    const FontFamilyList read = manager.defaultFallback("hani");
    REQUIRE(read.size() == 1);
    CHECK(read.primary() == chain.primary());

    jewel::FontFallbackPolicy policy = original;
    policy.allowSyntheticBold = false;
    manager.setFallbackPolicy(policy);
    CHECK_FALSE(manager.fallbackPolicy().allowSyntheticBold);

    manager.setFallbackPolicy(original);
}
