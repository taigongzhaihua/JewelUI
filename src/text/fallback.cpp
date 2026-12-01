// Script segmentation and coverage based font fallback.
//
// The algorithm is deliberately file-format agnostic: it only asks a FontResolver
// whether a family covers a codepoint and which style it would use, so the same
// code path is exercised by unit tests with synthetic coverage tables and by the
// real engine in TextEngine.

#include "text/fallback.hpp"

#include <jewel/core/log.hpp>

#include <algorithm>
#include <unordered_map>
#include <utility>

namespace jewel::detail {

namespace {

struct ScriptRange {
    char32_t first;
    char32_t last;
    const char* tag;
};

// Coverage of the scripts a desktop UI meets in practice. Everything unknown is
// common ("Zyyy"), which merges into the surrounding run instead of splitting it.
constexpr ScriptRange kScriptRanges[] = {
    // Inherited: combining marks attach to whatever came before them.
    {0x0300, 0x036F, "Zinh"},
    {0x0483, 0x0489, "Zinh"},
    {0x1AB0, 0x1AFF, "Zinh"},
    {0x1DC0, 0x1DFF, "Zinh"},
    {0x20D0, 0x20FF, "Zinh"},
    {0xFE20, 0xFE2F, "Zinh"},
    {0xFE00, 0xFE0F, "Zinh"},

    // Latin, Greek, Cyrillic and friends.
    {0x0041, 0x005A, "Latn"},
    {0x0061, 0x007A, "Latn"},
    {0x00C0, 0x02AF, "Latn"},
    {0x1D00, 0x1D7F, "Latn"},
    {0x1E00, 0x1EFF, "Latn"},
    {0x2C60, 0x2C7F, "Latn"},
    {0xA720, 0xA7FF, "Latn"},
    {0xFB00, 0xFB06, "Latn"},
    {0x0370, 0x03FF, "Grek"},
    {0x1F00, 0x1FFF, "Grek"},
    {0x0400, 0x052F, "Cyrl"},
    {0x2DE0, 0x2DFF, "Cyrl"},
    {0xA640, 0xA69F, "Cyrl"},
    {0x0530, 0x058F, "Armn"},
    {0x0590, 0x05FF, "Hebr"},
    {0x0600, 0x06FF, "Arab"},
    {0x0750, 0x077F, "Arab"},
    {0x08A0, 0x08FF, "Arab"},
    {0xFB50, 0xFDFF, "Arab"},
    {0xFE70, 0xFEFF, "Arab"},
    {0x0700, 0x074F, "Syrc"},
    {0x0780, 0x07BF, "Thaa"},
    {0x0E00, 0x0E7F, "Thai"},
    {0x0E80, 0x0EFF, "Laoo"},
    {0x0F00, 0x0FFF, "Tibt"},
    {0x1000, 0x109F, "Mymr"},
    {0x10A0, 0x10FF, "Geor"},
    {0x1200, 0x139F, "Ethi"},
    {0x13A0, 0x13FF, "Cher"},
    {0x1400, 0x167F, "Cans"},
    {0x1780, 0x17FF, "Khmr"},
    {0x1800, 0x18AF, "Mong"},

    // Indic.
    {0x0900, 0x097F, "Deva"},
    {0x0980, 0x09FF, "Beng"},
    {0x0A00, 0x0A7F, "Guru"},
    {0x0A80, 0x0AFF, "Gujr"},
    {0x0B00, 0x0B7F, "Orya"},
    {0x0B80, 0x0BFF, "Taml"},
    {0x0C00, 0x0C7F, "Telu"},
    {0x0C80, 0x0CFF, "Knda"},
    {0x0D00, 0x0D7F, "Mlym"},
    {0x0D80, 0x0DFF, "Sinh"},

    // CJK: radicals and ideographs, kana, hangul.
    {0x2E80, 0x2EFF, "Hani"},
    {0x3400, 0x4DBF, "Hani"},
    {0x4E00, 0x9FFF, "Hani"},
    {0xF900, 0xFAFF, "Hani"},
    {0x20000, 0x2FA1F, "Hani"},
    {0x3040, 0x309F, "Hira"},
    {0x30A0, 0x30FF, "Kana"},
    {0x31F0, 0x31FF, "Kana"},
    {0x1100, 0x11FF, "Hang"},
    {0x3130, 0x318F, "Hang"},
    {0xAC00, 0xD7AF, "Hang"},

    // Emoji presentation. "Zsye" is the private tag the fallback chains key on;
    // it covers pictographs, dingbats, symbols and the regional indicators.
    {0x1F000, 0x1FAFF, "Zsye"},
    {0x2600, 0x27BF, "Zsye"},
    {0x2B00, 0x2BFF, "Zsye"},
    {0x1F1E6, 0x1F1FF, "Zsye"},
};

constexpr std::string_view kCommonScript = "Zyyy";
constexpr std::string_view kInheritedScript = "Zinh";
constexpr std::string_view kEmojiScript = "Zsye";

/// Common codepoints adopt the script around them so a space or a full stop does
/// not split a word into two runs.
std::string effectiveScript(std::string_view tag, std::string& previous) {
    if (tag == kInheritedScript) {
        return previous.empty() ? std::string(kCommonScript) : previous;
    }
    if (tag == kCommonScript && !previous.empty()) {
        return previous;
    }
    return std::string(tag);
}

std::vector<FontFamily> buildChain(std::string_view script,
                                   const FontFamilyList& families,
                                   const ItemizeOptions& options,
                                   FontResolver& resolver,
                                   const Font& font) {
    std::vector<FontFamily> chain;
    const auto append = [&chain](const FontFamilyList& list) {
        for (const FontFamily& family : list.families()) {
            if (!family.isValid()) {
                continue;
            }
            if (std::find(chain.begin(), chain.end(), family) == chain.end()) {
                chain.push_back(family);
            }
        }
    };

    append(families);
    append(options.globalFallback);
    if (options.scriptFallback) {
        append(options.scriptFallback(script));
    }
    append(options.policy.lastResort);

    // Color faces first for emoji presentation: a monochrome symbol font earlier
    // in the chain must not shadow the color one.
    if (script == kEmojiScript && options.policy.preferColorEmoji) {
        std::stable_partition(chain.begin(), chain.end(), [&](const FontFamily& family) {
            return resolver.providesColorEmoji(family, font);
        });
    }
    return chain;
}

void recordMissing(ItemizeResult& result,
                   const DecodedCodepoint& codepoint,
                   const std::string& script) {
    const auto duplicate = std::find_if(
        result.missing.begin(), result.missing.end(), [&](const MissingCodepoint& entry) {
            return entry.codepoint == codepoint.value && entry.script == script;
        });
    if (duplicate == result.missing.end()) {
        result.missing.push_back(MissingCodepoint{codepoint.begin, codepoint.value, script});
    }
}

} // namespace

std::vector<DecodedCodepoint> decodeUtf8(std::string_view utf8) {
    std::vector<DecodedCodepoint> codepoints;
    codepoints.reserve(utf8.size());

    std::size_t i = 0;
    while (i < utf8.size()) {
        const auto lead = static_cast<unsigned char>(utf8[i]);
        std::size_t length = 0;
        char32_t value = 0;
        char32_t minimum = 0;
        if (lead < 0x80) {
            length = 1;
            value = lead;
        } else if ((lead & 0xE0) == 0xC0) {
            length = 2;
            value = lead & 0x1Fu;
            minimum = 0x80;
        } else if ((lead & 0xF0) == 0xE0) {
            length = 3;
            value = lead & 0x0Fu;
            minimum = 0x800;
        } else if ((lead & 0xF8) == 0xF0) {
            length = 4;
            value = lead & 0x07u;
            minimum = 0x10000;
        }

        bool valid = length != 0 && i + length <= utf8.size();
        for (std::size_t k = 1; valid && k < length; ++k) {
            const auto continuation = static_cast<unsigned char>(utf8[i + k]);
            if ((continuation & 0xC0) != 0x80) {
                valid = false;
                break;
            }
            value = (value << 6) | (continuation & 0x3Fu);
        }

        if (valid) {
            // Reject overlong forms, surrogates and out of range values.
            valid = value >= minimum && value <= 0x10FFFF && !(value >= 0xD800 && value <= 0xDFFF);
        }

        if (valid) {
            codepoints.push_back(DecodedCodepoint{value, i, i + length, true});
            i += length;
        } else {
            // One replacement character per bad byte keeps the offsets aligned
            // with the input even for badly truncated sequences.
            codepoints.push_back(DecodedCodepoint{0xFFFD, i, i + 1, false});
            ++i;
        }
    }
    return codepoints;
}

std::string_view scriptOf(char32_t codepoint) noexcept {
    for (const ScriptRange& range : kScriptRanges) {
        if (codepoint >= range.first && codepoint <= range.last) {
            return range.tag;
        }
    }
    return kCommonScript;
}

Synthesis decideSynthesis(const FaceStyleInfo& style,
                          const Font& font,
                          const FontFallbackPolicy& policy) noexcept {
    Synthesis synthesis;
    const bool wantsBold = font.weight() >= FontWeight::SemiBold;
    synthesis.bold = font.syntheticBold() && policy.allowSyntheticBold && wantsBold &&
                     style.weight < static_cast<std::uint16_t>(FontWeight::SemiBold);
    const bool wantsSlant = font.style() != FontStyle::Normal;
    synthesis.oblique = font.syntheticOblique() && policy.allowSyntheticOblique && wantsSlant &&
                        !style.italic && !style.oblique;
    return synthesis;
}

bool ItemizeResult::hasTofu() const noexcept {
    return std::any_of(runs.begin(), runs.end(), [](const TextRun& run) { return run.tofu; });
}

ItemizeResult itemizeText(std::string_view utf8,
                          const Font& font,
                          FontResolver& resolver,
                          const ItemizeOptions& options) {
    ItemizeResult result;
    const std::vector<DecodedCodepoint> codepoints = decodeUtf8(utf8);
    if (codepoints.empty()) {
        return result;
    }

    const FontFamilyList families = font.families();
    const FontFamily preferred = families.primary();
    const bool perRun = options.policy.enabled && options.policy.perRun;

    std::unordered_map<std::string, std::vector<FontFamily>> chains;
    const auto chainFor = [&](std::string_view script) -> const std::vector<FontFamily>& {
        const auto known = chains.find(std::string(script));
        if (known != chains.end()) {
            return known->second;
        }
        // References into an unordered_map stay valid across rehashing, so the
        // returned reference outlives later insertions.
        return chains
            .emplace(std::string(script), buildChain(script, families, options, resolver, font))
            .first->second;
    };

    struct Decision {
        FontFamily family;
        std::string script;
        bool tofu = false;
    };

    std::vector<Decision> decisions;
    decisions.reserve(codepoints.size());

    std::string previousScript;
    for (const DecodedCodepoint& codepoint : codepoints) {
        std::string script = effectiveScript(scriptOf(codepoint.value), previousScript);
        previousScript = script;

        Decision decision;
        decision.script = std::move(script);
        if (!perRun) {
            decision.family = preferred;
            decision.tofu = !preferred.isValid();
        } else {
            for (const FontFamily& candidate : chainFor(decision.script)) {
                if (resolver.covers(candidate, codepoint.value)) {
                    decision.family = candidate;
                    break;
                }
            }
            if (!decision.family.isValid()) {
                decision.tofu = true;
                decision.family = preferred;
                recordMissing(result, codepoint, decision.script);
            }
        }
        decisions.push_back(std::move(decision));
    }

    // Group consecutive codepoints that resolved to the same family and script.
    // With fallback switched off the text stays one run even when it mixes
    // scripts, which is what a diagnostic dump wants.
    for (std::size_t i = 0; i < decisions.size(); ++i) {
        const Decision& decision = decisions[i];
        if (!result.runs.empty()) {
            TextRun& last = result.runs.back();
            const bool sameFamily = last.family == decision.family;
            const bool sameTofu = last.tofu == decision.tofu;
            const bool sameScript = !perRun || last.script == decision.script ||
                                    last.script == kCommonScript ||
                                    decision.script == kCommonScript;
            if (sameFamily && sameTofu && sameScript) {
                // A common-script neighbour is folded in, and the run takes the
                // concrete script so that later chain lookups stay meaningful.
                if (last.script == kCommonScript) {
                    last.script = decision.script;
                }
                last.end = codepoints[i].end;
                continue;
            }
        }
        TextRun run;
        run.begin = codepoints[i].begin;
        run.end = codepoints[i].end;
        run.family = decision.family;
        run.script = decision.script;
        run.tofu = decision.tofu;
        result.runs.push_back(std::move(run));
    }

    for (TextRun& run : result.runs) {
        if (run.tofu || !run.family.isValid()) {
            continue;
        }
        const ResolvedFace match = resolver.matchFace(run.family, font);
        const Synthesis synthesis = decideSynthesis(match.style, font, options.policy);
        run.syntheticBold = synthesis.bold;
        run.syntheticOblique = synthesis.oblique;
    }

    if (result.hasTofu()) {
        log(LogLevel::Debug,
            "font fallback: " + std::to_string(result.missing.size()) +
                " codepoint(s) are not covered by any candidate family");
    }
    return result;
}

} // namespace jewel::detail
