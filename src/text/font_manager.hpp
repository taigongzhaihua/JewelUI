#pragma once

// Engine side of the text stack: blob and face caches plus the fallback chains.
// The public FontManager is a thin facade over this class.

#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <platform/api/font_database.hpp>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "text/fallback.hpp"
#include "text/font_data.hpp"
#include "text/font_types.hpp"

namespace jewel::detail {

/// Owns every opened font. All entry points lock, so the engine can be used from
/// the UI thread and from layout workers at the same time; FT_Face itself stays
/// single threaded, which is why handles are cached and shared, never copied.
class TextEngine final : public FontResolver {
public:
    static TextEngine& instance();

    TextEngine(const TextEngine&) = delete;
    TextEngine& operator=(const TextEngine&) = delete;

    Result<FontFamily> familyFromName(std::string_view familyName);
    Result<FontFamily> familyFromFile(std::string_view path, std::uint32_t faceIndex);
    Result<FontFamily> familyFromMemory(std::span<const std::byte> data, std::uint32_t faceIndex);
    FontFamily genericFamily(GenericFamily kind);

    FontFamilyList systemUIFamilies();
    FontFamilyList globalFallback();
    FontFamilyList defaultFallback(std::string_view scriptTag);
    void setFallbackChain(std::string_view scriptTag, FontFamilyList families);
    void setGlobalFallback(FontFamilyList families);

    FontFallbackPolicy policy();
    void setPolicy(FontFallbackPolicy policy);

    /// Itemization options that consult this engine's policy and chains, so text
    /// layout and the missing glyph report behave the same way.
    ItemizeOptions itemizeOptions();

    std::vector<std::string> installedFamilies();
    void clearCache();

    /// Cached face for one file/collection entry.
    Result<std::shared_ptr<FontFace>> faceFor(const FamilyFace& descriptor);

    // FontResolver.
    bool covers(const FontFamily& family, char32_t codepoint) override;
    bool providesColorEmoji(const FontFamily& family, const Font& font) override;
    ResolvedFace matchFace(const FontFamily& family, const Font& font) override;

private:
    TextEngine();
    ~TextEngine() override;

    /// Loads (once) and returns the bytes of a font file.
    Result<std::shared_ptr<const std::vector<std::byte>>> blobForFile(const std::string& key,
                                                                      const std::string& path);
    /// Loads (once) and returns a face; `key` is the cache identity.
    Result<std::shared_ptr<FontFace>> faceForKey(const std::string& key,
                                                 std::shared_ptr<const std::vector<std::byte>> blob,
                                                 std::uint32_t faceIndex,
                                                 std::string_view name);
    /// Every face of a family that opens successfully, in preference order.
    std::vector<std::shared_ptr<FontFace>> facesOf(const FontFamily& family);
    /// Built in chain for a script, used when no override was installed.
    FontFamilyList builtinFallback(const std::string& scriptTag);
    /// Families resolved from a platform role (CJK, emoji, ...), best first.
    FontFamilyList roleFamilies(platform::FontRole role);

    std::mutex mutex_;
    std::unordered_map<std::string, std::shared_ptr<const std::vector<std::byte>>> blobs_;
    std::unordered_map<std::string, std::shared_ptr<FontFace>> faces_;
    std::unordered_map<std::string, FontFamilyList> scriptChains_;
    FontFamilyList globalFallback_;
    FontFallbackPolicy policy_;
};

/// Cache identity of a face, so a file opened for two families is stored once.
std::string fileBlobKey(std::string_view path);
std::string memoryBlobKey(std::size_t size, std::uint64_t hash);
/// 64 bit FNV-1a, used to identity in-memory fonts.
std::uint64_t hashBytes(std::span<const std::byte> bytes) noexcept;

/// Best face of `family` for `font`, or null when none of its faces loads.
std::shared_ptr<FontFace> openFace(const FontFamily& family, const Font& font);
/// Glyph index of `codepoint` in `face`, or 0 when the face does not map it.
std::uint32_t glyphIndexFor(const std::shared_ptr<FontFace>& face, char32_t codepoint);

} // namespace jewel::detail
