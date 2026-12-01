#include "text/rasterizer.hpp"

#include "text/face_lock.hpp"
#include "text/font_face.hpp"
#include "text/library.hpp"

#include FT_FREETYPE_H
#include FT_MODULE_H

#include <jewel/core/log.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace jewel::detail {

namespace {

/// FreeType reports the bitmap's top-left offset from the pen. `bitmap_top` is
/// the distance from the top row down to the baseline (positive above it), and
/// our layout stack wants the top edge measured downwards from the baseline.
struct BitmapGeometry {
    std::int32_t left;
    std::int32_t top;
};

BitmapGeometry geometryOf(const FT_Bitmap& bitmap, FT_GlyphSlot slot) {
    // The layout stack places a glyph by the top-left corner of its bitmap relative
    // to the pen, with y pointing down; FreeType reports the left edge and the
    // distance from the top row up to the baseline, so the sign flips.
    (void)bitmap;
    return BitmapGeometry{slot->bitmap_left, -slot->bitmap_top};
}

Result<void> configureSize(FT_Face face, float pixelSize, std::uint8_t spread) {
    const auto size26_6 = static_cast<FT_F26Dot6>(std::lround(pixelSize * 64.0f));
    if (const FT_Error error = FT_Set_Char_Size(face, 0, size26_6, 0, 0); error != 0) {
        return Error{ErrorCode::InvalidArgument, "FreeType rejected the pixel size"};
    }
    if (spread != kDefaultSdfSpread) {
        const FT_UInt value = spread;
        FT_Property_Set(static_cast<FT_Library>(freeTypeLibraryHandle()), "sdf", "spread", &value);
    }
    return {};
}

void setSubpixelDelta(FT_Face face, float subpixelX, float subpixelY) {
    // 1/4 pixel buckets become 26.6 deltas; y points down in our layout, while
    // FreeType's delta is in the glyph's own (y up) space.
    const FT_Pos dx = static_cast<FT_Pos>(std::lround(subpixelX * 16.0f)) * 4;
    const FT_Pos dy = -static_cast<FT_Pos>(std::lround(subpixelY * 16.0f)) * 4;
    FT_Vector delta{dx, dy};
    FT_Set_Transform(face, nullptr, &delta);
}

template <class Pixel>
void copyRows(std::vector<std::uint8_t>& destination, const FT_Bitmap& bitmap, int components) {
    destination.resize(static_cast<std::size_t>(bitmap.width) * bitmap.rows *
                       static_cast<std::size_t>(components));
    for (unsigned int row = 0; row < bitmap.rows; ++row) {
        const auto* source = static_cast<const Pixel*>(bitmap.buffer) + row * bitmap.pitch;
        std::memcpy(destination.data() + static_cast<std::size_t>(row) * bitmap.width * components,
                    source,
                    static_cast<std::size_t>(bitmap.width) * components);
    }
}

/// Color bitmaps arrive premultiplied BGRA; the atlas stores straight RGBA so a
/// single straight-alpha blend state covers every glyph format.
void copyColor(std::vector<std::uint8_t>& destination, const FT_Bitmap& bitmap) {
    destination.resize(static_cast<std::size_t>(bitmap.width) * bitmap.rows * 4u);
    for (unsigned int row = 0; row < bitmap.rows; ++row) {
        const auto* source = bitmap.buffer + static_cast<std::ptrdiff_t>(row) * bitmap.pitch;
        std::uint8_t* target =
            destination.data() + static_cast<std::size_t>(row) * bitmap.width * 4u;
        for (unsigned int column = 0; column < bitmap.width; ++column) {
            const std::uint8_t b = source[column * 4 + 0];
            const std::uint8_t g = source[column * 4 + 1];
            const std::uint8_t r = source[column * 4 + 2];
            const std::uint8_t a = source[column * 4 + 3];
            target[column * 4 + 0] =
                a == 0 ? 0 : static_cast<std::uint8_t>(std::min(255, r * 255 / a));
            target[column * 4 + 1] =
                a == 0 ? 0 : static_cast<std::uint8_t>(std::min(255, g * 255 / a));
            target[column * 4 + 2] =
                a == 0 ? 0 : static_cast<std::uint8_t>(std::min(255, b * 255 / a));
            target[column * 4 + 3] = a;
        }
    }
}

} // namespace

