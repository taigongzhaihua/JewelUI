#include "text/text_metrics.hpp"

#include <algorithm>

#include "text/font_face.hpp"

namespace jewel::detail {

namespace {

/// Conservative stand-in when no face reports metrics: 0.8 em above the baseline
/// and 0.2 em below, which is what most UI faces land on.
constexpr float kFallbackAscent = 0.8f;
constexpr float kFallbackDescent = 0.2f;

} // namespace

LineMetrics lineMetrics(const std::vector<std::shared_ptr<FontFace>>& faces,
                        const TextStyle& style,
                        float dpiScale) noexcept {
    LineMetrics metrics;
    const float fontSize = style.font.size();
    const float scale = dpiScale > 0.0f ? dpiScale : 1.0f;
    const float pixelSize = fontSize * scale;

    float natural = 0.0f;
    for (const std::shared_ptr<FontFace>& face : faces) {
        if (face == nullptr) {
            continue;
        }
        const FontFace::VerticalMetrics faceMetrics = face->verticalMetrics(pixelSize);
        const float ascent = faceMetrics.ascender / scale;
        const float descent = faceMetrics.descender / scale;
        const float gap = faceMetrics.lineGap / scale;
        metrics.ascent = std::max(metrics.ascent, ascent);
        metrics.descent = std::max(metrics.descent, descent);
        natural = std::max(natural, ascent + descent + gap);
    }
    if (metrics.ascent <= 0.0f && metrics.descent <= 0.0f) {
        metrics.ascent = fontSize * kFallbackAscent;
        metrics.descent = fontSize * kFallbackDescent;
        natural = fontSize * (kFallbackAscent + kFallbackDescent);
    }

    float lineHeight = std::max(natural, style.lineHeight * fontSize);
    if (style.fixedLineHeight > 0.0f) {
        lineHeight = style.fixedLineHeight;
    }
    // A line box is never shorter than the ink it carries, whatever the style asks
    // for; otherwise decorations and carets would sit on top of the glyphs.
    lineHeight = std::max(lineHeight, metrics.ascent + metrics.descent);

    metrics.lineHeight = lineHeight;
    metrics.baseline = (lineHeight - (metrics.ascent + metrics.descent)) * 0.5f + metrics.ascent;
    return metrics;
}

DecorationRule decorationRule(const TextDecoration& decoration,
                              const FontFace& face,
                              float pixelSize,
                              float dpiScale,
                              float lineTop,
                              float baseline) noexcept {
    const float scale = dpiScale > 0.0f ? dpiScale : 1.0f;
    const FontFace::DecorationMetrics fontMetrics = face.decorationMetrics(pixelSize);
    const float underlinePosition = fontMetrics.underlinePosition > 0.0f
                                        ? fontMetrics.underlinePosition / scale
                                        : pixelSize / scale * 0.1f;
    const float fontThickness = fontMetrics.underlineThickness > 0.0f
                                    ? fontMetrics.underlineThickness / scale
                                    : pixelSize / scale * 0.05f;
    const float xHeight =
        fontMetrics.xHeight > 0.0f ? fontMetrics.xHeight / scale : pixelSize / scale * 0.5f;

    DecorationRule rule;
    rule.thickness =
        std::max(decoration.thickness > 0.0f ? decoration.thickness : fontThickness, 1.0f / scale);
    switch (decoration.line) {
    case TextDecorationLine::Underline:
        rule.y = baseline + (decoration.offset > 0.0f ? decoration.offset : underlinePosition);
        break;
    case TextDecorationLine::Strikethrough:
        // The default sits on the middle of the x height, so the bar is centred by
        // moving half a thickness up from there.
        rule.y = baseline - (decoration.offset > 0.0f ? decoration.offset : xHeight * 0.5f) -
                 rule.thickness * 0.5f;
        break;
    case TextDecorationLine::Overline:
        rule.y = lineTop + (decoration.offset > 0.0f ? decoration.offset : 0.0f);
        break;
    }
    return rule;
}

} // namespace jewel::detail
