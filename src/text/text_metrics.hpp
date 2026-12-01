#pragma once

// Vertical metrics and decoration placement. Kept apart from the layout so the
// arithmetic can be reasoned about (and tested) on its own.

#include <jewel/text/text_decoration.hpp>
#include <jewel/text/text_style.hpp>

#include <memory>
#include <vector>

namespace jewel::detail {

class FontFace;

/// Uniform vertical metrics of one layout. The tallest face wins, so a CJK
/// fallback with a deep descender does not change the line height of Latin-only
/// lines and every line keeps the same baseline distance.
struct LineMetrics {
    /// DIP above the baseline.
    float ascent = 0.0f;
    /// DIP below the baseline, positive.
    float descent = 0.0f;
    /// Distance between consecutive baselines, DIP.
    float lineHeight = 0.0f;
    /// Line top to baseline, DIP: the ascent plus half the leading.
    float baseline = 0.0f;
};

/// Resolves the metrics of `faces` (every face the layout touches) for `style`.
LineMetrics lineMetrics(const std::vector<std::shared_ptr<FontFace>>& faces,
                        const TextStyle& style,
                        float dpiScale) noexcept;

/// One decoration rule relative to its line, in DIP.
struct DecorationRule {
    /// Top edge of the rule in layout space.
    float y = 0.0f;
    /// Rule height; never thinner than one device pixel.
    float thickness = 0.0f;
};

/// Places `decoration` in a line whose top is `lineTop` and whose baseline is
/// `baseline`. `pixelSize` is the font size in device pixels, used for the font's
/// own `post`/OS/2 metrics.
DecorationRule decorationRule(const TextDecoration& decoration,
                              const FontFace& face,
                              float pixelSize,
                              float dpiScale,
                              float lineTop,
                              float baseline) noexcept;

} // namespace jewel::detail
