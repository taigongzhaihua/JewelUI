#pragma once

#include <cstdint>
#include <span>

#include <jewel/core/result.hpp>
#include <render/api/render_device.hpp>

namespace jewel {

class Window;

namespace platform {
class IPlatform;
class IWindow;
} // namespace platform

namespace detail {

class RenderService;

/// Per-run glue handed to Windows: the platform backend and the render thread.
/// Valid only while Application::run() is executing.
struct HostServices {
    platform::IPlatform* platform = nullptr;
    RenderService* render = nullptr;
};

HostServices* hostServices();
void setHostServices(HostServices* services);

/// Window registry. UI thread only; order is creation order.
void registerWindow(Window& window);
void unregisterWindow(Window& window);
std::span<Window* const> openWindows();
Window* activeWindow();
void setActiveWindow(Window* window);
/// Called after a window closed so the Application can exit when the last one is
/// gone (ApplicationOptions::exitWhenLastWindowClosed).
void notifyWindowClosed();

} // namespace detail
} // namespace jewel
