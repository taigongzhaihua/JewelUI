#include <jewel/ui/window.hpp>

#include "ui/internal.hpp"
#include "ui/render_service.hpp"

#include <platform/api/platform.hpp>

#include <cmath>
#include <utility>

namespace jewel {

namespace {

std::uint32_t toPixels(float dip, float scale) {
    const float scaled = dip * (scale > 0.0f ? scale : 1.0f);
    return scaled <= 0.0f ? 0U : static_cast<std::uint32_t>(std::lround(scaled));
}

} // namespace

class Window::Impl {
public:
    explicit Impl(Window* owner, WindowOptions options)
        : owner_(owner), options_(std::move(options)) {}

    /// Translates platform events into Window/registry/renderer actions. Lives on
    /// the UI thread with the window it belongs to.
    class Events final : public platform::IInputSink {
    public:
        explicit Events(Impl& owner) : owner_(owner) {}

        void onPointerEvent(const platform::PointerEvent&) override {}
        void onKeyEvent(const platform::KeyEvent&) override {}
        void onTextEvent(const platform::TextEvent&) override {}

        void onFocusEvent(const platform::FocusEvent& event) override {
            if (event.focused) {
                detail::setActiveWindow(owner_.owner_);
            } else if (detail::activeWindow() == owner_.owner_) {
                detail::setActiveWindow(nullptr);
            }
        }

        void onDpiChanged(float) override { owner_.publishViewport(); }
        void onResized(platform::Size) override { owner_.publishViewport(); }
        void onCloseRequested() override { owner_.handleCloseRequested(); }

    private:
        Impl& owner_;
    };

    void show();
    void hide();
    void close();
    void handleCloseRequested();
    void publishViewport();

    Window* owner_ = nullptr;
    WindowOptions options_;
    std::unique_ptr<platform::IWindow> native_;
    std::unique_ptr<Events> events_;
    detail::HostServices* services_ = nullptr;
    std::uint64_t surface_ = 0;
    bool visible_ = false;
    bool closed_ = false;
};

void Window::Impl::show() {
    if (closed_) {
        throw Error{ErrorCode::InvalidHandle, "a closed window cannot be shown again"};
    }
    if (native_ != nullptr) {
        native_->show();
        visible_ = true;
        detail::setActiveWindow(owner_);
        return;
    }

    services_ = detail::hostServices();
    if (services_ == nullptr || services_->platform == nullptr || services_->render == nullptr) {
        throw Error{ErrorCode::Internal, "Window::show() requires a running Application"};
    }

    platform::WindowDesc desc;
    desc.title = options_.title;
    desc.size = {options_.width, options_.height};
    desc.minSize = {options_.minWidth, options_.minHeight};
    desc.resizable = options_.resizable;
    desc.centered = options_.centered;

    std::unique_ptr<platform::IWindow> native = services_->platform->createWindow(desc);
    if (!native) {
        throw Error{ErrorCode::Internal, "the platform could not create the window"};
    }

    events_ = std::make_unique<Events>(*this);
    native->setInputSink(events_.get());

    const platform::Size client = native->clientSize();
    const auto created = services_->render->createSurface(
        *native, toPixels(client.width, native->dpiScale()),
        toPixels(client.height, native->dpiScale()));
    if (!created) {
        native->close();
        events_.reset();
        throw Error{created.error().code, created.error().message};
    }

    surface_ = *created;
    native_ = std::move(native);
    // Present one frame before the window becomes visible so it never appears
    // black while the first frame is in flight.
    services_->render->renderOnce(surface_);
    native_->show();
    visible_ = true;
    detail::registerWindow(*owner_);
    detail::setActiveWindow(owner_);
}

void Window::Impl::hide() {
    if (native_ != nullptr) {
        native_->hide();
    }
    visible_ = false;
}

void Window::Impl::close() {
    if (closed_) {
        return;
    }
    closed_ = true;
    visible_ = false;
    detail::unregisterWindow(*owner_);
    if (surface_ != 0) {
        if (services_ != nullptr && services_->render != nullptr) {
            services_->render->destroySurface(surface_);
        }
        surface_ = 0;
    }
    if (native_ != nullptr) {
        native_->setInputSink(nullptr);
        native_->close();
        native_.reset();
    }
    events_.reset();
    services_ = nullptr;
    detail::notifyWindowClosed();
}

void Window::Impl::handleCloseRequested() {
    // The platform destroys the native window right after this callback, so only
    // the bookkeeping and GPU resources are released here.
    if (closed_) {
        return;
    }
    closed_ = true;
    visible_ = false;
    detail::unregisterWindow(*owner_);
    if (surface_ != 0) {
        if (services_ != nullptr && services_->render != nullptr) {
            services_->render->destroySurface(surface_);
        }
        surface_ = 0;
    }
    detail::notifyWindowClosed();
}

void Window::Impl::publishViewport() {
    if (surface_ == 0 || native_ == nullptr || services_ == nullptr ||
        services_->render == nullptr) {
        return;
    }
    const platform::Size client = native_->clientSize();
    options_.width = client.width;
    options_.height = client.height;
    services_->render->resizeSurface(surface_, toPixels(client.width, native_->dpiScale()),
                                     toPixels(client.height, native_->dpiScale()),
                                     native_->dpiScale());
}

Window::Window(WindowOptions options)
    : impl_(std::make_unique<Impl>(this, std::move(options))) {}

Window::~Window() {
    if (impl_ != nullptr) {
        impl_->close();
    }
}

Window::Window(Window&& other) noexcept = default;

Window& Window::operator=(Window&& other) noexcept {
    if (this != &other) {
        if (impl_ != nullptr) {
            impl_->close();
        }
        impl_ = std::move(other.impl_);
        if (impl_ != nullptr) {
            impl_->owner_ = this;
        }
    }
    return *this;
}

Window& Window::show() {
    impl_->show();
    return *this;
}

void Window::hide() { impl_->hide(); }

void Window::close() { impl_->close(); }

bool Window::isVisible() const { return impl_->visible_; }

bool Window::isClosed() const { return impl_->closed_; }

bool Window::isActive() const { return detail::activeWindow() == this; }

Window& Window::title(std::string value) {
    impl_->options_.title = value;
    if (impl_->native_ != nullptr) {
        impl_->native_->setTitle(value);
    }
    return *this;
}

const std::string& Window::title() const { return impl_->options_.title; }

Window& Window::resize(float width, float height) {
    impl_->options_.width = width;
    impl_->options_.height = height;
    if (impl_->native_ != nullptr) {
        impl_->native_->setSize({width, height});
        impl_->publishViewport();
    }
    return *this;
}

float Window::width() const { return impl_->options_.width; }

float Window::height() const { return impl_->options_.height; }

float Window::dpiScale() const {
    return impl_->native_ != nullptr ? impl_->native_->dpiScale() : 1.0f;
}

Window& Window::content(Element value) {
    impl_->options_.content = std::move(value);
    return *this;
}

const Element& Window::content() const { return impl_->options_.content; }

} // namespace jewel
