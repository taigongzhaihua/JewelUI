#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <memory>
#include <string>
#include <string_view>

#include <jewel/core/export.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/window_options.hpp>

namespace jewel {

class Application;

/// Native window plus its presentation. Constructing a Window only records the
/// configuration; show() creates the native window, the surface and the
/// swapchain, and starts presenting. Every method runs on the UI thread.
class JEWEL_API Window {
public:
    explicit Window(WindowOptions options = {});
    ~Window();

    Window(Window&&) noexcept;
    Window& operator=(Window&&) noexcept;

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    /// Creates and presents the window. Opens at the configured size; calling it
    /// again on a visible window simply re-shows it. Throws jewel::Error when the
    /// platform or renderer cannot create the window.
    Window& show();
    /// Hides the window but keeps the native window and GPU resources.
    void hide();
    /// Destroys the native window and its GPU resources. A closed window cannot
    /// be shown again.
    void close();

    bool isVisible() const;
    bool isClosed() const;
    bool isActive() const;

    Window& title(std::string value);
    const std::string& title() const;

    /// Client area in device-independent pixels. jewel::Size replaces the width()
    /// and height() pair once the geometry types land in S1.1.
    Window& resize(float width, float height);
    float width() const;
    float height() const;
    float dpiScale() const;

    Window& content(Element value);
    const Element& content() const;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel
