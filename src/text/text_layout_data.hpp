#pragma once

// Internal payload of TextLayout. The public header only forward declares it, so
// the geometry the painter needs never reaches a public header's type list.

#include <jewel/text/text_layout.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace jewel::detail {

class FontFace;

/// One positioned glyph. `dx` is the offset inside its cluster and `dy` the offset
/// from the baseline, both in DIP; the painter adds the cluster position, so the
/// layout does not have to be repositioned when the block moves.
struct LayoutGlyph {
    std::shared_ptr<FontFace> face;
    std::uint32_t glyphId = 0;
    /// Index into LayoutData::clusters.
    std::uint32_t clusterIndex = 0;
    float dx = 0.0f;
    float dy = 0.0f;
};

/// One shaped cluster: a glyph, a ligature or a grapheme the shaper kept together.
/// Cluster boundaries are the only caret positions, which is what keeps hit testing
/// consistent with painting.
struct LayoutCluster {
    std::uint32_t beginByte = 0;
    std::uint32_t endByte = 0;
    float x = 0.0f;
    float advance = 0.0f;
    /// Baseline of the line this cluster sits on, from the top of the block.
    float baseline = 0.0f;
    std::uint32_t firstGlyph = 0;
    std::uint32_t glyphCount = 0;
    bool isSpace = false;
};

/// Cluster range of one line; parallel to LayoutData::lines.
struct LayoutLineRange {
    std::uint32_t firstCluster = 0;
    std::uint32_t clusterCount = 0;
};

struct LayoutData {
    std::string text;
    TextStyle style;
    float maxWidth = 0.0f;
    float dpiScale = 1.0f;
    TextMetrics metrics;
    std::size_t keyHash = 0;

    std::vector<LayoutGlyph> glyphs;
    std::vector<LayoutCluster> clusters;
    std::vector<TextLine> lines;
    std::vector<LayoutLineRange> lineRanges;
    std::vector<TextDecorationRect> decorations;
};

/// Internal access to the payload of TextLayout; declared as a friend there.
class TextLayoutAccess {
public:
    static const LayoutData* get(const TextLayout& layout) noexcept { return layout.data_.get(); }

    static TextLayout adopt(std::shared_ptr<const LayoutData> data, Brush foreground) {
        TextLayout layout;
        layout.data_ = std::move(data);
        layout.foreground_ = std::move(foreground);
        return layout;
    }
};

} // namespace jewel::detail