Result<RasterizedGlyph> Rasterizer::rasterize(const std::shared_ptr<FontFace>& face,
                                              std::uint32_t glyphId,
                                              float pixelSize,
                                              GlyphFormat format,
                                              float subpixelX,
                                              float subpixelY) {
    if (face == nullptr) {
        return Error{ErrorCode::InvalidArgument, "rasterizing needs an open font face"};
    }
    if (!(pixelSize > 0.0f)) {
        return Error{ErrorCode::InvalidArgument, "rasterizing needs a positive pixel size"};
    }

    RasterizedGlyph glyph;
    glyph.format = format;

    const std::lock_guard lock(faceMutex());
    FT_Face raw = face->raw();
    if (const Result<void> sized = configureSize(raw, pixelSize, sdfSpread_); !sized) {
        return sized.error();
    }
    setSubpixelDelta(raw, subpixelX, subpixelY);

    const FT_Int32 loadFlags = format == GlyphFormat::Color
                                   ? FT_LOAD_COLOR | FT_LOAD_DEFAULT
                                   : FT_LOAD_NO_BITMAP | FT_LOAD_TARGET_LIGHT;
    if (const FT_Error error = FT_Load_Glyph(raw, static_cast<FT_UInt>(glyphId), loadFlags);
        error != 0) {
        FT_Set_Transform(raw, nullptr, nullptr);
        return Error{ErrorCode::Internal,
                     "FreeType could not load glyph " + std::to_string(glyphId)};
    }

    FT_GlyphSlot slot = raw->glyph;
    // A color request that did not produce a BGRA bitmap falls back to coverage, so
    // report the format that was really rasterized. COLRv0 emoji land here: the
    // glyph is a stack of vector layers that FreeType expects the client to
    // composite, so the base layer is drawn monochrome for now.
    glyph.format = format == GlyphFormat::Distance ? GlyphFormat::Distance : GlyphFormat::Alpha8;

    // Outlines go through a renderer: the SDF renderer is selected by the render
    // mode, and FreeType walks its renderer list until one accepts the glyph.
    if (slot->format != FT_GLYPH_FORMAT_BITMAP) {
        const FT_Render_Mode mode =
            format == GlyphFormat::Distance ? FT_RENDER_MODE_SDF : FT_RENDER_MODE_NORMAL;
        if (const FT_Error error = FT_Render_Glyph(slot, mode); error != 0) {
            FT_Set_Transform(raw, nullptr, nullptr);
            return Error{ErrorCode::Internal,
                         "FreeType could not render glyph " + std::to_string(glyphId)};
        }
    }

    const FT_Bitmap& bitmap = slot->bitmap;
    const BitmapGeometry geometry = geometryOf(bitmap, slot);
    glyph.left = geometry.left;
    glyph.top = geometry.top;
    glyph.width = bitmap.width;
    glyph.height = bitmap.rows;
    if (glyph.width == 0 || glyph.height == 0 || bitmap.buffer == nullptr ||
        bitmap.pixel_mode == FT_PIXEL_MODE_NONE) {
        glyph.width = 0;
        glyph.height = 0;
        FT_Set_Transform(raw, nullptr, nullptr);
        return glyph;
    }

    switch (bitmap.pixel_mode) {
    case FT_PIXEL_MODE_BGRA:
        // Only reachable through FT_LOAD_COLOR; the pixels are premultiplied BGRA.
        glyph.format = GlyphFormat::Color;
        copyColor(glyph.pixels, bitmap);
        break;
    case FT_PIXEL_MODE_GRAY:
        copyRows<std::uint8_t>(glyph.pixels, bitmap, 1);
        break;
    case FT_PIXEL_MODE_MONO:
        // Mono bitmaps come from fonts without an outline; expand them so the atlas
        // only ever holds one 8-bit layout.
        glyph.format = GlyphFormat::Alpha8;
        glyph.pixels.assign(static_cast<std::size_t>(glyph.width) * glyph.height, std::uint8_t{0});
        for (unsigned int row = 0; row < bitmap.rows; ++row) {
            const auto* source = bitmap.buffer + static_cast<std::ptrdiff_t>(row) * bitmap.pitch;
            for (unsigned int column = 0; column < bitmap.width; ++column) {
                const bool set = (source[column >> 3] & (0x80u >> (column & 7u))) != 0;
                glyph.pixels[static_cast<std::size_t>(row) * glyph.width + column] = set ? 255 : 0;
            }
        }
        break;
    default:
        FT_Set_Transform(raw, nullptr, nullptr);
        return Error{ErrorCode::Unsupported, "unsupported glyph bitmap format"};
    }

    FT_Set_Transform(raw, nullptr, nullptr);
    return glyph;
}

} // namespace jewel::detail
