#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include <jewel/core/export.hpp>
#include <jewel/core/result.hpp>
#include <jewel/graphics/geometry.hpp>

namespace jewel {

/// Immutable decoded bitmap: tightly packed RGBA8, row major. Copies share the
/// pixels; equality is identity of that shared buffer, which is what texture
/// caches want as a key.
class JEWEL_API Bitmap {
public:
    Bitmap() noexcept = default;

    /// Copies `rgba` (width * height * 4 bytes). Returns an empty bitmap when the
    /// size does not match the buffer.
    static Bitmap fromPixels(Size pixelSize, std::span<const std::uint8_t> rgba,
                             bool premultiplied = false);

    /// Decodes through the platform's imaging API (WIC on Windows), which stays
    /// behind an internal interface so other platforms plug in their own decoder.
    /// Formats: whatever WIC supports - PNG, JPEG, BMP, GIF (first frame), TIFF,
    /// and WebP when the codec is installed.
    static Result<Bitmap> loadFromFile(std::string_view path);
    static Result<Bitmap> decode(std::span<const std::byte> encoded);

    bool isEmpty() const noexcept { return data_ == nullptr; }
    Size pixelSize() const noexcept;
    bool isPremultiplied() const noexcept;
    std::span<const std::uint8_t> pixels() const noexcept;

    friend bool operator==(const Bitmap& lhs, const Bitmap& rhs) noexcept {
        return lhs.data_ == rhs.data_;
    }

    /// Identity hash, matching the equality above.
    std::size_t hash() const noexcept;

private:
    struct Data;
    std::shared_ptr<const Data> data_;
};

} // namespace jewel
