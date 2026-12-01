#pragma once

#include <jewel/core/result.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace jewel::platform {

/// Roles the text layer asks for when it needs a platform default. The platform
/// decides which families fill a role, so JewelUI never hard-codes family names;
/// a Linux backend can answer the same questions from fontconfig.
enum class FontRole {
    Ui,
    SansSerif,
    Serif,
    Monospace,
    Cursive,
    Fantasy,
    Emoji,
    Math,
    /// CJK text: Simplified/Traditional Han, Kana and Hangul.
    Cjk,
    /// Arabic script.
    Arabic,
    /// Monochrome symbols and icon fonts.
    Symbol,
};

/// One face of a family: the file to open and the index inside a collection.
struct FontFaceFile {
    std::string path;
    std::uint32_t faceIndex = 0;
};

struct SystemFaceInfo {
    FontFaceFile file;
    /// OpenType usWeightClass, 100..900.
    std::uint16_t weight = 400;
    /// OpenType usWidthClass, 1 (ultra condensed) .. 9 (ultra expanded).
    std::uint16_t width = 5;
    bool italic = false;
    bool oblique = false;
};

struct SystemFamilyInfo {
    /// Canonical (localized display) family name.
    std::string name;
    std::vector<SystemFaceInfo> faces;
};

/// Case-insensitive lookup that also matches localized aliases. Returns
/// ErrorCode::NotFound when the family is not installed.
Result<SystemFamilyInfo> findSystemFontFamily(std::string_view familyName);

/// Installed family names, for diagnostics and font pickers.
std::vector<std::string> systemFontFamilyNames();

/// Ordered candidates for a role, best first; empty when the platform has none.
/// Names that are not installed are already filtered out.
std::vector<std::string> systemFontCandidates(FontRole role);

/// Reads a font file into memory. Lives in the platform layer because UTF-8 paths
/// need a platform specific conversion on Windows; the text layer only ever sees
/// UTF-8.
Result<std::vector<std::byte>> readFontFile(std::string_view utf8Path);

} // namespace jewel::platform
