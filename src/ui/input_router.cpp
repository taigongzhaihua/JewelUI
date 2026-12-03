#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

#include "ui/hit_test.hpp"
#include "ui/input_internal.hpp"

namespace jewel {

class InputRouter::Impl {
public:
    Impl(InputRouter& owner, Widget& root) : owner_(&owner), root_(&root), focus_(root) {
        detail::InputAccess::setRouter(root, &owner);
    }

    ~Impl() {
        if (root_ != nullptr && detail::InputAccess::router(*root_) == owner_) {
            detail::InputAccess::setRouter(*root_, nullptr);
        }
    }

    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;

    Widget* hovered() const {
        if (hovered_.expired()) {
            return nullptr;
        }
        Widget* widget = hoveredRaw_;
        return detail::widgetPath(*root_, *widget).empty() ? nullptr : widget;
    }

    Widget* captured() const {
        if (captured_.expired()) {
            return nullptr;
        }
        Widget* widget = capturedRaw_;
        return detail::widgetPath(*root_, *widget).empty() ? nullptr : widget;
    }

    void capture(Widget& widget) {
        if (detail::widgetPath(*root_, widget).empty()) {
            return;
        }
        detail::invalidateInteraction(capturedRaw_);
        captured_ = detail::acquireWidget(&widget);
        capturedRaw_ = &widget;
        detail::invalidateInteraction(capturedRaw_);
    }

    void releaseCapture(const Widget& widget) {
        if (capturedRaw_ != &widget) {
            return;
        }
        Widget* released = capturedRaw_;
        captured_.reset();
        capturedRaw_ = nullptr;
        detail::invalidateInteraction(released);
    }

    /// Routes one pointer event along `path`, filling in the local position of each
    /// widget as the route descends.
    void deliver(const std::vector<detail::HitPathEntry>& path, PointerEventArgs args) {
        if (path.empty()) {
            return;
        }
        std::vector<Ref<Widget>> widgets;
        std::vector<Point> points;
        widgets.reserve(path.size());
        points.reserve(path.size());
        for (const detail::HitPathEntry& entry : path) {
            widgets.push_back(entry.widget);
            points.push_back(entry.localPoint);
        }
        detail::routeAlong(
            widgets, args, [&points](Widget& node, std::size_t index, PointerEventArgs& event) {
                event.position = points[index];
                detail::InputAccess::dispatchPointer(node, event);
            });
    }

    /// Updates the hovered widget and, when `sendTransitions` is set, sends the
    /// Leave/Enter pair. A press updates the state silently: the pointer had to be
    /// over the target already, and the move that brought it there reported it.
    std::vector<detail::HitPathEntry> updateHover(Point windowPosition,
                                                  Modifier modifiers,
                                                  PointerDevice device,
                                                  std::uint32_t pointerId,
                                                  bool sendTransitions) {
        std::vector<detail::HitPathEntry> path = detail::hitTestPath(*root_, windowPosition);
        Widget* target = path.empty() ? nullptr : path.back().widget.get();
        if (target == hovered() && !hovered_.expired()) {
            return path;
        }

        if (sendTransitions) {
            if (Ref<Widget> previous = hovered_.expired() ? Ref<Widget>{} : hovered_.lock()) {
                PointerEventArgs leave;
                leave.device = device;
                leave.action = PointerAction::Leave;
                leave.modifiers = modifiers;
                leave.pointerId = pointerId;
                leave.windowPosition = windowPosition;
                deliver(detail::resolvePath(*root_, *previous, windowPosition), leave);
            }
        }
        detail::invalidateInteraction(hoveredRaw_);
        hovered_ = detail::acquireWidget(target);
        hoveredRaw_ = target;
        detail::invalidateInteraction(hoveredRaw_);
        if (sendTransitions && !path.empty()) {
            PointerEventArgs enter;
            enter.device = device;
            enter.action = PointerAction::Enter;
            enter.modifiers = modifiers;
            enter.pointerId = pointerId;
            enter.windowPosition = windowPosition;
            deliver(path, enter);
        }
        return path;
    }

