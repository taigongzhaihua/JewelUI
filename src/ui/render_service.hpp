#pragma once

#include <jewel/core/result.hpp>

#include <cstdint>
#include <memory>
#include <render/api/render_device.hpp>
#include <render/api/scene.hpp>
#include <string>

namespace jewel {

namespace platform {
class IWindow;
} // namespace platform

namespace detail {

/// Owns the render thread: device creation, one swapchain per window and the
/// frame loop. Methods are called from the UI thread; the ones returning a value
/// block until the render thread has answered.
class RenderService {
public:
    RenderService();
    ~RenderService();

    RenderService(const RenderService&) = delete;
    RenderService& operator=(const RenderService&) = delete;

    Result<void> start(const render::DeviceDesc& desc);
    void stop();

    Result<std::uint64_t>
    createSurface(platform::IWindow& window, std::uint32_t width, std::uint32_t height);
    void destroySurface(std::uint64_t surface);
    /// Encodes `scene` for the surface right away and keeps it as the surface's
    /// latest frame, so a window can appear already painted. Blocks until the
    /// render thread finished the frame.
    void renderOnce(std::uint64_t surface, const render::SceneSnapshot& scene);
    /// Replaces the stored scene without waiting for a frame; the periodic loop
    /// presents it on the next tick.
    void submitScene(std::uint64_t surface, const render::SceneSnapshot& scene);
    /// `width`/`height` are device pixels; `dpiScale` refreshes the scene space so
    /// moving the window to another monitor keeps DIP coordinates correct.
    void
    resizeSurface(std::uint64_t surface, std::uint32_t width, std::uint32_t height, float dpiScale);
    void setClearColor(std::uint64_t surface, render::ClearColor color);

    /// Adapter name, empty until the first surface created the logical device.
    std::string deviceName() const;
    /// Validation errors the backend reported; diagnostics and tests only.
    std::uint32_t validationErrorCount() const;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace detail
} // namespace jewel
