#pragma once

#include <jewel/text/font_family.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace jewel::detail {

class FontFace;

/// Style axes advertised by a face, normally read from its OS/2 table.
struct FaceStyleInfo {
    std::uint16_t weight = 400;
    std::uint16_t width = 5;
    bool italic = false;
    bool oblique = false;

    friend bool operator==(const FaceStyleInfo& lhs, const FaceStyleInfo& rhs) noexcept {
        return lhs.weight == rhs.weight && lhs.width == rhs.width && lhs.italic == rhs.italic &&
               lhs.oblique == rhs.oblique;
    }
};

/// One face file of a family. The style axes are read from the face itself when it
/// is opened, so no platform hint is stored here: every face of a family is opened
/// anyway to answer coverage questions, and the OS/2 table is authoritative.
struct FamilyFace {
    /// Blob cache key: the file path for installed fonts, a content hash for
    /// fonts registered from memory.
    std::string blobKey;
    /// Empty for fonts registered from memory.
    std::string path;
    std::uint32_t faceIndex = 0;
};

/// A face chosen for a font request, plus the synthesis a renderer has to apply.
struct ResolvedFace {
    std::shared_ptr<FontFace> face;
    FontFamily family;
    FaceStyleInfo style;
    bool syntheticBold = false;
    bool syntheticOblique = false;

    explicit operator bool() const noexcept { return face != nullptr; }
};

inline std::size_t hashCombine(std::size_t seed, std::size_t value) noexcept {
    // 64 bit finalizer from SplitMix64; stable across runs, which the golden tests
    // rely on when they print layout caches.
    seed ^= value + static_cast<std::size_t>(0x9E3779B97F4A7C15ULL) + (seed << 6) + (seed >> 2);
    return seed;
}

} // namespace jewel::detail
