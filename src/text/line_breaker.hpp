#pragma once

// Line breaking: pure functions over shaped clusters, so the rules can be tested
// without fonts (see tests/unit/text/layout_tests.cpp).

#include <jewel/text/text_style.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace jewel::detail {

/// One shaped cluster as the breaker sees it. Byte offsets are half open.
struct BreakCluster {
    std::uint32_t beginByte = 0;
    std::uint32_t endByte = 0;
    /// Advance in DIP, including letter and word spacing.
    float advance = 0.0f;
    char32_t firstCodepoint = 0;
    char32_t lastCodepoint = 0;
    /// Whitespace that hangs at the end of a soft wrapped line.
    bool isSpace = false;
    /// Line terminator (Lf, Cr, CrLf, U+2028, U+2029).
    bool isMandatoryBreak = false;
};

/// One line: a half open cluster range.
struct BreakLine {
    std::uint32_t firstCluster = 0;
    std::uint32_t lastCluster = 0;
    /// Advance without the trailing spaces that hang over the break.
    float advance = 0.0f;
};

/// True when UAX #14 allows a line break between `before` and `after`, ignoring the
/// wrapping mode. Mandatory breaks are reported by the clusters, not here.
bool isBreakOpportunity(char32_t before, char32_t after) noexcept;

/// True for the whitespace that may be dropped at a soft break: space, tab, the
/// em/en spaces and the ideographic space. Non-breaking spaces answer false.
bool isBreakableSpace(char32_t codepoint) noexcept;

/// True for line terminators: Lf, Cr, U+2028 and U+2029.
bool isLineTerminator(char32_t codepoint) noexcept;

/// Greedy line filling. `maxWidth <= 0` keeps one line per mandatory break.
///
/// `Wrap` breaks at the last opportunity of the line and falls back to a character
/// break when a single word does not fit; `WrapWholeWords` only breaks at
/// opportunities, letting a long word overflow.
std::vector<BreakLine>
breakLines(std::span<const BreakCluster> clusters, float maxWidth, TextWrapping wrapping);

/// Advance of a cluster range without its trailing spaces.
float advanceWithoutTrailingSpaces(std::span<const BreakCluster> clusters) noexcept;

} // namespace jewel::detail
