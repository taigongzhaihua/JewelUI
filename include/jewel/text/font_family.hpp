#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/result.hpp>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace jewel {

namespace detail {
class FontAccess;
struct FamilyData;
} // namespace detail

/// OpenType usWeightClass values. Names follow the usual UI vocabulary.
enum class FontWeight : std::uint16_t {
    Thin = 100,
    ExtraLight = 200,
    Light = 300,
    Regular = 400,
    Medium = 500,
    SemiBold = 600,
    Bold = 700,
    ExtraBold = 800,
    Black = 900
};

enum class FontStyle : std::uint8_t { Normal, Italic, Oblique };

/// OpenType usWidthClass: 1 (50% width) .. 9 (200% width).
enum class FontStretch : std::uint8_t {
    UltraCondensed = 1,
    ExtraCondensed = 2,
    Condensed = 3,
    SemiCondensed = 4,
    Normal = 5,
    SemiExpanded = 6,
    Expanded = 7,
    ExtraExpanded = 8,
    UltraExpanded = 9
};

/// Categories that defer to the platform's own defaults, so no family name is
/// ever hard-coded in framework code.
enum class GenericFamily : std::uint8_t {
    SystemUI,
    SansSerif,
    Serif,
    Monospace,
    Cursive,
    Fantasy,
    Emoji,
    Math
};

/// OpenType feature, e.g. `makeFontTag('l','i','g','a')` with value 0 to disable
/// standard ligatures.
struct FontFeature {
    std::uint32_t tag = 0;
    std::uint32_t value = 1;

    friend bool operator==(const FontFeature& lhs, const FontFeature& rhs) noexcept {
        return lhs.tag == rhs.tag && lhs.value == rhs.value;
    }

    friend bool operator!=(const FontFeature& lhs, const FontFeature& rhs) noexcept {
        return !(lhs == rhs);
    }
};

/// Variable font axis value, e.g. `makeFontTag('w','g','h','t')` with 550.
struct FontVariation {
    std::uint32_t tag = 0;
    float value = 0.0f;

    friend bool operator==(const FontVariation& lhs, const FontVariation& rhs) noexcept {
        return lhs.tag == rhs.tag && lhs.value == rhs.value;
    }

    friend bool operator!=(const FontVariation& lhs, const FontVariation& rhs) noexcept {
        return !(lhs == rhs);
    }
};

/// Builds a big-endian OpenType tag; `makeFontTag('l','i','g','a')` is 0x6C696761.
constexpr std::uint32_t makeFontTag(char a, char b, char c, char d) noexcept {
    return (static_cast<std::uint32_t>(static_cast<unsigned char>(a)) << 24) |
           (static_cast<std::uint32_t>(static_cast<unsigned char>(b)) << 16) |
           (static_cast<std::uint32_t>(static_cast<unsigned char>(c)) << 8) |
           static_cast<std::uint32_t>(static_cast<unsigned char>(d));
}

/// Maps to OpenType usWeightClass, clamped to 100..900.
JEWEL_API std::uint16_t toOpenTypeWeight(FontWeight weight) noexcept;
/// OpenType usWidthClass of a stretch value.
JEWEL_API std::uint16_t toOpenTypeWidth(FontStretch stretch) noexcept;
/// Nearest FontWeight for an arbitrary usWeightClass.
JEWEL_API FontWeight fontWeightFromOpenType(std::uint16_t usWeightClass) noexcept;
/// Nearest FontStretch for an arbitrary usWidthClass.
JEWEL_API FontStretch fontStretchFromOpenType(std::uint16_t usWidthClass) noexcept;

/// One font family: an installed name, a font file, or a platform default.
///
/// Families are immutable values that share their payload, so copying is cheap
/// and equality is identity of that payload. Creating one from a name resolves it
/// against the installed fonts right away, which is why those constructors return
/// a Result; no font file is opened until a face is actually needed.
class JEWEL_API FontFamily {
public:
    enum class Source : std::uint8_t {
        /// Default constructed family: no name, no faces.
        Invalid,
        /// Installed family, looked up by name.
        Name,
        /// Explicit file plus face index inside the file.
        File,
        /// Font registered from a memory blob.
        Memory,
        /// Platform default for a GenericFamily.
        Generic
    };

    FontFamily() noexcept = default;

    /// Case insensitive, and localized aliases are accepted. Returns
    /// ErrorCode::NotFound when no installed family matches.
    static Result<FontFamily> fromName(std::string_view familyName);

    /// Reads the family name out of the font file, so `name()` reports the real
    /// family even for arbitrary files. Fails with ErrorCode::IoError when the
    /// file cannot be read and ErrorCode::ParseError when it is not a usable font.
    static Result<FontFamily> fromFile(std::string_view path, std::uint32_t faceIndex = 0);

    /// Platform default for `kind`. Never fails: a system without any usable font
    /// yields a family that resolves to nothing.
    static FontFamily generic(GenericFamily kind);

    /// The platform's UI font; falls back to generic(SystemUI).
    static FontFamily systemUI();

    Source source() const noexcept;
    /// Display name. For a generic family this is the best platform candidate, or
    /// the category name when the platform offers none.
    std::string_view name() const noexcept;
    /// Only meaningful when source() is Source::Generic.
    GenericFamily genericKind() const noexcept;
    /// Empty unless source() is Source::File.
    std::string_view filePath() const noexcept;
    /// Zero unless source() is Source::File.
    std::uint32_t faceIndex() const noexcept;

    /// False only for a default constructed family.
    bool isValid() const noexcept { return data_ != nullptr; }

    /// Stable identity used by caches: distinct for distinct names/files/categories.
    std::string_view key() const noexcept;
    std::size_t hash() const noexcept;

    friend bool operator==(const FontFamily& lhs, const FontFamily& rhs) noexcept {
        return lhs.key() == rhs.key();
    }

    friend bool operator!=(const FontFamily& lhs, const FontFamily& rhs) noexcept {
        return !(lhs == rhs);
    }

private:
    friend class detail::FontAccess;
    /// Immutable shared payload; the definition lives in the text module.
    std::shared_ptr<const detail::FamilyData> data_;
};

/// Preferred family followed by an ordered fallback chain.
class JEWEL_API FontFamilyList {
public:
    FontFamilyList() noexcept = default;
    FontFamilyList(std::initializer_list<FontFamily> families);

    /// Appends a fallback; invalid families are ignored.
    FontFamilyList& add(FontFamily family);
    /// Appends every family of `other`, keeping the existing order.
    FontFamilyList& append(const FontFamilyList& other);

    bool empty() const noexcept;
    std::size_t size() const noexcept;
    /// Front of the list, or an invalid family when empty.
    FontFamily primary() const noexcept;
    const FontFamily& at(std::size_t index) const;
    std::span<const FontFamily> families() const noexcept;

    /// Resolves every name; names that are not installed are skipped and logged,
    /// so one bad entry does not discard the rest of the chain.
    static Result<FontFamilyList> fromNames(std::initializer_list<std::string_view> familyNames);

    std::size_t hash() const noexcept;

    friend bool operator==(const FontFamilyList& lhs, const FontFamilyList& rhs) noexcept {
        return lhs.families_ == rhs.families_;
    }

    friend bool operator!=(const FontFamilyList& lhs, const FontFamilyList& rhs) noexcept {
        return !(lhs == rhs);
    }

private:
    std::vector<FontFamily> families_;
};

} // namespace jewel
