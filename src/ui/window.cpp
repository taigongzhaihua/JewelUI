#include <jewel/ui/layout.hpp>
#include <jewel/ui/window.hpp>

#include <cmath>
#include <platform/api/platform.hpp>
#include <utility>
#include <vector>

#include "ui/internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/render_service.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {

namespace {

std::uint32_t toPixels(float dip, float scale) {
    const float scaled = dip * (scale > 0.0f ? scale : 1.0f);
    return scaled <= 0.0f ? 0U : static_cast<std::uint32_t>(std::lround(scaled));
}

// The platform vocabulary and the public UI vocabulary are deliberately identical,
// so the router never needs a translation table.
static_assert(static_cast<int>(platform::PointerButton::X2) == static_cast<int>(PointerButton::X2));
static_assert(static_cast<int>(platform::Modifier::CapsLock) ==
              static_cast<int>(Modifier::CapsLock));
static_assert(static_cast<int>(platform::KeyCode::Unknown) == static_cast<int>(KeyCode::Unknown));
static_assert(static_cast<int>(platform::KeyCode::OemBackslash) ==
              static_cast<int>(KeyCode::OemBackslash));

PointerButton toButton(platform::PointerButton button) {
    return static_cast<PointerButton>(button);
}

Modifier toModifier(platform::Modifier modifier) {
    return static_cast<Modifier>(modifier);
}

KeyCode toKeyCode(platform::KeyCode code) {
    return static_cast<KeyCode>(code);
}

Point toPoint(platform::Point point) {
    return Point{point.x, point.y};
}

} // namespace

class Window::Impl {
public:
    explicit Impl(Window* owner, WindowOptions options)
        : owner_(owner), options_(std::move(options)), router_(*owner) {}

    /// Translates platform events into Window/registry/renderer actions. Lives on
    /// the UI thread with the window it belongs to.
    class Events final : public platform::IInputSink {
    public:
        explicit Events(Impl& owner) : owner_(owner) {}

        void onPointerEvent(const platform::PointerEvent& event) override {
            switch (event.action) {
            case platform::PointerAction::Down:
                owner_.router_.pointerDown(
                    toPoint(event.position), toButton(event.button), toModifier(event.modifiers));
                break;
            case platform::PointerAction::Up:
                owner_.router_.pointerUp(
                    toPoint(event.position), toButton(event.button), toModifier(event.modifiers));
                break;
            case platform::PointerAction::Move:
                owner_.router_.pointerMove(toPoint(event.position), toModifier(event.modifiers));
                break;
            case platform::PointerAction::Wheel:
                owner_.router_.pointerWheel(
                    toPoint(event.position), event.wheelDelta, toModifier(event.modifiers));
                break;
            case platform::PointerAction::Leave:
                // Hover is the router's own business; the platform only says the
                // pointer left the client area.
                owner_.router_.pointerLeave();
                break;
            case platform::PointerAction::Enter:
                return;
            }
            owner_.present();
        }

        void onKeyEvent(const platform::KeyEvent& event) override {
            if (event.action == platform::KeyAction::Down) {
                owner_.router_.keyDown(
                    toKeyCode(event.code), toModifier(event.modifiers), event.repeat);
            } else {
                owner_.router_.keyUp(toKeyCode(event.code), toModifier(event.modifiers));
            }
            owner_.present();
        }

        void onTextEvent(const platform::TextEvent& event) override {
            owner_.router_.textInput(event.text);
            owner_.present();
        }