    void pointerDown(Point windowPosition,
                     PointerButton button,
                     Modifier modifiers,
                     PointerDevice device,
                     std::uint32_t pointerId) {
        lastPointer_ = windowPosition;
        const std::vector<detail::HitPathEntry> path =
            updateHover(windowPosition, modifiers, device, pointerId, false);
        if (path.empty()) {
            return;
        }
        // Clicking a focusable control focuses it, like every desktop toolkit.
        for (auto entry = path.rbegin(); entry != path.rend(); ++entry) {
            if (detail::InputAccess::isFocusable(*entry->widget)) {
                focus_.focus(*entry->widget);
                break;
            }
        }
        capture(*path.back().widget);
        PointerEventArgs args;
        args.device = device;
        args.action = PointerAction::Down;
        args.button = button;
        args.modifiers = modifiers;
        args.pointerId = pointerId;
        args.windowPosition = windowPosition;
        deliver(path, args);
    }

    void pointerUp(Point windowPosition,
                   PointerButton button,
                   Modifier modifiers,
                   PointerDevice device,
                   std::uint32_t pointerId) {
        lastPointer_ = windowPosition;
        Ref<Widget> capture = captured_.expired() ? Ref<Widget>{} : captured_.lock();
        const std::vector<detail::HitPathEntry> path =
            capture ? detail::resolvePath(*root_, *capture, windowPosition)
                    : detail::hitTestPath(*root_, windowPosition);
        if (!path.empty()) {
            PointerEventArgs args;
            args.device = device;
            args.action = PointerAction::Up;
            args.button = button;
            args.modifiers = modifiers;
            args.pointerId = pointerId;
            args.windowPosition = windowPosition;
            deliver(path, args);
        }
        if (capture) {
            releaseCapture(*capture);
        }
        updateHover(windowPosition, modifiers, device, pointerId, true);
    }

    void pointerMove(Point windowPosition,
                     Modifier modifiers,
                     PointerDevice device,
                     std::uint32_t pointerId) {
        lastPointer_ = windowPosition;
        // While captured the pointer reports to the capture target only; hover is
        // frozen until the button is released.
        if (Ref<Widget> capture = captured_.expired() ? Ref<Widget>{} : captured_.lock()) {
            PointerEventArgs args;
            args.device = device;
            args.action = PointerAction::Move;
            args.modifiers = modifiers;
            args.pointerId = pointerId;
            args.windowPosition = windowPosition;
            deliver(detail::resolvePath(*root_, *capture, windowPosition), args);
            return;
        }
        const std::vector<detail::HitPathEntry> path =
            updateHover(windowPosition, modifiers, device, pointerId, true);
        if (path.empty()) {
            return;
        }
        PointerEventArgs args;
        args.device = device;
        args.action = PointerAction::Move;
        args.modifiers = modifiers;
        args.pointerId = pointerId;
        args.windowPosition = windowPosition;
        deliver(path, args);
    }

    void pointerWheel(Point windowPosition, float delta, Modifier modifiers) {
        lastPointer_ = windowPosition;
        const std::vector<detail::HitPathEntry> path = detail::hitTestPath(*root_, windowPosition);
        if (path.empty()) {
            return;
        }
        PointerEventArgs args;
        args.action = PointerAction::Wheel;
        args.wheelDelta = delta;
        args.modifiers = modifiers;
        args.windowPosition = windowPosition;
        deliver(path, args);
    }

    bool keyDown(KeyCode code, Modifier modifiers, bool repeat, std::string_view text) {
        KeyEventArgs args;
        args.action = KeyAction::Down;
        args.code = code;
        args.modifiers = modifiers;
        args.repeat = repeat;
        args.text = text;
        detail::routeToFocus(
            *root_, focus_.focused(), args, [](Widget& node, std::size_t, KeyEventArgs& event) {
                detail::InputAccess::dispatchKey(node, event);
            });
        if (args.handled) {
            return true;
        }
        // Framework defaults for keys nothing consumed: Tab walks the focus chain,
        // Escape drops a pointer capture (design 05 §9.2).
        if (code == KeyCode::Tab) {
            if (hasModifier(modifiers, Modifier::Shift)) {
                focus_.focusPrevious();
            } else {
                focus_.focusNext();
            }
            return true;
        }
        if (code == KeyCode::Escape) {
            if (Ref<Widget> capture = captured_.expired() ? Ref<Widget>{} : captured_.lock()) {
                releaseCapture(*capture);
            }
        }
        return false;
    }

    void keyUp(KeyCode code, Modifier modifiers) {
        KeyEventArgs args;
        args.action = KeyAction::Up;
        args.code = code;
        args.modifiers = modifiers;
        detail::routeToFocus(
            *root_, focus_.focused(), args, [](Widget& node, std::size_t, KeyEventArgs& event) {
                detail::InputAccess::dispatchKey(node, event);
            });
    }

