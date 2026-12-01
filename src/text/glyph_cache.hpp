#pragma once

// Glyph cache: turns a (face, glyph, pixel size, subpixel, format) request into a
// packed atlas entry, rasterizing on a miss and evicting least recently used
// pages when the atlas is full.

#include <jewel/core/result.hpp>

#include <cstdint>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "text/glyph_atlas.hpp"
#include "text/rasterizer.hpp"

namespace jewel::detail {

class FontFace;

/// Identity of a cached glyph. The pixel size is bucketed to 1/4 px and the
/// subpixel offsets to 1/4 px as well, which is what keeps the cache small while
/// still positioning glyphs smoothly.
struct GlyphKey {
    const FontFace* face = nullptr;
    std::uint32_t glyphId = 0;
    std::uint16_t pixelSizeQuarter = 0;
    std::uint8_t subpixelX = 0;
    std::uint8_t subpixelY = 0;
    GlyphFormat format = GlyphFormat::Alpha8;

    friend bool operator==(const GlyphKey&, const GlyphKey&) = default;
};

struct GlyphKeyHash {
    std::size_t operator()(const GlyphKey& key) const noexcept;
};

/// Where a glyph lives and how to place it. Offsets are device pixels relative to
/// the pen position, with y pointing down.
struct GlyphEntry {
    std::uint32_t page = 0;
    AtlasRect rect;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::int32_t left = 0;
    std::int32_t top = 0;
    GlyphFormat format = GlyphFormat::Alpha8;
    /// Pixel size the bitmap was rendered at, so callers can size the quad.
    float pixelSize = 0.0f;
    std::uint64_t lastUsedFrame = 0;
};

/// Thread safe: the UI thread and layout workers may ask for glyphs concurrently.
class GlyphCache {
public:
    explicit GlyphCache(std::uint32_t pageSize = 1024, std::uint32_t maxPages = 2);
    ~GlyphCache();

    GlyphCache(const GlyphCache&) = delete;
    GlyphCache& operator=(const GlyphCache&) = delete;

    /// Packages a glyph request into the canonical cache key.
    static GlyphKey makeKey(const std::shared_ptr<FontFace>& face,
                            std::uint32_t glyphId,
                            float pixelSize,
                            GlyphFormat format,
                            float subpixelX,
                            float subpixelY);

    /// Returns the entry for `key`, rasterizing and packing it on a miss. The
    /// returned pointer stays valid until the next eviction; callers copy what they
    /// need.
    Result<GlyphEntry> acquire(const std::shared_ptr<FontFace>& face,
                               std::uint32_t glyphId,
                               float pixelSize,
                               GlyphFormat format,
                               float subpixelX = 0.0f,
                               float subpixelY = 0.0f);

    /// Marks the start of a frame, so `lastUsedFrame` reflects real usage.
    void beginFrame(std::uint64_t frame);
    std::uint64_t frame() const;

    const GlyphAtlas& atlas() const noexcept { return atlas_; }

    GlyphAtlas& atlas() noexcept { return atlas_; }

    /// Entries currently cached, and pages currently allocated.
    std::size_t entryCount() const;
    std::size_t pageCount() const;

    /// True when an entry was rasterized for a request the cache did not hold.
    std::uint64_t missCount() const;

    void setSdfSpread(std::uint8_t spread);
    std::uint8_t sdfSpread() const;

    void clear();

private:
    /// Times out the least recently used page and frees its entries.
    bool evictPage();

    mutable std::mutex mutex_;
    std::unordered_map<GlyphKey, GlyphEntry, GlyphKeyHash> entries_;
    GlyphAtlas atlas_;
    Rasterizer rasterizer_;
    std::uint64_t frame_ = 0;
    std::uint64_t misses_ = 0;
    std::uint8_t sdfSpread_ = kDefaultSdfSpread;
};

} // namespace jewel::detail
