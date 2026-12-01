#pragma once

#include <mutex>

namespace jewel::detail {

/// Shared by the shaper and the rasterizer. HarfBuzz drives FreeType through the
/// hb-ft bridge, so shaping a run loads glyphs on the same FT_Face that
/// rasterization mutates; one process wide lock keeps those uses apart until the
/// text stack gets per-face workers.
inline std::mutex& faceMutex() {
    static std::mutex mutex;
    return mutex;
}

} // namespace jewel::detail
