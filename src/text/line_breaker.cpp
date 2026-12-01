#include "text/line_breaker.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace jewel::detail {

namespace {

struct Range {
    char32_t first;
    char32_t last;

    constexpr bool contains(char32_t value) const noexcept {
        return value >= first && value <= last;
    }
};

template <std::size_t N>
constexpr bool inAny(const Range (&ranges)[N], char32_t value) noexcept {
    for (const Range& range : ranges) {
        if (range.contains(value)) {
            return true;
        }
    }
    return false;
}

/// Marks that never start a line: combining marks, variation selectors, the zero
/// width joiner and emoji modifiers. The shaper usually keeps them in the previous
/// cluster; the table is what covers the cases where it does not.
constexpr Range kCombiningMarks[] = {
    {0x0300, 0x036F}, {0x0483, 0x0489},   {0x0591, 0x05BD}, {0x0610, 0x061A}, {0x064B, 0x065F},
    {0x0670, 0x0670}, {0x06D6, 0x06DC},   {0x06EA, 0x06ED}, {0x0711, 0x0711}, {0x0730, 0x074A},
    {0x07A6, 0x07B0}, {0x08D3, 0x08FF},   {0x0900, 0x0903}, {0x093A, 0x094F}, {0x0951, 0x0957},
    {0x0962, 0x0963}, {0x0981, 0x0983},   {0x09BC, 0x09CD}, {0x0A01, 0x0A03}, {0x0A3C, 0x0A4D},
    {0x0B01, 0x0B03}, {0x0B3C, 0x0B4D},   {0x0C00, 0x0C04}, {0x0C81, 0x0CCD}, {0x0D00, 0x0D4D},
    {0x0E31, 0x0E31}, {0x0E34, 0x0E3A},   {0x0E47, 0x0E4E}, {0x0EB1, 0x0EB1}, {0x0EB4, 0x0EBC},
    {0x0EC8, 0x0ECD}, {0x0F18, 0x0F19},   {0x0F35, 0x0F35}, {0x0F37, 0x0F37}, {0x0F39, 0x0F39},
    {0x0F71, 0x0F84}, {0x0F86, 0x0F87},   {0x0F8D, 0x0FBC}, {0x1AB0, 0x1AFF}, {0x1DC0, 0x1DFF},
    {0x200D, 0x200D}, {0x20D0, 0x20F0},   {0x302A, 0x302F}, {0x3099, 0x309A}, {0xFE00, 0xFE0F},
    {0xFE20, 0xFE2F}, {0x1F3FB, 0x1F3FF},
};

/// No break after these: an opening bracket or quote stays with its content.
constexpr Range kOpeningPunctuation[] = {
    {0x0028, 0x0028},
    {0x005B, 0x005B},
    {0x007B, 0x007B},
    {0x00AB, 0x00AB},
    {0x2018, 0x2018},
    {0x201C, 0x201C},
    {0x2039, 0x2039},
    {0x3008, 0x3008},
    {0x300A, 0x300A},
    {0x300C, 0x300C},
    {0x300E, 0x300E},
    {0x3010, 0x3010},
    {0x3014, 0x3014},
    {0x3016, 0x3016},
    {0xFF08, 0xFF08},
    {0xFF3B, 0xFF3B},
    {0xFF5B, 0xFF5B},
    {0xFF5F, 0xFF5F},
};

/// No break before these: a closing bracket, quote or punctuation mark stays with
/// the text it ends.
constexpr Range kClosingPunctuation[] = {
    {0x0021, 0x0021}, {0x0025, 0x0025}, {0x0029, 0x0029}, {0x002C, 0x002C}, {0x002E, 0x002E},
    {0x003A, 0x003B}, {0x003F, 0x003F}, {0x005D, 0x005D}, {0x007D, 0x007D}, {0x00BB, 0x00BB},
    {0x2019, 0x2019}, {0x201D, 0x201D}, {0x203A, 0x203A}, {0x2026, 0x2026}, {0x3001, 0x3002},
    {0x3009, 0x3009}, {0x300B, 0x300B}, {0x300D, 0x300D}, {0x300F, 0x300F}, {0x3011, 0x3011},
    {0x3015, 0x3015}, {0x3017, 0x3017}, {0x30FB, 0x30FB}, {0xFF01, 0xFF01}, {0xFF09, 0xFF09},
    {0xFF0C, 0xFF0C}, {0xFF0E, 0xFF0E}, {0xFF1A, 0xFF1B}, {0xFF1F, 0xFF1F}, {0xFF3D, 0xFF3D},
    {0xFF5D, 0xFF5D}, {0xFF60, 0xFF60}, {0xFF64, 0xFF64},
};

/// Break after these, which is what lets "well-known" wrap.
constexpr Range kBreakAfterHyphen[] = {
    {0x002D, 0x002D},
    {0x00AD, 0x00AD},
    {0x2010, 0x2010},
    {0x2012, 0x2014},
};

/// Ideographs, kana, hangul and fullwidth forms: a line may break between any two
/// of them, which is how CJK wraps without spaces.
constexpr Range kWideCharacters[] = {
    {0x1100, 0x115F},
    {0x2E80, 0x303E},
    {0x3041, 0x33FF},
    {0x3400, 0x4DBF},
    {0x4E00, 0x9FFF},
    {0xA000, 0xA4CF},
    {0xA960, 0xA97F},
    {0xAC00, 0xD7A3},
    {0xF900, 0xFAFF},
    {0xFE10, 0xFE19},
    {0xFE30, 0xFE6F},
    {0xFF00, 0xFF60},
    {0xFFE0, 0xFFE6},
    {0x1F300, 0x1F64F},
    {0x1F900, 0x1F9FF},
    {0x20000, 0x2FFFD},
    {0x30000, 0x3FFFD},
};

/// True when the wrapping mode allows a break at this pair of codepoints.
bool allowsBreak(char32_t before, char32_t after, TextWrapping wrapping) noexcept {
    if (wrapping == TextWrapping::WrapWholeWords) {
        return isBreakableSpace(before) || inAny(kBreakAfterHyphen, before);
    }
    return isBreakOpportunity(before, after);
}

/// Advance of [first, last) minus the spaces at its end.
float advanceOf(std::span<const BreakCluster> clusters,
                std::size_t first,
                std::size_t last) noexcept {
    float advance = 0.0f;
    for (std::size_t index = first; index < last; ++index) {
        advance += clusters[index].advance;
    }
    while (last > first && clusters[last - 1].isSpace) {
        advance -= clusters[last - 1].advance;
        --last;
    }
    return std::max(advance, 0.0f);
}

} // namespace

