#include "text/font_face.hpp"

#include "text/library.hpp"

#include FT_TRUETYPE_TABLES_H

#include <jewel/core/log.hpp>

#include <algorithm>
#include <string>

namespace jewel::detail {

namespace {

const char* faceErrorString(FT_Error error) {
    switch (error) {
    case FT_Err_Unknown_File_Format:
        return "unknown font format";
    case FT_Err_Invalid_File_Format:
        return "invalid font file";
    case FT_Err_Invalid_Argument:
        return "invalid face index";
    case FT_Err_Cannot_Open_Resource:
        return "the font file cannot be opened";
    case FT_Err_Out_Of_Memory:
        return "out of memory while loading the font";
    default:
        return "FreeType rejected the font";
    }
}

/// Prefers a Unicode charmap; symbol charmap fonts still map ASCII through it.
void selectCharmap(FT_Face face) {
    if (FT_Select_Charmap(face, FT_ENCODING_UNICODE) == 0) {
        return;
    }
    for (FT_Int i = 0; i < face->num_charmaps; ++i) {
        if (FT_CharMap charmap = face->charmaps[i];
            charmap != nullptr && charmap->encoding == FT_ENCODING_UNICODE) {
            FT_Set_Charmap(face, charmap);
            return;
        }
    }
}

FaceStyleInfo readStyleInfo(FT_Face face) {
    FaceStyleInfo style;
    if (const auto* os2 = static_cast<const TT_OS2*>(FT_Get_Sfnt_Table(face, FT_SFNT_OS2));
        os2 != nullptr && os2->version != 0xFFFF) {
        if (os2->usWeightClass != 0) {
            style.weight = os2->usWeightClass;
        }
        if (os2->usWidthClass >= 1 && os2->usWidthClass <= 9) {
            style.width = os2->usWidthClass;
        }
        style.italic = (os2->fsSelection & 0x01) != 0;
        style.oblique = (os2->fsSelection & 0x200) != 0;
        return style;
    }

    // No OS/2 table (rare, e.g. stripped fonts): fall back to the head flags.
    style.italic = (face->style_flags & FT_STYLE_FLAG_ITALIC) != 0;
    style.weight = (face->style_flags & FT_STYLE_FLAG_BOLD) != 0 ? 700 : 400;
    return style;
}

std::string field(const char* value) {
    return value != nullptr ? std::string(value) : std::string{};
}

} // namespace

FontFace::~FontFace() {
    if (face_ != nullptr) {
        FT_Done_Face(face_);
    }
}

Result<std::shared_ptr<FontFace>> FontFace::open(std::shared_ptr<const std::vector<std::byte>> blob,
                                                 std::uint32_t faceIndex,
                                                 std::string_view blobName) {
    if (blob == nullptr || blob->empty()) {
        return Error{ErrorCode::InvalidArgument, "the font data is empty"};
    }
    auto* library = static_cast<FT_Library>(freeTypeLibraryHandle());
    if (library == nullptr) {
        return Error{ErrorCode::Unsupported, "FreeType could not be initialized"};
    }

    FT_Face face = nullptr;
    const FT_Error error = FT_New_Memory_Face(library,
                                              reinterpret_cast<const FT_Byte*>(blob->data()),
                                              static_cast<FT_Long>(blob->size()),
                                              static_cast<FT_Long>(faceIndex),
                                              &face);
    if (error != 0) {
        const std::string message =
            "cannot open \"" + std::string(blobName) + "\": " + faceErrorString(error);
        log(LogLevel::Error, message);
        // Anything the font engine rejects on open is a problem with the file
        // itself: unreadable bytes, an unknown format, or a face index the
        // collection does not have.
        const ErrorCode code = error == FT_Err_Out_Of_Memory
                                   ? ErrorCode::OutOfMemory
                                   : (error == FT_Err_Cannot_Open_Resource ? ErrorCode::IoError
                                                                           : ErrorCode::ParseError);
        return Error{code, message};
    }

    std::shared_ptr<FontFace> result(new FontFace());
    result->face_ = face;
    result->blob_ = std::move(blob);
    result->familyName_ = field(face->family_name);
    result->styleName_ = field(face->style_name);
    result->hasColor_ = FT_HAS_COLOR(face) != 0;
    result->scalable_ = FT_IS_SCALABLE(face) != 0;
    result->unitsPerEm_ =
        face->units_per_EM > 0 ? static_cast<std::uint16_t>(face->units_per_EM) : 0;
    selectCharmap(face);
    result->hasCharmap_ = face->charmap != nullptr;
    result->style_ = readStyleInfo(face);
    return result;
}

std::uint32_t FontFace::glyphIndex(char32_t codepoint) const noexcept {
    if (!hasCharmap_ || codepoint > 0x10FFFF) {
        return 0;
    }
    return FT_Get_Char_Index(face_, static_cast<FT_ULong>(codepoint));
}

FontFace::VerticalMetrics FontFace::verticalMetrics(float pixelSize) const noexcept {
    VerticalMetrics metrics;
    if (!scalable_ || unitsPerEm_ == 0 || pixelSize <= 0.0f) {
        return metrics;
    }
    const auto scale = pixelSize / static_cast<float>(unitsPerEm_);
    metrics.ascender = static_cast<float>(face_->ascender) * scale;
    metrics.descender = -static_cast<float>(face_->descender) * scale;
    metrics.lineGap =
        static_cast<float>(face_->height - face_->ascender + face_->descender) * scale;
    return metrics;
}

FontFace::DecorationMetrics FontFace::decorationMetrics(float pixelSize) const noexcept {
    DecorationMetrics metrics;
    if (!scalable_ || unitsPerEm_ == 0 || pixelSize <= 0.0f) {
        return metrics;
    }
    const auto scale = pixelSize / static_cast<float>(unitsPerEm_);
    // `post` stores the underline as a negative distance above the baseline, which
    // flips into "how far below the baseline the bar starts".
    metrics.underlinePosition = -static_cast<float>(face_->underline_position) * scale;
    metrics.underlineThickness = static_cast<float>(face_->underline_thickness) * scale;
    if (const auto* os2 = static_cast<const TT_OS2*>(FT_Get_Sfnt_Table(face_, FT_SFNT_OS2));
        os2 != nullptr && os2->version != 0xFFFF && os2->sxHeight > 0) {
        metrics.xHeight = static_cast<float>(os2->sxHeight) * scale;
    }
    return metrics;
}

} // namespace jewel::detail
