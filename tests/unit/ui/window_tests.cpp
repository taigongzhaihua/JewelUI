#include <jewel/ui/application.hpp>
#include <jewel/ui/component.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/window.hpp>

#include <catch_amalgamated.hpp>
#include <memory>
#include <string>
#include <type_traits>

#include "support/ui_probes.hpp"
#include "ui/element_internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/widget_factory.hpp"
#include "ui/widget_internal.hpp"

using jewel::Application;
using jewel::ApplicationOptions;
using jewel::CommandLine;
using jewel::ContentControl;
using jewel::Control;
using jewel::ControlTemplate;
using jewel::Dispatcher;
using jewel::DispatcherObject;
using jewel::Element;
using jewel::Ref;
using jewel::TypeId;
using jewel::WeakRef;
using jewel::Widget;
using jewel::Window;
using jewel::WindowOptions;
using jewel::detail::ElementAccess;
using jewel::detail::WidgetFactoryRegistry;

namespace {

// A window is a control, not a plain native-window wrapper: these are the
// invariants the rest of the framework relies on.
static_assert(std::is_base_of_v<ContentControl, Window>, "Window must be a ContentControl");
static_assert(std::is_base_of_v<Control, Window>, "Window must be a Control");
static_assert(std::is_base_of_v<Widget, Window>, "Window must be a Widget");
static_assert(std::is_base_of_v<DispatcherObject, Window>, "Window must stay on the UI thread");
static_assert(!std::is_copy_constructible_v<Window>, "windows are ref counted");
static_assert(!std::is_move_constructible_v<Window>, "windows are ref counted");

/// Minimal widget used as window content while the real control library is not
/// there yet.
class ContentProbe : public Widget {
public:
    explicit ContentProbe(Dispatcher& dispatcher) : Widget(dispatcher) {}

    static TypeId typeTag() noexcept { return typeIdOf<ContentProbe>(); }

    TypeId typeId() const noexcept override { return typeTag(); }
};

struct WindowContentProbe final : Application {
    static inline bool checked = false;
    static inline bool rendererUnavailable = false;

protected:
    void onConfigure(CommandLine&, ApplicationOptions& options) override {
        options.logLevel = jewel::LogLevel::Error;
    }

    void onStart() override {
        jewel::detail::defaultWidgetRegistry().add<ContentProbe>(ContentProbe::typeTag(),
                                                                 "ContentProbe");
        window_ = Ref<Window>(new Window(WindowOptions{}));
        // Before show() the window is a control but not loaded.
        checked = !window_->isLoaded() && window_->children().empty();

        window_->content(ElementAccess::make(ContentProbe::typeTag(), "root", 0, {}, nullptr));
        try {
            window_->show();
            checked = checked && window_->isVisible() && window_->isLoaded() &&
                      window_->children().size() == 1 &&
                      window_->children()[0]->typeId() == ContentProbe::typeTag() &&
                      window_->children()[0]->parent() == window_.get();
            // Showing the window also runs the first layout pass: the content is
            // stretched over the client area.
            if (!window_->children().empty()) {
                const jewel::Rect windowBounds = window_->layoutBounds();
                const jewel::Rect contentBounds = window_->children()[0]->layoutBounds();
                checked = checked && windowBounds.width > 0.0f &&
                          contentBounds.width == windowBounds.width &&
                          contentBounds.height == windowBounds.height;
            }
        } catch (const std::exception&) {
            rendererUnavailable = true;
        }
        window_->close();
        Application::current().requestExit(0);
    }

private:
    Ref<Window> window_;
};

} // namespace

TEST_CASE("A window is a control in the widget tree", "[window]") {
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));

    // Widget identity and properties are available on a window.
    CHECK(window->typeId() != TypeId{});
    // Window::isVisible() reports the native window; the widget flag is inherited.
    CHECK_FALSE(window->isVisible());
    CHECK(static_cast<const Widget&>(*window).isVisible());
    CHECK_FALSE(window->isLoaded());

    const auto visual = window->visualVersion();
    window->opacity(0.5f);
    CHECK(window->opacity() == 0.5f);
    CHECK(window->visualVersion() == visual + 1);

    const auto measure = window->measureVersion();
    window->padding(jewel::Thickness::all(8.0f));
    CHECK(window->measureVersion() == measure + 1);

    // It takes part in the layout protocol like any other control.
    jewel::detail::measureWidget(*window, jewel::Size{200.0f, 100.0f});
    jewel::detail::arrangeWidget(*window, jewel::Rect{0.0f, 0.0f, 200.0f, 100.0f});
    CHECK(window->layoutBounds() == (jewel::Rect{0.0f, 0.0f, 200.0f, 100.0f}));
    CHECK(window->hitTest({10.0f, 10.0f}).target.get() == window.get());
    CHECK_FALSE(window->hitTest({500.0f, 500.0f}).inside);
}

