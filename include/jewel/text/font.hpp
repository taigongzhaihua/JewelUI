#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/result.hpp>
#include <jewel/text/font_family.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace jewel {

namespace detail {
class FontAccess;
struct FontData;
} // namespace detail

/// How missing glyphs are filled in. The defaults describe what a UI framework
/// normally wants: fall back per run, and synthesize the styles a family lacks.
struct FontFallbackPolicy {
    /// Master switch; when false only the preferred family is used.
    bool enabled = true;
    /// Fall back per script/coverage run. False keeps one run for the whole text,
    /// which is only useful for diagnostics.
    bool perRun = true;
    /// Embolden when the family has no weight close enough to the request.
    bool allowSyntheticBold = true;
    /// Slant when the family has no italic or oblique face.
    bool allowSyntheticOblique = true;
    /// Prefer color (COLR/CPAL, CBDT) emoji faces over monochrome symbol fonts.
    bool preferColorEmoji = true;
    /// Last families tried when nothing else covers a character.
    FontFamilyList lastResort;
};

/// Immutable font description: family chain, size in DIP and the style axes.
///
/// The family list is the primary attribute: its first entry is preferred and the
/// rest is the explicit fallback order, tried before any global fallback. Every
/// `with*` call returns a new value and leaves the original untouched.
class JEWEL_API Font {
public:
    /// Invalid font: no family, size 0.
    Font() noexcept = default;

    static Font systemDefault(float size);
    static Font systemUI(float size);
    static Font fromFamily(FontFamily family, float size);
    static Font fromFamilies(FontFamilyList families, float size);

    // Family chain.
    Font withFamilies(FontFamilyList families) const;
    Font withPrimaryFamily(FontFamily family) const;
    Font withFallback(FontFamily family) const;
    Font withFallbacks(FontFamilyList families) const;

    // Style axes.
    Font withSize(float size) const;
    Font withWeight(FontWeight weight) const;
    Font withStyle(FontStyle style) const;
    Font withStretch(FontStretch stretch) const;
    Font withFeatures(std::span<const FontFeature> features) const;
    Font withVariations(std::span<const FontVariation> variations) const;
    /// `opsz` axis value; 0 means "follow size()".
    Font withOpticalSize(float value) const;
    /// Allows a synthesized bold. The engine still emboldens only when the family
    /// has no face at or above semibold, and the policy must allow it as well.
    Font withSyntheticBold(bool enabled) const;
    /// Allows a synthesized oblique for a family without italic or oblique faces.
    Font withSyntheticOblique(bool enabled) const;

    bool isValid() const noexcept;
    FontFamilyList families() const;
    FontFamily primaryFamily() const;
    /// Size in DIP. Multiplied by the DPI scale when a face is rasterized.
    float size() const noexcept;
    FontWeight weight() const noexcept;
    FontStyle style() const noexcept;
    FontStretch stretch() const noexcept;
    std::span<const FontFeature> features() const;
    std::span<const FontVariation> variations() const;
    float opticalSize() const noexcept;
    /// Whether synthesis is allowed for this font; see withSyntheticBold().
    bool syntheticBold() const noexcept;
    bool syntheticOblique() const noexcept;

    /// Content based identity: two fonts built the same way hash and compare equal.
    std::string_view key() const noexcept;
    std::size_t hash() const noexcept;

    friend bool operator==(const Font& lhs, const Font& rhs) noexcept {
        return lhs.key() == rhs.key();
    }

    friend bool operator!=(const Font& lhs, const Font& rhs) noexcept { return !(lhs == rhs); }

private:
    friend class detail::FontAccess;
    /// Immutable shared payload; the definition lives in the text module.
    std::shared_ptr<const detail::FontData> data_;
};

/// Process wide font registry: system font enumeration, explicit loads, caching
/// and the global fallback chains.
///
/// Every entry point is thread safe. Faces are cached per file, so loading the
/// same family from several threads opens one file and returns one face.
class JEWEL_API FontManager {
public:
    struct MissingGlyph {
        char32_t codepoint = 0;
        /// Four byte script tag of the codepoint, e.g. "Hani" or "Zsye".
        std::string script;
    };

    static FontManager& instance();

    FontManager(const FontManager&) = delete;
    FontManager& operator=(const FontManager&) = delete;
    ~FontManager();

    /// Loads a font file and returns a family named after the face inside it.
    Result<FontFamily> loadFromFile(std::string_view path, std::uint32_t faceIndex = 0);
    /// Registers a font from memory. The bytes are copied, so the caller may reuse
    /// the buffer immediately.
    Result<FontFamily> loadFromMemory(std::span<const std::byte> data, std::uint32_t faceIndex = 0);
    /// Installed family, case insensitive and alias aware.
    Result<FontFamily> findFamily(std::string_view familyName);

    /// The platform's UI chain: preferred UI face followed by the fallbacks a UI
    /// needs for CJK and symbols.
    FontFamilyList systemUIFamilies();
    /// Global chain for a script tag ("Latn", "Hani", "Zsye", ...). Returns the
    /// configured chain, or the built-in default when none was set.
    FontFamilyList defaultFallback(std::string_view scriptTag);
    /// Overrides the chain used for `scriptTag`.
    void setFallbackChain(std::string_view scriptTag, FontFamilyList families);
    /// Replaces the chain consulted after the per-font families and before the
    /// script chains.
    void setGlobalFallback(FontFamilyList families);

    FontFallbackPolicy fallbackPolicy() const;
    void setFallbackPolicy(FontFallbackPolicy policy);

    /// Codepoints of `utf8` that no family in `font` (or in the fallback chains)
    /// can render. Debugging aid for tofu reports; empty when everything is covered.
    std::vector<MissingGlyph> missingGlyphs(const Font& font, std::string_view utf8) const;

    /// Installed family names, sorted. Expensive: meant for font pickers.
    std::vector<std::string> installedFamilies() const;

    /// Drops every cached font blob and face. Fallback chains survive.
    void clearCache();

private:
    FontManager();
};

} // namespace jewel
