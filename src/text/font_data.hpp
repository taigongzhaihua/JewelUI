#pragma once

// Internal payloads of the public value types. The public headers only forward
// declare them, so every translation unit of the text module includes this file
// to get the single definition.

#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "text/font_types.hpp"

namespace jewel::detail {

struct FamilyData {
    FontFamily::Source source = FontFamily::Source::Invalid;
    /// Canonical name for Source::Name, the family read from the file for
    /// Source::File/Memory, and the best platform candidate (or the category name)
    /// for Source::Generic.
    std::string name;
    /// Cache identity; see FontFamily::key().
    std::string key;
    GenericFamily genericKind = GenericFamily::SystemUI;
    /// Source::File only.
    std::string filePath;
    std::uint32_t faceIndex = 0;
    /// Source::Memory only: content identity of the registered blob.
    std::uint64_t blobHash = 0;
    std::size_t blobSize = 0;
    /// Candidate faces, best first. Empty when the platform has no such family.
    std::vector<FamilyFace> faces;
};

struct FontData {
    FontFamilyList families;
    float size = 0.0f;
    FontWeight weight = FontWeight::Regular;
    FontStyle style = FontStyle::Normal;
    FontStretch stretch = FontStretch::Normal;
    std::vector<FontFeature> features;
    std::vector<FontVariation> variations;
    float opticalSize = 0.0f;
    bool syntheticBold = true;
    bool syntheticOblique = true;
    /// Cache identity; see Font::key().
    std::string key;
};

/// Internal access to the payload of the public value types. Declared as a friend
/// in the public headers, so no third-party or internal type has to appear there.
class FontAccess {
public:
    static bool hasData(const FontFamily& family) noexcept { return family.data_ != nullptr; }

    static const FamilyData& get(const FontFamily& family) noexcept { return *family.data_; }

    static const FontData& get(const Font& font) noexcept { return *font.data_; }

    static FontFamily adopt(std::shared_ptr<const FamilyData> data) {
        FontFamily family;
        family.data_ = std::move(data);
        return family;
    }

    static Font adopt(std::shared_ptr<const FontData> data) {
        Font font;
        font.data_ = std::move(data);
        return font;
    }
};

} // namespace jewel::detail