    void textInput(std::string_view text) {
        Widget* focused = focus_.focused();
        if (focused == nullptr) {
            return;
        }
        TextInputEventArgs args;
        args.source = focused;
        args.target = focused;
        args.text = text;
        detail::InputAccess::dispatchText(*focused, args);
    }

    void pointerLeave() {
        if (captured() != nullptr) {
            return;
        }
        if (Ref<Widget> previous = hovered_.expired() ? Ref<Widget>{} : hovered_.lock()) {
            // Report the leave where the pointer was last seen inside the window.
            PointerEventArgs leave;
            leave.action = PointerAction::Leave;
            leave.windowPosition = lastPointer_;
            deliver(detail::resolvePath(*root_, *previous, lastPointer_), leave);
        }
        Widget* lastHovered = hoveredRaw_;
        hovered_.reset();
        hoveredRaw_ = nullptr;
        detail::invalidateInteraction(lastHovered);
    }

    void reset() {
        if (Ref<Widget> capture = captured_.expired() ? Ref<Widget>{} : captured_.lock()) {
            releaseCapture(*capture);
        }
        pointerLeave();
    }

    Widget& root() const noexcept { return *root_; }

    FocusManager& focus() noexcept { return focus_; }

    const FocusManager& focus() const noexcept { return focus_; }

private:
    InputRouter* owner_ = nullptr;
    Widget* root_ = nullptr;
    FocusManager focus_;
    WeakRef<Widget> hovered_;
    Widget* hoveredRaw_ = nullptr;
    WeakRef<Widget> captured_;
    Widget* capturedRaw_ = nullptr;
    /// Last window position the pointer reported, used for the Leave a reset sends.
    Point lastPointer_;
};

InputRouter::InputRouter(Widget& root) : impl_(std::make_unique<Impl>(*this, root)) {}

InputRouter::~InputRouter() = default;

Widget& InputRouter::root() const noexcept {
    return impl_->root();
}

void InputRouter::pointerDown(Point windowPosition,
                              PointerButton button,
                              Modifier modifiers,
                              PointerDevice device,
                              std::uint32_t pointerId) {
    impl_->pointerDown(windowPosition, button, modifiers, device, pointerId);
}

void InputRouter::pointerUp(Point windowPosition,
                            PointerButton button,
                            Modifier modifiers,
                            PointerDevice device,
                            std::uint32_t pointerId) {
    impl_->pointerUp(windowPosition, button, modifiers, device, pointerId);
}

void InputRouter::pointerMove(Point windowPosition,
                              Modifier modifiers,
                              PointerDevice device,
                              std::uint32_t pointerId) {
    impl_->pointerMove(windowPosition, modifiers, device, pointerId);
}

void InputRouter::pointerWheel(Point windowPosition, float delta, Modifier modifiers) {
    impl_->pointerWheel(windowPosition, delta, modifiers);
}

void InputRouter::pointerLeave() {
    impl_->pointerLeave();
}

bool InputRouter::keyDown(KeyCode code, Modifier modifiers, bool repeat, std::string_view text) {
    return impl_->keyDown(code, modifiers, repeat, text);
}

void InputRouter::keyUp(KeyCode code, Modifier modifiers) {
    impl_->keyUp(code, modifiers);
}

void InputRouter::textInput(std::string_view text) {
    impl_->textInput(text);
}

void InputRouter::reset() {
    impl_->reset();
}

void InputRouter::capture(Widget& widget) {
    impl_->capture(widget);
}

void InputRouter::releaseCapture(const Widget& widget) {
    impl_->releaseCapture(widget);
}

Widget* InputRouter::captured() const {
    return impl_->captured();
}

bool InputRouter::isCaptured(const Widget& widget) const {
    return impl_->captured() == &widget;
}

Widget* InputRouter::hovered() const {
    return impl_->hovered();
}

FocusManager& InputRouter::focus() noexcept {
    return impl_->focus();
}

const FocusManager& InputRouter::focus() const noexcept {
    return impl_->focus();
}

void Widget::capturePointer() {
    if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr) {
        router->capture(*this);
    }
}

void Widget::releasePointer() {
    if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr) {
        router->releaseCapture(*this);
    }
}

bool Widget::hasPointerCapture() const {
    const InputRouter* router = detail::InputAccess::router(*this);
    return router != nullptr && router->isCaptured(*this);
}

} // namespace jewel
