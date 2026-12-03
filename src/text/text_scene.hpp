#pragma once

// Bridge from a TextLayout to the render scene: rasterizes the layout's glyphs
// through a GlyphCache and emits glyph items plus the atlas pages they sample.
//
// This is where S3.4's PaintContext::drawText will get its glyph items from; until
// then the golden tests and the renderer call this directly.

#include <jewel/core/result.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/text/text_layout.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <render/api/scene.hpp>
#include <vector>

#include "text/rasterizer.hpp"

namespace jewel::detail {

class GlyphCache;

struct TextPaintOptions {
    /// Rasterization the painter asks for: coverage for native sizes, distance for
    /// scaled or rotated text. Glyphs that can only be produced another way report
    /// the format they actually got, and the item is split accordingly.
    GlyphFormat format = GlyphFormat::Alpha8;
    /// Straight alpha paint applied to every glyph.
    Color color{1.0f, 1.0f, 1.0f, 1.0f};
    /// Axis aligned clip in scene space, applied as a scissor rectangle.
    std::optional<Rect> clip;
};

struct TextSceneData {
    /// Glyph runs in submission order; consecutive glyphs of the same format and
    /// clip share one item.
    std::vector<render::GlyphItem> items;
    /// Atlas pages the runs sample, in upload order.
    std::vector<render::AtlasPageSnapshot> pages;
    /// Glyphs with no bitmap (spaces, control characters).
    std::size_t blankGlyphs = 0;
    /// Glyphs actually placed in the scene.
    std::size_t glyphs = 0;
};

/// Places the layout at `origin` (its top left, in scene DIP) and rasterizes every
/// glyph at the layout's DPI scale.
Result<TextSceneData> buildTextScene(const TextLayout& layout,
                                     GlyphCache& cache,
                                     Point origin,
                                     const TextPaintOptions& options = {});

/// Layer a page occupies inside the atlas texture array. Pages of the same format
/// are numbered in creation order and clamped to `render::kMaxAtlasLayers`.
std::uint32_t atlasLayer(const GlyphCache& cache, std::uint32_t pageId);

/// Snapshot of one atlas page as it stands right now. A frame that rasterizes several
/// layouts has to take the snapshots after the last of them: a snapshot carries a copy
/// of the pixels, so one taken earlier misses every glyph added afterwards.
std::optional<render::AtlasPageSnapshot> snapshotAtlasPage(const GlyphCache& cache,
                                                           std::uint32_t pageId);

} // namespace jewel::detail
