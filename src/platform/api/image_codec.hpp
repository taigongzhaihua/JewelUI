#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include <jewel/core/result.hpp>

namespace jewel::platform {

/// Decoded image ready for upload: RGBA8, row major, tightly packed, straight
/// (non-premultiplied) alpha, sRGB encoded.
struct ImageData {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<std::uint8_t> rgba;
};

/// Image decoding stays behind this internal interface: the graphics layer never
/// sees WIC, libpng or any other OS type, so another platform only has to provide
/// its own implementation of these two functions.
Result<ImageData> decodeImageFromFile(std::string_view utf8Path);
Result<ImageData> decodeImageFromMemory(std::span<const std::byte> encoded);

} // namespace jewel::platform
