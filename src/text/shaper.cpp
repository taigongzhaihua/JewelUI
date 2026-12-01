#include "text/shaper.hpp"

#include <hb-ft.h>
#include <hb.h>

#include "text/face_lock.hpp"
#include "text/font_face.hpp"

#include FT_FREETYPE_H

#include <cmath>
#include <cstdio>
#include <unordered_map>
#include <utility>

namespace jewel::detail {

namespace {

/// HarfBuzz positions are 26.6 fixed point. The scale is set to the DIP size, so
/// one turn of the fixed point fraction is 1/64 DIP.
constexpr float kFixedToDip = 1.0f / 64.0f;

hb_script_t scriptFromTag(std::string_view script) {
    if (script.size() != 4) {
        return HB_SCRIPT_INVALID;
    }
    const hb_tag_t tag = HB_TAG(script[0], script[1], script[2], script[3]);
    return hb_script_from_iso15924_tag(tag);
}

struct HbFontDeleter {
    void operator()(hb_font_t* font) const noexcept {
        if (font != nullptr) {
            hb_font_destroy(font);
        }
    }
};

} // namespace

struct Shaper::Impl {
    /// One HarfBuzz font per (FT face, pixel size). hb-ft shares the FT_Face, so
    /// the key is the face pointer plus the scale.
    std::unordered_map<std::string, std::unique_ptr<hb_font_t, HbFontDeleter>> fonts;
};

Shaper::Shaper() : impl_(std::make_unique<Impl>()) {}

Shaper::~Shaper() = default;

void Shaper::clearCache() {
    const std::lock_guard lock(faceMutex());
    impl_->fonts.clear();
}

Result<ShapedRun> Shaper::shape(const std::shared_ptr<FontFace>& face,
                                const Font& font,
                                std::string_view utf8,
                                std::string_view script) {
    if (face == nullptr) {
        return Error{ErrorCode::InvalidArgument, "shaping needs an open font face"};
    }
    ShapedRun run;
    if (utf8.empty()) {
        return run;
    }
    if (!(font.size() > 0.0f)) {
        return Error{ErrorCode::InvalidArgument, "shaping needs a positive font size"};
    }

    const int scale = static_cast<int>(std::lround(font.size() * 64.0));
    char key[64] = {};
    std::snprintf(key, sizeof(key), "%p@%d", static_cast<const void*>(face->raw()), scale);

    hb_buffer_t* buffer = hb_buffer_create();
    if (buffer == nullptr) {
        return Error{ErrorCode::OutOfMemory, "HarfBuzz could not allocate a buffer"};
    }

    const std::lock_guard lock(faceMutex());
    // hb-ft asks FreeType for advances through FT_Get_Advance, which needs a size on
    // the face; setting it here also means the hb scale below is a no-op rescale of
    // values FreeType already produced at the right size.
    if (const FT_Error error =
            FT_Set_Char_Size(face->raw(), 0, static_cast<FT_F26Dot6>(scale), 0, 0);
        error != 0) {
        hb_buffer_destroy(buffer);
        return Error{ErrorCode::InvalidArgument, "FreeType rejected the shaping size"};
    }

    std::unique_ptr<hb_font_t, HbFontDeleter>& hbFont = impl_->fonts[key];
    if (!hbFont) {
        hbFont.reset(hb_ft_font_create_referenced(face->raw()));
        if (!hbFont) {
            hb_buffer_destroy(buffer);
            return Error{ErrorCode::Internal, "HarfBuzz could not wrap the font face"};
        }
        // Bitmap strikes are never used: layout assumes scalable outlines, and the
        // rasterizer prefers outlines too.
        hb_ft_font_set_load_flags(hbFont.get(), FT_LOAD_NO_BITMAP | FT_LOAD_TARGET_LIGHT);
        hb_font_set_scale(hbFont.get(), scale, scale);
    }

    hb_buffer_add_utf8(
        buffer, utf8.data(), static_cast<int>(utf8.size()), 0, static_cast<int>(utf8.size()));
    if (const hb_script_t hbScript = scriptFromTag(script); hbScript != HB_SCRIPT_INVALID) {
        hb_buffer_set_script(buffer, hbScript);
    }
    hb_buffer_guess_segment_properties(buffer);

    std::vector<hb_feature_t> features;
    features.reserve(font.features().size());
    for (const FontFeature& feature : font.features()) {
        hb_feature_t entry{};
        entry.tag = feature.tag;
        entry.value = feature.value;
        entry.start = 0;
        entry.end = static_cast<unsigned int>(-1);
        features.push_back(entry);
    }

    hb_shape(hbFont.get(),
             buffer,
             features.empty() ? nullptr : features.data(),
             static_cast<unsigned int>(features.size()));

    unsigned int count = 0;
    const hb_glyph_info_t* infos = hb_buffer_get_glyph_infos(buffer, &count);
    const hb_glyph_position_t* positions = hb_buffer_get_glyph_positions(buffer, &count);
    if (infos == nullptr || positions == nullptr) {
        hb_buffer_destroy(buffer);
        return Error{ErrorCode::Internal, "HarfBuzz returned no glyphs"};
    }

    run.glyphs.reserve(count);
    for (unsigned int i = 0; i < count; ++i) {
        ShapedGlyph glyph;
        glyph.glyphId = infos[i].codepoint;
        glyph.cluster = infos[i].cluster;
        glyph.xAdvance = static_cast<float>(positions[i].x_advance) * kFixedToDip;
        glyph.yAdvance = static_cast<float>(positions[i].y_advance) * kFixedToDip;
        glyph.xOffset = static_cast<float>(positions[i].x_offset) * kFixedToDip;
        glyph.yOffset = static_cast<float>(positions[i].y_offset) * kFixedToDip;
        run.advanceX += glyph.xAdvance;
        run.advanceY += glyph.yAdvance;
        run.hasMissingGlyphs = run.hasMissingGlyphs || glyph.glyphId == 0;
        run.glyphs.push_back(glyph);
    }

    hb_buffer_destroy(buffer);
    return run;
}

} // namespace jewel::detail
