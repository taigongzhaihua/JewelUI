#pragma once

#include <jewel/core/result.hpp>
#include <render/api/scene.hpp>
#include <render/api/swapchain.hpp>

namespace jewel::render {

/// Records and submits a frame. The render thread owns the encoder; the UI
/// thread only publishes SceneSnapshot values and never calls into it.
class IFrameEncoder {
public:
    IFrameEncoder() = default;
    IFrameEncoder(const IFrameEncoder&) = delete;
    IFrameEncoder& operator=(const IFrameEncoder&) = delete;
    virtual ~IFrameEncoder() = default;

    /// Acquires the next swapchain image, paints `scene` and presents it.
    /// Applies a pending resize and rebuilds the swapchain as needed; returns
    /// ErrorCode::DeviceLost when the GPU is gone.
    virtual jewel::Result<void> encodeFrame(ISwapchain& target,
                                            const SceneSnapshot& scene) = 0;
};

} // namespace jewel::render
