#include "text/text_scene.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <span>

#include "text/glyph_atlas.hpp"
#include "text/glyph_cache.hpp"
#include "text/text_layout_data.hpp"

namespace jewel::detail {

std::uint32_t atlasLayer(const GlyphCache& cache, std::uint32_t pageId) {
    const std::span<const AtlasPage> pages = cache.atlas().pages();
    const AtlasPage* target = cache.atlas().page(pageId);
    if (target == nullptr) {
        return 0;
    }
    std::uint32_t layer = 0;
    for (const AtlasPage& page : pages) {
        if (page.id == pageId) {
            break;
        }
        if (page.format == target->format) {
            ++layer;
        }
    }
    return std::min(layer, render::kMaxAtlasLayers - 1);
}

Result<TextSceneData> buildTextRuns(const TextLayout& layout,
                                    GlyphCache& cache,
                                    Point origin,
                                    const TextPaintOptions& options) {
    TextSceneData scene;
    const LayoutData* data = TextLayoutAccess::get(layout);
    if (data == nullptr || data->glyphs.empty()) {
        return scene;
    }

    const float dpiScale = data->dpiScale > 0.0f ? data->dpiScale : 1.0f;
    const float pixelSize = data->style.font.size() * dpiScale;
    const auto pageSize = static_cast<float>(cache.atlas().pageSize());
    if (!(pageSize > 0.0f)) {
        return Error{ErrorCode::InvalidArgument, "the glyph atlas has no page size"};
    }

    // 整段文本先吸附到设备像素网格：字形子像素档位只由排版内部的相对坐标决定，
    // 不再随控件平移或布局宽度动画逐帧变化，否则每移动一个 fractions 像素就会生成
    // 一批新字形变体并触发整页图集上传，带动画严重卡顿。
    const float snappedOriginX = std::floor(origin.x * dpiScale) / dpiScale;
    const float snappedOriginY = std::floor(origin.y * dpiScale) / dpiScale;
    scene.items.reserve(2);
    for (const LayoutGlyph& glyph : data->glyphs) {
        const LayoutCluster& cluster = data->clusters[glyph.clusterIndex];
        const float deviceX = (snappedOriginX + cluster.x + glyph.dx) * dpiScale;
        const float deviceY = (snappedOriginY + cluster.baseline + glyph.dy) * dpiScale;
        const float snappedX = std::floor(deviceX);
        const float snappedY = std::floor(deviceY);

        const Result<GlyphEntry> entry = cache.acquire(glyph.face,
                                                       glyph.glyphId,
                                                       pixelSize,
                                                       options.format,
                                                       deviceX - snappedX,
                                                       deviceY - snappedY);
        if (!entry) {
            return entry.error();
        }
        if (entry.value().width == 0 || entry.value().height == 0) {
            ++scene.blankGlyphs;
            continue;
        }

        // A glyph that could only be produced in another format starts its own run,
        // because one pipeline samples one atlas format at a time.
        const GlyphFormat format = entry.value().format;
        if (scene.items.empty() || scene.items.back().format != format ||
            scene.items.back().clip != options.clip) {
            render::GlyphItem item;
            item.format = format;
            item.clip = options.clip;
            scene.items.push_back(std::move(item));
        }

        render::GlyphQuad quad;
        quad.bounds = Rect{0.0f,
                           0.0f,
                           static_cast<float>(entry.value().width) / dpiScale,
                           static_cast<float>(entry.value().height) / dpiScale};
        quad.uv = Rect{static_cast<float>(entry.value().rect.x) / pageSize,
                       static_cast<float>(entry.value().rect.y) / pageSize,
                       static_cast<float>(entry.value().rect.width) / pageSize,
                       static_cast<float>(entry.value().rect.height) / pageSize};
        quad.transform = Transform2D::identity();
        quad.transform.dx = (snappedX + static_cast<float>(entry.value().left)) / dpiScale;
        quad.transform.dy = (snappedY + static_cast<float>(entry.value().top)) / dpiScale;
        quad.layer = atlasLayer(cache, entry.value().page);
        quad.color = options.color;
        scene.items.back().glyphs.push_back(quad);
        ++scene.glyphs;
    }
    return scene;
}

Result<TextSceneData> buildTextScene(const TextLayout& layout,
                                     GlyphCache& cache,
                                     Point origin,
                                     const TextPaintOptions& options) {
    auto result = buildTextRuns(layout, cache, origin, options);
    if (!result || (result->glyphs == 0 && result->blankGlyphs == 0)) {
        return result;
    }
    TextSceneData& scene = *result;
    const std::span<const AtlasPage> pages = cache.atlas().pages();
    scene.pages.reserve(pages.size());
    for (const AtlasPage& page : pages) {
        if (std::optional<render::AtlasPageSnapshot> snapshot = snapshotAtlasPage(cache, page.id)) {
            scene.pages.push_back(std::move(*snapshot));
        }
    }
    return result;
}

std::optional<render::AtlasPageSnapshot> snapshotAtlasPage(const GlyphCache& cache,
                                                           std::uint32_t pageId) {
    const AtlasPage* page = cache.atlas().page(pageId);
    if (page == nullptr) {
        return std::nullopt;
    }
    // 像素只在页面内容变化时复制一次：每帧、每个文本块都复制一遍整页是数量级错误。
    if (page->immutable == nullptr || page->immutableVersion != page->version) {
        page->immutable = std::make_shared<const std::vector<std::uint8_t>>(page->pixels);
        page->immutableVersion = page->version;
    }
    render::AtlasPageSnapshot snapshot;
    snapshot.id = page->id;
    snapshot.layer = atlasLayer(cache, page->id);
    snapshot.width = page->width;
    snapshot.height = page->height;
    snapshot.format = page->format;
    snapshot.version = page->version;
    snapshot.pixels = page->immutable;
    return snapshot;
}

} // namespace jewel::detail
