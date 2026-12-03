#include "text/glyph_cache.hpp"

#include <jewel/core/log.hpp>

#include <algorithm>
#include <cmath>
#include <map>

#include "text/font_face.hpp"

namespace jewel::detail {

namespace {

/// Subpixel positions are quantized to 1/4 pixel; the same quantum buckets the
/// pixel size so a 1% size change does not alias onto a new cache entry.
constexpr float kSubpixelSteps = 4.0f;
constexpr float kSizeQuantum = 0.25f;
/// Below this pixel size glyphs are rasterized on the pixel grid, see makeKey().
constexpr float kSubpixelSnapThreshold = 20.0f;

std::uint8_t subpixelBucket(float value) {
    const float wrapped = value - std::floor(value);
    const float scaled = std::round(wrapped * kSubpixelSteps);
    const auto bucket = static_cast<int>(scaled);
    return static_cast<std::uint8_t>(bucket < 0 ? 0 : (bucket > 3 ? 3 : bucket));
}

float subpixelFraction(std::uint8_t bucket) {
    return static_cast<float>(bucket) / kSubpixelSteps;
}

} // namespace

std::size_t GlyphKeyHash::operator()(const GlyphKey& key) const noexcept {
    std::size_t hash = reinterpret_cast<std::size_t>(key.face);
    hash = hashCombine(hash, key.glyphId);
    hash = hashCombine(hash, key.pixelSizeQuarter);
    hash = hashCombine(hash, key.subpixelX);
    hash = hashCombine(hash, key.subpixelY);
    hash = hashCombine(hash, static_cast<std::uint8_t>(key.format));
    return hash;
}

GlyphCache::GlyphCache(std::uint32_t pageSize, std::uint32_t maxPages)
    : atlas_(pageSize, maxPages) {}

GlyphCache::~GlyphCache() = default;

GlyphKey GlyphCache::makeKey(const std::shared_ptr<FontFace>& face,
                             std::uint32_t glyphId,
                             float pixelSize,
                             GlyphFormat format,
                             float subpixelX,
                             float subpixelY) {
    GlyphKey key;
    key.face = face != nullptr ? face.get() : nullptr;
    key.glyphId = glyphId;
    const float quantized = std::max(1.0f, std::round(pixelSize / kSizeQuantum) * kSizeQuantum);
    key.pixelSizeQuarter =
        static_cast<std::uint16_t>(std::min(quantized * kSubpixelSteps, 65535.0f));
    // Subpixel positioning keeps spacing even at large sizes, but below this size the
    // stems are barely a pixel wide and a fractional shift only smears them across two
    // columns. Small text is therefore always rasterized on the pixel grid.
    if (quantized < kSubpixelSnapThreshold) {
        key.subpixelX = 0;
        key.subpixelY = 0;
    } else {
        key.subpixelX = subpixelBucket(subpixelX);
        key.subpixelY = subpixelBucket(subpixelY);
    }
    key.format = format;
    return key;
}

Result<GlyphEntry> GlyphCache::acquire(const std::shared_ptr<FontFace>& face,
                                       std::uint32_t glyphId,
                                       float pixelSize,
                                       GlyphFormat format,
                                       float subpixelX,
                                       float subpixelY) {
    if (face == nullptr) {
        return Error{ErrorCode::InvalidArgument, "a cached glyph needs an open face"};
    }
    const GlyphKey key = makeKey(face, glyphId, pixelSize, format, subpixelX, subpixelY);

    {
        const std::lock_guard lock(mutex_);
        if (const auto found = entries_.find(key); found != entries_.end()) {
            found->second.lastUsedFrame = frame_;
            return found->second;
        }
    }

    // Rasterize outside the lock: FreeType takes the face mutex anyway, and this
    // keeps unrelated cache hits from waiting on a slow rasterization.
    const float quantizedSize = static_cast<float>(key.pixelSizeQuarter) / kSubpixelSteps;
    const float offsetX = subpixelFraction(key.subpixelX);
    const float offsetY = subpixelFraction(key.subpixelY);

    const std::lock_guard lock(mutex_);
    rasterizer_.setSdfSpread(sdfSpread_);
    // Rasterization runs under the cache lock: it takes the shared face mutex
    // anyway, and the atlas it writes into belongs to this cache.
    Result<RasterizedGlyph> rasterized =
        rasterizer_.rasterize(face, glyphId, quantizedSize, format, offsetX, offsetY);
    if (!rasterized) {
        return rasterized.error();
    }
    ++misses_;

    GlyphEntry entry;
    // A color request may fall back to coverage; the entry records what was really
    // produced so the renderer samples the right kind of atlas page.
    entry.format = rasterized.value().format;
    entry.width = rasterized.value().width;
    entry.height = rasterized.value().height;
    entry.left = rasterized.value().left;
    entry.top = rasterized.value().top;
    entry.pixelSize = quantizedSize;
    entry.lastUsedFrame = frame_;

    if (rasterized.value().isEmpty()) {
        // Spaces and control characters have no bitmap; cache the placement with an
        // empty rectangle so the caller can still advance.
        entries_.emplace(key, entry);
        return entry;
    }

    Result<AtlasAllocation> allocation = atlas_.allocate(entry.format, entry.width, entry.height);
    while (!allocation && evictPage()) {
        allocation = atlas_.allocate(entry.format, entry.width, entry.height);
    }
    if (!allocation) {
        return allocation.error();
    }
    if (const Result<void> written = atlas_.write(
            allocation.value().page, allocation.value().rect, rasterized.value().pixels);
        !written) {
        return written.error();
    }

    entry.page = allocation.value().page;
    entry.rect = allocation.value().rect;
    return entries_.insert_or_assign(key, entry).first->second;
}

bool GlyphCache::evictPage() {
    if (atlas_.pages().empty()) {
        return false;
    }

    // Oldest last-use wins; entries of that page are dropped at the same time so the
    // cache never hands out a rectangle whose pixels were recycled.
    std::uint32_t victim = 0;
    std::uint64_t oldest = UINT64_MAX;
    for (const AtlasPage& page : atlas_.pages()) {
        std::uint64_t newest = 0;
        bool hasEntries = false;
        for (const auto& [key, entry] : entries_) {
            if (entry.page != page.id) {
                continue;
            }
            hasEntries = true;
            newest = std::max(newest, entry.lastUsedFrame);
        }
        if (hasEntries && newest < oldest) {
            oldest = newest;
            victim = page.id;
        }
    }
    if (victim == 0) {
        return false;
    }

    // A map's value type holds a const key, so it is not assignable and remove_if
    // cannot be used; erase while walking instead.
    for (auto item = entries_.begin(); item != entries_.end();) {
        item = item->second.page == victim ? entries_.erase(item) : std::next(item);
    }
    atlas_.recycle(victim);
    log(LogLevel::Debug, "glyph atlas: recycled page " + std::to_string(victim));
    return true;
}

void GlyphCache::beginFrame(std::uint64_t frame) {
    const std::lock_guard lock(mutex_);
    frame_ = frame;
}

std::uint64_t GlyphCache::frame() const {
    const std::lock_guard lock(mutex_);
    return frame_;
}

std::size_t GlyphCache::entryCount() const {
    const std::lock_guard lock(mutex_);
    return entries_.size();
}

std::size_t GlyphCache::pageCount() const {
    const std::lock_guard lock(mutex_);
    return atlas_.pages().size();
}

std::uint64_t GlyphCache::missCount() const {
    const std::lock_guard lock(mutex_);
    return misses_;
}

void GlyphCache::setSdfSpread(std::uint8_t spread) {
    const std::lock_guard lock(mutex_);
    sdfSpread_ = spread;
}

std::uint8_t GlyphCache::sdfSpread() const {
    const std::lock_guard lock(mutex_);
    return sdfSpread_;
}

void GlyphCache::clear() {
    const std::lock_guard lock(mutex_);
    entries_.clear();
    atlas_.clear();
}

} // namespace jewel::detail