        void onFocusEvent(const platform::FocusEvent& event) override {
            if (event.focused) {
                detail::setActiveWindow(owner_.owner_);
            } else if (detail::activeWindow() == owner_.owner_) {
                detail::setActiveWindow(nullptr);
                // Losing activation drops hover and capture; focus is logical and
                // survives a window switch.
                owner_.router_.reset();
            }
            owner_.present();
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
    /// Mounts the content as the window's single child; only meaningful once the
    /// window exists, because nothing can be laid out before that.
    void applyContent();
    /// Runs a synchronous layout pass for the current client size.
    void applyLayout();
    /// Paints the tree, builds the frame and hands it to the render thread. The
    /// call blocks until the frame is encoded, so `show()` can present before the
    /// window becomes visible.
    void present();

    Window* owner_ = nullptr;
    WindowOptions options_;
    detail::Reconciler reconciler_;
    LayoutEngine layout_;
    detail::SceneComposer composer_;
    /// Input routing for this window's tree; created before the native window so
    /// the first painted frame already has hover/capture/focus state.
    InputRouter router_;
    /// Content attached as a ready made widget rather than an element.
    Ref<Widget> contentView_;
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
    const auto created =
        services_->render->createSurface(*native,
                                         toPixels(client.width, native->dpiScale()),
                                         toPixels(client.height, native->dpiScale()));
    if (!created) {
        native->close();
        events_.reset();
        throw Error{created.error().code, created.error().message};
    }

    surface_ = *created;
    native_ = std::move(native);
    // The window is a control now: mark it loaded, give it the monitor's DPI and
    // mount the content before the first frame is presented.
    detail::WidgetAccess::setLoaded(*owner_, true);
    detail::WidgetAccess::setDpiScale(*owner_, native_->dpiScale());
    applyContent();
    // The first frame is already encoded at this point, so the window never
    // appears black while a frame is in flight.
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
    router_.reset();
    // Closing unmounts the content, so no widget keeps a loaded flag it can no
    // longer honour.
    detail::WidgetAccess::setChildren(*owner_, {});
    detail::WidgetAccess::setLoaded(*owner_, false);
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
    detail::WidgetAccess::setChildren(*owner_, {});
    detail::WidgetAccess::setLoaded(*owner_, false);
    router_.reset();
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
    detail::WidgetAccess::setDpiScale(*owner_, native_->dpiScale());
    services_->render->resizeSurface(surface_,
                                     toPixels(client.width, native_->dpiScale()),
                                     toPixels(client.height, native_->dpiScale()),
                                     native_->dpiScale());
    // A new client size (or DPI) changes the constraint of the root; the pass is
    // cheap where the measurement cache still matches.
    applyLayout();
}

void Window::Impl::applyLayout() {
    if (native_ == nullptr) {
        return;
    }
    const platform::Size client = native_->clientSize();
    layout_.layout(*owner_, Size{client.width, client.height}, native_->dpiScale());
    present();
}

void Window::Impl::present() {
    if (surface_ == 0 || native_ == nullptr || services_ == nullptr ||
        services_->render == nullptr) {
        return;
    }
    const platform::Size client = native_->clientSize();
    detail::SceneBuildOptions options;
    options.viewport = Size{client.width, client.height};
    options.dpiScale = native_->dpiScale();
    options.epoch = surface_;
    services_->render->renderOnce(surface_, composer_.build(*owner_, options));
}

void Window::Impl::applyContent() {
    if (native_ == nullptr) {
        return;
    }
    if (contentView_ != nullptr) {
        detail::WidgetAccess::setLoaded(*contentView_, true);
        std::vector<Ref<Widget>> children;
        children.push_back(contentView_);
        detail::WidgetAccess::setChildren(*owner_, std::move(children));
    } else {
        reconciler_.reconcileChild(owner_->content(), *owner_);
    }
    applyLayout();
}

Window::Window(WindowOptions options) : Window(std::move(options), Dispatcher::current()) {}

Window::Window(WindowOptions options, Dispatcher& dispatcher)
    : ContentControl(dispatcher), impl_(std::make_unique<Impl>(this, std::move(options))) {}

Window::~Window() {
    if (impl_ != nullptr) {
        impl_->close();
    }
}

Window& Window::show() {
    impl_->show();
    return *this;
}

void Window::hide() {
    impl_->hide();
}

void Window::close() {
    impl_->close();
}

bool Window::isVisible() const {
    return impl_->visible_;
}

bool Window::isClosed() const {
    return impl_->closed_;
}

bool Window::isActive() const {
    return detail::activeWindow() == this;
}

Window& Window::title(std::string value) {
    impl_->options_.title = value;
    if (impl_->native_ != nullptr) {
        impl_->native_->setTitle(value);
    }
    return *this;
}

const std::string& Window::title() const {
    return impl_->options_.title;
}

Window& Window::resize(float width, float height) {
    impl_->options_.width = width;
    impl_->options_.height = height;
    if (impl_->native_ != nullptr) {
        impl_->native_->setSize({width, height});
        impl_->publishViewport();
    }
    return *this;
}

float Window::width() const {
    return impl_->options_.width;
}

float Window::height() const {
    return impl_->options_.height;
}

Window& Window::content(Element value) {
    // One content channel at a time: an element replaces a directly attached view.
    impl_->contentView_.reset();
    ContentControl::content(std::move(value));
    impl_->applyContent();
    return *this;
}

const Element& Window::content() const {
    return ContentControl::content();
}

Window& Window::content(Ref<Widget> view) {
    ContentControl::content(Element{});
    impl_->contentView_ = std::move(view);
    impl_->applyContent();
    return *this;
}

TypeId Window::typeId() const noexcept {
    return typeIdOf<Window>();
}

} // namespace jewel
