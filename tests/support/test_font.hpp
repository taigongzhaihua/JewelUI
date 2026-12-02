#pragma once

// Path of the system font the text and paint tests rasterize with, so glyph
// assertions sample real outlines instead of whichever face the platform picks.
// An empty result means the machine has no such font and the case should be
// skipped.

#include <filesystem>
#include <string>

namespace jewel::test {

inline std::string testFontPath() {
    const std::filesystem::path path = std::filesystem::path("C:/Windows/Fonts") / "segoeui.ttf";
    std::error_code error;
    if (!std::filesystem::exists(path, error)) {
        return {};
    }
    return path.string();
}

} // namespace jewel::test
