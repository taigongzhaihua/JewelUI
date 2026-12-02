#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/text/text_decoration.hpp>
#include <jewel/text/text_style.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace jewel {

namespace detail {
class TextLayoutAccess;
struct LayoutData;
} // namespace detail

/// Size of a laid out block. Everything is DIP; `width` is the box the lines were
/// aligned in, which is `maxWidth` when one was given and the widest line
/// otherwise.
struct TextMetrics {
    float width = 0.0f;
    float height = 0.0f;
    /// First baseline, measured from the top of the block.
    float baseline = 0.0f;
    /// Uniform distance between consecutive baselines.
    float lineHeight = 0.0f;
    /// Distance from a line top to its baseline; `ascent + descent <= lineHeight`.
    float ascent = 0.0f;
    float descent = 0.0f;
};

/// One laid out line. Byte offsets are half open and exclude the line break.
struct TextLine {
    std::size_t beginByte = 0;
    std::size_t endByte = 0;
    /// Line box in layout space; its height is the line height.
    Rect bounds;
    /// Baseline measured from the top of the block.
    float baseline = 0.0f;
    /// Advance of the line without the trailing spaces that hang at a soft break.
    float width = 0.0f;
};

/// Result of mapping a point to a caret position. `byteOffset` is always the start
/// of a glyph cluster, so the caret never lands inside a ligature or a combining
/// sequence.
struct TextHitResult {
    std::size_t byteOffset = 0;
    /// True when the point was in the second half of the cluster, i.e. the caret
    /// belongs after it.
    bool trailing = false;
    /// False when the point was outside the block's vertical extent.
    bool inside = false;
};

/// A decoration rule in layout space. `decoration` indexes
/// `TextStyle::decorations`, which carries the brush and the dash pattern.
struct TextDecorationRect {
    Rect bounds;
    TextDecorationLine line = TextDecorationLine::Underline;
    std::size_t decoration = 0;

    friend bool operator==(const TextDecorationRect&, const TextDecorationRect&) = default;
};

/// Immutable result of shaping, line breaking and positioning a string.
///
/// Layouts are values that share their payload: copying is cheap, and a layout can
/// be read from layout workers while the UI thread keeps using it. `create()`
/// consults the layout cache, so laying out the same text with the same style,
/// width and DPI twice returns the same cached geometry.
///
/// The layout carries geometry only. Painting turns its glyph runs into render
/// items (until S3.4 lands `PaintContext::drawText`), and `decorationRects()`
/// gives the rules a painter has to draw with the decoration's own brush.
class JEWEL_API TextLayout {
public:
    TextLayout() noexcept = default;

    /// Lays out `utf8`. `maxWidth` is the wrapping width in DIP; 0 or less means
    /// "no wrapping width", which disables alignment and justification of
    /// overflowing lines. `dpiScale` converts DIP to device pixels for metrics.
    static TextLayout create(std::string_view utf8,
                             const TextStyle& style,
                             float maxWidth = 0.0f,
                             float dpiScale = 1.0f);

    /// True when nothing was laid out (empty text, invalid font or a shaping
    /// failure).
    bool empty() const noexcept { return data_ == nullptr; }

    /// The text this layout was built from.
    std::string_view text() const noexcept;
    /// The layout-affecting style. Layouts are shared between styles that differ
    /// only in paint-only members, so `TextStyle::foreground` here belongs to
    /// whichever call created the cached payload; `foreground()` is the value that
    /// paint resolves.
    const TextStyle& style() const noexcept;
    /// `TextStyle::foreground` of the call that produced this layout. Kept per
    /// value because it has no effect on geometry, so the payload stays shared.
    /// An empty brush means "inherit the theme foreground".
    const Brush& foreground() const noexcept;
    float dpiScale() const noexcept;
    /// Wrapping width the layout was created with.
    float maxWidth() const noexcept;

    TextMetrics metrics() const noexcept;
    /// Block width; see TextMetrics::width.
    float width() const noexcept;
    float height() const noexcept;
    std::size_t lineCount() const noexcept;
    std::span<const TextLine> lines() const noexcept;

    /// Maps a point in layout space to the nearest caret position.
    TextHitResult hitTest(Point localPoint) const;
    /// Caret box for a byte offset; `trailing` places the caret after the cluster
    /// that starts at `byteOffset`. Offsets are clamped to the text.
    Rect caretRect(std::size_t byteOffset, bool trailing = false) const;
    /// One box per line the selection touches, top to bottom. Returns nothing for
    /// an empty or inverted range.
    std::vector<Rect> selectionRect(std::size_t startByte, std::size_t endByte) const;

    /// Decoration rules, in line order and then in `TextStyle::decorations` order.
    std::span<const TextDecorationRect> decorationRects() const noexcept;

    /// Identity of the payload, so callers can compare layouts without deep
    /// comparison. 0 for an empty layout.
    std::size_t hash() const noexcept;

private:
    friend class detail::TextLayoutAccess;
    std::shared_ptr<const detail::LayoutData> data_;
    Brush foreground_;
};

} // namespace jewel