bool isBreakableSpace(char32_t codepoint) noexcept {
    if (codepoint == U'\t' || codepoint == U' ' || codepoint == 0x3000 || codepoint == 0x205F) {
        return true;
    }
    // U+2000..U+200A are the en/em and thin spaces; U+2007 is a non-breaking figure
    // space and U+202F a non-breaking narrow space, so both are excluded.
    return codepoint >= 0x2000 && codepoint <= 0x200A && codepoint != 0x2007;
}

bool isLineTerminator(char32_t codepoint) noexcept {
    return codepoint == U'\n' || codepoint == U'\r' || codepoint == 0x0085 || codepoint == 0x2028 ||
           codepoint == 0x2029;
}

bool isBreakOpportunity(char32_t before, char32_t after) noexcept {
    if (inAny(kCombiningMarks, after)) {
        return false;
    }
    if (inAny(kOpeningPunctuation, before) || inAny(kClosingPunctuation, after)) {
        return false;
    }
    if (isBreakableSpace(before)) {
        return true;
    }
    if (inAny(kBreakAfterHyphen, before)) {
        return true;
    }
    return inAny(kWideCharacters, before) || inAny(kWideCharacters, after);
}

std::vector<BreakLine>
breakLines(std::span<const BreakCluster> clusters, float maxWidth, TextWrapping wrapping) {
    std::vector<BreakLine> lines;
    if (clusters.empty()) {
        return lines;
    }

    const bool wrap = wrapping != TextWrapping::NoWrap && maxWidth > 0.0f;
    constexpr std::size_t kNone = static_cast<std::size_t>(-1);

    std::size_t start = 0;
    std::size_t lastOpportunity = kNone;
    float width = 0.0f;
    std::size_t index = 0;
    while (index < clusters.size()) {
        const BreakCluster& cluster = clusters[index];
        if (cluster.isMandatoryBreak) {
            lines.push_back(BreakLine{static_cast<std::uint32_t>(start),
                                      static_cast<std::uint32_t>(index),
                                      advanceOf(clusters, start, index)});
            start = index + 1;
            index = start;
            lastOpportunity = kNone;
            width = 0.0f;
            continue;
        }

        if (wrap && index > start && width + cluster.advance > maxWidth) {
            std::size_t breakAt = kNone;
            if (lastOpportunity != kNone && lastOpportunity > start) {
                breakAt = lastOpportunity;
            } else if (wrapping == TextWrapping::Wrap && index > start) {
                // A single word that does not fit: break between characters.
                breakAt = index;
            }
            if (breakAt != kNone) {
                lines.push_back(BreakLine{static_cast<std::uint32_t>(start),
                                          static_cast<std::uint32_t>(breakAt),
                                          advanceOf(clusters, start, breakAt)});
                start = breakAt;
                index = start;
                lastOpportunity = kNone;
                width = 0.0f;
                continue;
            }
            // No opportunity and word wrapping: let the word overflow this line.
        }

        width += cluster.advance;
        ++index;
        if (index < clusters.size() && allowsBreak(clusters[index - 1].lastCodepoint,
                                                   clusters[index].firstCodepoint,
                                                   wrapping)) {
            lastOpportunity = index;
        }
    }

    if (start < clusters.size()) {
        lines.push_back(BreakLine{static_cast<std::uint32_t>(start),
                                  static_cast<std::uint32_t>(clusters.size()),
                                  advanceOf(clusters, start, clusters.size())});
    }
    return lines;
}

float advanceWithoutTrailingSpaces(std::span<const BreakCluster> clusters) noexcept {
    return advanceOf(clusters, 0, clusters.size());
}

} // namespace jewel::detail
