#include "text/glyph_atlas.hpp"

#include <algorithm>
#include <atomic>
#include <cstring>

namespace jewel::detail {

namespace {

/// One padding pixel on the right and bottom of every glyph, so bilinear sampling
/// at the quad edge never reads a neighbour.
constexpr std::uint32_t kGlyphPadding = 1;

/// Page ids are unique for the whole process: the renderer caches uploaded pages by
/// id, so two atlases must never hand out the same id even when they hold different
/// content at the same version.
std::atomic<std::uint32_t> g_nextPageId{1};

} // namespace

GlyphAtlas::GlyphAtlas(std::uint32_t pageSize, std::uint32_t maxPages)
    : pageSize_(std::max(pageSize, 64u)), maxPages_(std::max(maxPages, 1u)) {}

std::uint32_t GlyphAtlas::bytesPerPixel(GlyphFormat format) noexcept {
    return format == GlyphFormat::Color ? 4u : 1u;
}

Result<AtlasAllocation>
GlyphAtlas::allocate(GlyphFormat format, std::uint32_t width, std::uint32_t height) {
    if (width == 0 || height == 0) {
        return Error{ErrorCode::InvalidArgument, "an atlas entry needs a size"};
    }
    const std::uint32_t paddedWidth = width + kGlyphPadding * 2;
    const std::uint32_t paddedHeight = height + kGlyphPadding * 2;
    if (paddedWidth > pageSize_ || paddedHeight > pageSize_) {
        return Error{ErrorCode::Unsupported, "the glyph is larger than an atlas page"};
    }

    const auto tryPage = [&](AtlasPage& page) -> bool {
        if (page.cursorX + paddedWidth > page.width) {
            // Next shelf.
            if (page.cursorX != 0) {
                page.cursorY += page.shelfHeight;
                page.cursorX = 0;
                page.shelfHeight = 0;
            }
        }
        if (page.cursorY + paddedHeight > page.height) {
            return false;
        }
        page.shelfHeight = std::max(page.shelfHeight, paddedHeight);
        return true;
    };

    for (AtlasPage& page : pages_) {
        if (page.format == format && tryPage(page)) {
            const AtlasAllocation allocation{
                page.id,
                AtlasRect{
                    page.cursorX + kGlyphPadding, page.cursorY + kGlyphPadding, width, height}};
            page.cursorX += paddedWidth;
            return allocation;
        }
    }

    // No room: open another page unless the budget is spent.
    const auto pageCount = static_cast<std::uint32_t>(
        std::count_if(pages_.begin(), pages_.end(), [format](const AtlasPage& page) {
            return page.format == format;
        }));
    if (pageCount >= maxPages_) {
        return Error{ErrorCode::OutOfMemory, "every atlas page for this glyph format is full"};
    }

    AtlasPage page;
    page.id = g_nextPageId.fetch_add(1, std::memory_order_relaxed);
    page.format = format;
    page.width = pageSize_;
    page.height = pageSize_;
    page.pixels.assign(static_cast<std::size_t>(pageSize_) * pageSize_ * bytesPerPixel(format),
                       std::uint8_t{0});
    page.version = 1;
    pages_.push_back(std::move(page));

    AtlasPage& created = pages_.back();
    if (!tryPage(created)) {
        return Error{ErrorCode::Internal, "a fresh atlas page cannot hold the glyph"};
    }
    const AtlasAllocation allocation{
        created.id,
        AtlasRect{created.cursorX + kGlyphPadding, created.cursorY + kGlyphPadding, width, height}};
    created.cursorX += paddedWidth;
    return allocation;
}

Result<void>
GlyphAtlas::write(std::uint32_t page, const AtlasRect& rect, std::span<const std::uint8_t> pixels) {
    const auto found =
        std::find_if(pages_.begin(), pages_.end(), [page](const AtlasPage& candidate) {
            return candidate.id == page;
        });
    if (found == pages_.end()) {
        return Error{ErrorCode::NotFound, "the atlas page does not exist"};
    }
    AtlasPage& target = *found;
    const std::uint32_t stride = bytesPerPixel(target.format);
    const std::size_t expected = static_cast<std::size_t>(rect.width) * rect.height * stride;
    if (pixels.size() < expected) {
        return Error{ErrorCode::InvalidArgument, "the glyph bitmap is smaller than its rectangle"};
    }
    if (rect.x + rect.width > target.width || rect.y + rect.height > target.height) {
        return Error{ErrorCode::Internal, "the glyph rectangle escapes its page"};
    }

    for (std::uint32_t row = 0; row < rect.height; ++row) {
        std::uint8_t* destination =
            target.pixels.data() +
            (static_cast<std::size_t>(rect.y + row) * target.width + rect.x) * stride;
        std::memcpy(destination,
                    pixels.data() + static_cast<std::size_t>(row) * rect.width * stride,
                    static_cast<std::size_t>(rect.width) * stride);
    }
    ++target.version;
    return {};
}

const AtlasPage* GlyphAtlas::page(std::uint32_t id) const noexcept {
    const auto found = std::find_if(pages_.begin(), pages_.end(), [id](const AtlasPage& candidate) {
        return candidate.id == id;
    });
    return found == pages_.end() ? nullptr : &*found;
}

void GlyphAtlas::recycle(std::uint32_t page) {
    const auto found =
        std::find_if(pages_.begin(), pages_.end(), [page](const AtlasPage& candidate) {
            return candidate.id == page;
        });
    if (found == pages_.end()) {
        return;
    }
    std::fill(found->pixels.begin(), found->pixels.end(), std::uint8_t{0});
    found->cursorX = 0;
    found->cursorY = 0;
    found->shelfHeight = 0;
    ++found->version;
}

void GlyphAtlas::clear() {
    pages_.clear();
}

} // namespace jewel::detail
