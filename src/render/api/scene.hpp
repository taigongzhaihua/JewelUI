#pragma once

#include <cstdint>

namespace jewel::render {

/// Linear RGBA colour; the backend encodes it for the swapchain format.
struct ClearColor {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;
};

/// Immutable per-frame description handed to the render thread. M0 only carries
/// a clear colour; batches, layers and clip state arrive with the renderer in M1.
struct SceneSnapshot {
    ClearColor clearColor{0.055f, 0.063f, 0.078f, 1.0f};
    /// Bumped on every resize/DPI/theme change so the backend can drop state that
    /// was derived from the previous viewport.
    std::uint64_t epoch = 0;
};

} // namespace jewel::render
