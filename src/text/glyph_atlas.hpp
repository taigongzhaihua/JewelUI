#pragma once

// CPU side glyph atlas: shelf packed pages of 8-bit coverage/distance or RGBA8
// color bitmaps. The renderer uploads a page whenever its version changes.

#include <jewel/core/result.hpp>

#include <cstdint>
#include <span>
#include <vector>

#include "text/rasterizer.hpp"

namespace jewel::detail {

/// Rectangle inside an atlas page, in pixels.
struct AtlasRect {
    std::uint32_t x = 0;
    std::uint32_t y = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
};

/// Result of a successful reservation: which page, and where inside it.
struct AtlasAllocation {
    std::uint32_t page = 0;
    AtlasRect rect;
};

/// One atlas page plus its shelf allocator state.
struct AtlasPage {
    /// Process wide unique id. The renderer caches uploaded pages by id, so ids
    /// must never repeat even across separate atlases.
    std::uint32_t id = 0;
    GlyphFormat format = GlyphFormat::Alpha8;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    /// Bumped on every write; the renderer re-uploads when it changes.
    std::uint64_t version = 0;
    /// Tightly packed rows, 1 or 4 bytes per pixel depending on `format`.
    std::vector<std::uint8_t> pixels;
    /// Shelf allocator: rows below `cursorY` are taken, `cursorX` is the free edge
    /// of the current shelf and `shelfHeight` its height.
    std::uint32_t cursorY = 0;
    std::uint32_t cursorX = 0;
    std::uint32_t shelfHeight = 0;
};

/// Pages are packed with a shelf allocator and one pixel of padding between
/// glyphs, so linear sampling never picks up a neighbour's coverage.
class GlyphAtlas {
public:
    /// `pageSize` is the edge of a square page; `maxPages` caps how many pages one
    /// format may hold before the cache starts evicting.
    explicit GlyphAtlas(std::uint32_t pageSize = 1024, std::uint32_t maxPages = 2);

    static std::uint32_t bytesPerPixel(GlyphFormat format) noexcept;

    /// Reserves room for `width` x `height` pixels, creating a page when needed.
    /// Fails when every page of the format is full.
    Result<AtlasAllocation> allocate(GlyphFormat format, std::uint32_t width, std::uint32_t height);

    /// Copies a tightly packed bitmap into the page `rect` came from.
    Result<void>
    write(std::uint32_t page, const AtlasRect& rect, std::span<const std::uint8_t> pixels);

    std::span<const AtlasPage> pages() const noexcept { return pages_; }

    const AtlasPage* page(std::uint32_t id) const noexcept;

    /// Resets `page` to empty so it can be reused; the version stays monotonic so
    /// the renderer re-uploads the cleared content.
    void recycle(std::uint32_t page);

    std::uint32_t maxPages() const noexcept { return maxPages_; }

    std::uint32_t pageSize() const noexcept { return pageSize_; }

    void clear();

private:
    std::uint32_t pageSize_;
    std::uint32_t maxPages_;
    std::vector<AtlasPage> pages_;
};

} // namespace jewel::detail