TEST_CASE("Window content goes through the ContentControl API", "[window]") {
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));

    CHECK_FALSE(window->content().isValid());
    auto* asContentControl = static_cast<ContentControl*>(window.get());
    REQUIRE(asContentControl != nullptr);
    CHECK_FALSE(asContentControl->content().isValid());

    window->content(ElementAccess::make(ContentProbe::typeTag(), "body", 0, {}, nullptr));
    CHECK(window->content().isValid());
    CHECK(window->content().key() == "body");
    // Content is an element until the window is shown; nothing is mounted yet.
    CHECK(window->children().empty());

    window->contentTemplate(ControlTemplate{window->content()});
    CHECK(window->contentTemplate().isValid());

    // The widget channel is the base class's as well: it stores the view and clears the
    // element, and mounting still waits for the native window.
    Ref<jewel::test::FixedSizeWidget> view(
        new jewel::test::FixedSizeWidget(dispatcher, jewel::Size{10.0f, 10.0f}));
    window->content(view);
    CHECK(window->contentView().get() == view.get());
    CHECK_FALSE(window->content().isValid());
    CHECK(window->children().empty());
}

TEST_CASE("Windows are reference counted", "[window]") {
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    const WeakRef<Window> weak(window);

    CHECK(window->refCount() == 1);
    CHECK_FALSE(weak.expired());
    window = nullptr;
    CHECK(weak.expired());
}

TEST_CASE("Showing a window mounts its content", "[window]") {
    WindowContentProbe::checked = false;
    WindowContentProbe::rendererUnavailable = false;

    const int code = Application::run<WindowContentProbe>();
    if (WindowContentProbe::rendererUnavailable) {
        SKIP("no renderer available");
    }
    CHECK(code == 0);
    CHECK(WindowContentProbe::checked);
}

namespace {

/// Shows a window whose content is a ready made widget rather than an element.
struct WindowViewProbe final : Application {
    static inline bool checked = false;
    static inline bool rendererUnavailable = false;

protected:
    void onConfigure(CommandLine&, ApplicationOptions& options) override {
        options.logLevel = jewel::LogLevel::Error;
    }

    void onStart() override {
        view_ = Ref<ContentProbe>(new ContentProbe(Dispatcher::current()));
        window_ = Ref<Window>(new Window(WindowOptions{}));
        window_->content(view_);
        // A view is not mounted before the native window exists.
        checked =
            !window_->content().isValid() && window_->children().empty() && !view_->isLoaded();
        try {
            window_->show();
            checked = checked && window_->children().size() == 1 &&
                      window_->children()[0].get() == view_.get() &&
                      view_->parent() == window_.get() && view_->isLoaded() &&
                      view_->layoutBounds().width == window_->layoutBounds().width &&
                      view_->layoutBounds().height == window_->layoutBounds().height;
            // Clearing the content unmounts the view and drops its parent link.
            window_->content(Element{});
            checked = checked && window_->children().empty() && view_->parent() == nullptr &&
                      !view_->isLoaded();
        } catch (const std::exception&) {
            rendererUnavailable = true;
        }
        window_->close();
        Application::current().requestExit(0);
    }

private:
    Ref<ContentProbe> view_;
    Ref<Window> window_;
};

} // namespace

TEST_CASE("A window hosts a ready made widget", "[window]") {
    WindowViewProbe::checked = false;
    WindowViewProbe::rendererUnavailable = false;

    const int code = Application::run<WindowViewProbe>();
    if (WindowViewProbe::rendererUnavailable) {
        SKIP("no renderer available");
    }
    CHECK(code == 0);
    CHECK(WindowViewProbe::checked);
}
