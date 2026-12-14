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

    // 悬停控件的裸指针：只要弱引用还活着就返回它，**不再**查树。
    //
    // 用它（而不是直接用 `hoveredRaw_`）来做失效：虚拟化会把滚出窗口的行控件销毁，
    // 而指针可能正停在那一行上——这时 `hoveredRaw_` 已经是野指针，拿它去
    // `invalidateInteraction()`（里面要读 `parent()`）就是释放后使用。弱引用过期就
    // 说明对象已经没了，直接跳过即可。
    Widget* hoveredAlive() const { return hovered_.expired() ? nullptr : hoveredRaw_; }

    Widget* captured() const {
        if (captured_.expired()) {
            return nullptr;
        }
        Widget* widget = capturedRaw_;
        return detail::widgetPath(*root_, *widget).empty() ? nullptr : widget;
    }

    Widget* capturedAlive() const { return captured_.expired() ? nullptr : capturedRaw_; }

    void capture(Widget& widget) {
        if (detail::widgetPath(*root_, widget).empty()) {
            return;
        }
        if (capturedRaw_ == &widget) {
            return;
        }
        // 换掉一份还没等到抬起的旧捕获：先按"取消"结束它，按下态不至于留在旧控件上。
        if (Widget* previous = capturedAlive(); previous != nullptr) {
            cancelCapture(*previous, Modifier::None);
        }
        detail::invalidateInteraction(hoveredAlive());
        detail::invalidateInteraction(capturedAlive());
        captured_ = detail::acquireWidget(&widget);
        capturedRaw_ = &widget;
        detail::invalidateInteraction(capturedRaw_);
    }

    void releaseCapture(const Widget& widget) {
        if (capturedRaw_ != &widget) {
            return;
        }
        // 先失效再松手：顺序反过来就可能在对象已经被卸下的情况下再去读它。
        detail::invalidateInteraction(capturedAlive());
        captured_.reset();
        capturedRaw_ = nullptr;
    }

    // 结束一次没等到抬起的按下：先沿捕获链告诉捕获者"这次按下取消了"，再放开捕获。
    // 捕获目标已经不在树上时（`resolvePath` 为空）只剩放开捕获这一步。
    void cancelCapture(Widget& capture, Modifier modifiers) {
        const std::vector<detail::HitPathEntry> path =
            detail::resolvePath(*root_, capture, lastPointer_);
        if (!path.empty()) {
            PointerEventArgs args;
            args.action = PointerAction::Cancel;
            args.modifiers = modifiers;
            args.windowPosition = lastPointer_;
            deliver(path, args);
        }
        releaseCapture(capture);
    }

    // 沿 `path` 路由一个指针事件，并在下降过程中填充每个控件的局部坐标。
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

    // 更新悬停控件；设置 `sendTransitions` 时发送 Leave/Enter 对。按下时静默更新
    // 状态：指针此前必然已位于目标之上，把它带到那里的移动事件已经报告过。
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
        detail::invalidateInteraction(hoveredAlive());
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
        notifyHoverChanged(target);
        return path;
    }

    // 悬停控件换了才通知：提示条这类跟随指针的功能据此重新计时。
    void notifyHoverChanged(Widget* hovered) {
        if (hoverHandler_) {
            hoverHandler_(hovered);
        }
    }

    void setHoverHandler(std::function<void(Widget*)> handler) {
        hoverHandler_ = std::move(handler);
    }

    void pointerDown(Point windowPosition,
                     PointerButton button,
                     Modifier modifiers,
                     PointerDevice device,
                     std::uint32_t pointerId) {
        lastPointer_ = windowPosition;
        const std::vector<detail::HitPathEntry> path =
            updateHover(windowPosition, modifiers, device, pointerId, false);
        // 指针按下只把焦点交给输入型控件（`focusOnPress`）。按下其他任何位置——另一个
        // 普通控件、或者干脆是空白——等于"把焦点交回窗口"（与 WPF、Chromium 一致）：
        // 键盘焦点随之消失，Tab 点亮的焦点环不会一直留在原地，正在编辑的输入控件也就此
        // 结束编辑。注意这仍然不给被按下的控件焦点：点按钮也不会点亮它自己的焦点环。
        const auto settleFocus = [this](Widget* target) {
            if (target != nullptr) {
                focus_.focus(*target);
                return;
            }
            focus_.clear();
        };
        if (path.empty()) {
            settleFocus(nullptr);
            return;
        }
        Widget* focusTarget = nullptr;
        for (auto entry = path.rbegin(); entry != path.rend(); ++entry) {
            if (detail::InputAccess::takesFocusOnPress(*entry->widget)) {
                focusTarget = entry->widget.get();
                break;
            }
        }
        settleFocus(focusTarget);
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
        // 松开只交给"按下时接住指针"的那个控件：这一下按下不在本窗口（菜单浮层收走了它，
        // 窗口随后才拿到松开）或者按住的控件已经不在了，就没有"松开"可言——否则在菜单里
        // 松开鼠标会点到它下面盖着的控件，按在空白处拖到按钮上松开也会按响按钮。
        if (capture == nullptr) {
            updateHover(windowPosition, modifiers, device, pointerId, true);
            return;
        }
        const std::vector<detail::HitPathEntry> path =
            detail::resolvePath(*root_, *capture, windowPosition);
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
        releaseCapture(*capture);
        updateHover(windowPosition, modifiers, device, pointerId, true);
    }

    void pointerCancel(Point windowPosition, Modifier modifiers) {
        lastPointer_ = windowPosition;
        if (Ref<Widget> capture = captured_.expired() ? Ref<Widget>{} : captured_.lock()) {
            cancelCapture(*capture, modifiers);
        }
        // 取消之后指针在哪已经不可信：悬停一并清掉，下一次移动重新建立。
        pointerLeave();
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
        // Escape cancels a pointer capture (design 05 §9.2).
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
                // 抬起不会再来了：按"取消"结束这次按下，按下态才会跟着收回去。
                cancelCapture(*capture, modifiers);
                updateHover(lastPointer_, modifiers, PointerDevice::Mouse, 0, true);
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

    void textComposition(std::string_view text) {
        Widget* focused = focus_.focused();
        if (focused == nullptr) {
            return;
        }
        TextInputEventArgs args;
        args.source = focused;
        args.target = focused;
        args.text = text;
        args.composition = true;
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
        Widget* lastHovered = hoveredAlive();
        hovered_.reset();
        hoveredRaw_ = nullptr;
        detail::invalidateInteraction(lastHovered);
        if (lastHovered != nullptr) {
            notifyHoverChanged(nullptr);
        }
    }

    void reset() {
        if (Ref<Widget> capture = captured_.expired() ? Ref<Widget>{} : captured_.lock()) {
            cancelCapture(*capture, Modifier::None);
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
    // 指针最后报告的窗口位置，用于重置时发送 Leave。
    Point lastPointer_;
    // "悬停控件变了"的回调，由窗口设置（见 `InputRouter::onHoverChanged`）。
    std::function<void(Widget*)> hoverHandler_;
};

InputRouter::InputRouter(Widget& root) : impl_(std::make_unique<Impl>(*this, root)) {}

InputRouter::~InputRouter() = default;

Widget& InputRouter::root() const noexcept {
    return impl_->root();
}

void InputRouter::onHoverChanged(std::function<void(Widget*)> handler) {
    impl_->setHoverHandler(std::move(handler));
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

void InputRouter::pointerCancel(Point windowPosition, Modifier modifiers) {
    impl_->pointerCancel(windowPosition, modifiers);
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

void InputRouter::textComposition(std::string_view text) {
    impl_->textComposition(text);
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
