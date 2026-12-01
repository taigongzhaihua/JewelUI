#pragma once

#include <cstdint>
#include <string>

#include <platform/api/window.hpp>

namespace jewel::render {

struct SwapchainDesc {
    /// Window to present into. The backend creates and destroys the native
    /// surface through this interface from the render thread, so the window must
    /// outlive the swapchain.
    platform::IWindow* window = nullptr;
    std::uint32_t width = 0;   // client area in pixels
    std::uint32_t height = 0;  // client area in pixels
    bool vsync = true;
};

struct SwapchainInfo {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t imageCount = 0;
    bool vsync = true;
    std::string format;  // human readable, for logs and diagnostics
};

/// Presentable image queue for one window. Owned and used by the render thread;
/// the UI thread only publishes sizes through requestResize().
class ISwapchain {
public:
    ISwapchain() = default;
    ISwapchain(const ISwapchain&) = delete;
    ISwapchain& operator=(const ISwapchain&) = delete;
    virtual ~ISwapchain() = default;

    virtual const SwapchainInfo& info() const = 0;

    /// Records a new size in pixels, applied before the next frame is acquired.
    /// Successive requests collapse to the latest one.
    virtual void requestResize(std::uint32_t width, std::uint32_t height) = 0;

    /// True while a resize request is pending, i.e. the presented images no
    /// longer match the window.
    virtual bool isResizePending() const = 0;
};

} // namespace jewel::render
