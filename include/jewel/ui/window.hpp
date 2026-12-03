#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/window_options.hpp>

#include <memory>
#include <string>
#include <string_view>

namespace jewel {

class Application;

/// Native window plus presentation, and a control in the widget tree.
///
/// A `Window` is the root of its own widget tree: it is a `ContentControl`, so it
/// owns visual properties, takes part in layout and hit testing, and hosts its
/// content — an element or a ready-made widget — as its single child once shown.
/// Constructing one only records the configuration; `show()` creates the native
/// window, the surface and the swapchain, mounts the content and starts presenting.
/// Every method runs on the UI thread.
///
/// `isVisible()` reports the native window; the widget level flag is
/// `Widget::isVisible()`/`Widget::visible()`, which hides the content without
/// hiding the window.
class JEWEL_API Window : public ContentControl {
public:
    /// Records the configuration. Needs a dispatcher on the calling thread, i.e. it
    /// must run inside `Application::run()` (typically from `onStart()`).
    explicit Window(WindowOptions options = {});
    /// Explicit dispatcher, for hosts that run their own UI loop.
    Window(WindowOptions options, Dispatcher& dispatcher);
    ~Window() override;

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

    /// True while the native window is on screen.
    bool isVisible() const;
    bool isClosed() const;
    bool isActive() const;

    Window& title(std::string value);
    const std::string& title() const;

    /// Client area in device-independent pixels.
    Window& resize(float width, float height);
    float width() const;
    float height() const;

    TypeId typeId() const noexcept override;

protected:
    /// The window mounts its content as soon as it has a surface, so it reacts to a
    /// content change right away instead of waiting for the next reconcile pass.
    void onContentChanged() override;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel
