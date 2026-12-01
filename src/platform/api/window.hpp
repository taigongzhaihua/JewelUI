#pragma once

#include <string>
#include <string_view>

#include <platform/api/display.hpp>
#include <platform/api/input.hpp>
#include <platform/api/native_handle.hpp>

namespace jewel::platform {

enum class WindowMode { Normal, TitleBarless, Borderless, Popup, ToolWindow };

struct WindowDesc {
    std::string title = "JewelUI";
    Size size{960.0f, 640.0f};      // client area, DIP
    Size minSize{320.0f, 240.0f};   // client area, DIP
    WindowMode mode = WindowMode::Normal;
    bool resizable = true;
    bool centered = true;
    bool alwaysOnTop = false;
};

/// Platform window. Every method runs on the window's owning thread except
/// nativeHandle(), which only reads the handle for surface creation.
class IWindow {
public:
    IWindow() = default;
    IWindow(const IWindow&) = delete;
    IWindow& operator=(const IWindow&) = delete;
    virtual ~IWindow() = default;

    virtual NativeHandle nativeHandle() const = 0;

    virtual void show() = 0;
    virtual void hide() = 0;

    /// Destroys the window; the platform quits once the last one is gone.
    virtual void close() = 0;
    virtual bool isClosed() const = 0;

    virtual void setTitle(std::string_view title) = 0;
    virtual void setSize(Size size) = 0;
    virtual void setAlwaysOnTop(bool topmost) = 0;

    virtual Size size() const = 0;        // window rect, DIP
    virtual Size clientSize() const = 0;  // client rect, DIP
    virtual float dpiScale() const = 0;
    virtual DisplayInfo display() const = 0;

    /// The sink does not outlive the window unless cleared with nullptr.
    virtual void setInputSink(IInputSink* sink) = 0;

    /// Creates the native rendering surface for `instance` (a VkInstance for the
    /// Vulkan backend). Called by the render thread: it only reads the window
    /// handle and never changes window state. Returns an empty handle on failure.
    virtual NativeHandle createSurface(NativeHandle instance) = 0;
    virtual void destroySurface(NativeHandle surface) = 0;
};

} // namespace jewel::platform
