#include <jewel/ui/tooltip_service.hpp>

#include <jewel/core/result.hpp>
#include <jewel/ui/properties.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/window.hpp>

#include <algorithm>
#include <chrono>
#include <string>
#include <utility>
#include <vector>

#include "ui/tooltip_internal.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {

namespace {

using std::chrono::milliseconds;

bool hasFlag(TooltipTrigger value, TooltipTrigger flag) noexcept {
    return (static_cast<std::uint8_t>(value) & static_cast<std::uint8_t>(flag)) != 0;
}

milliseconds nonNegative(milliseconds value) noexcept {
    return value < milliseconds::zero() ? milliseconds::zero() : value;
}

FrameTimePoint deadlineAfter(FrameTimePoint now, milliseconds delay) {
    return now + std::chrono::duration_cast<FrameTimePoint::duration>(delay);
}

milliseconds millisecondsUntil(FrameTimePoint now, FrameTimePoint deadline) {
    if (deadline <= now) {
        return milliseconds{1};
    }
    const FrameDuration left = deadline - now;
    milliseconds wait = std::chrono::duration_cast<milliseconds>(left);
    if (std::chrono::duration_cast<FrameDuration>(wait) < left) {
        ++wait;
    }
    if (wait <= milliseconds::zero()) {
        wait = milliseconds{1};
    }
    return wait;
}

WeakRef<Widget> weakWidget(Widget* widget) {
    if (widget == nullptr) {
        return {};
    }
    const Ref<Widget> keep = detail::acquireWidget(widget);
    return WeakRef<Widget>(keep);
}

WeakRef<Window> weakWindow(Window& window) {
    window.addRef();
    const Ref<Window> keep(&window);
    return WeakRef<Window>(keep);
}

struct TooltipTarget {
    Ref<Widget> anchor;
    TooltipOptions options;
};

TooltipTarget resolveTarget(const Window& window, const WeakRef<Widget>& leaf,
                            TooltipTrigger trigger) {
    const auto current = leaf.lock();
    if (!current || current->rootWindow() != &window) {
        return {};
    }
    for (Widget* node = current.get(); node; node = node->parent()) {
        auto options = TooltipService::optionsOf(*node);
        if (!options.text.empty()) {
            if (hasFlag(options.trigger, trigger)) {
                return {detail::acquireWidget(node), std::move(options)};
            }
            break;
        }
    }
    return {};
}

} // namespace

class TooltipService::Impl {
public:
    struct WindowState {
        Window* raw = nullptr;
        WeakRef<Window> window;
        // 只记输入落点，等待期间属性、父链和窗口归属都可能改变。
        WeakRef<Widget> hoverLeaf;
        WeakRef<Widget> focusLeaf;
        // 等待显示的截止时刻。
        std::optional<FrameTimePoint> due;
        WeakRef<Widget> dueAnchor;
        TooltipOptions dueOptions;
        // 正在显示的状态与自动收起截止时刻。
        bool showing = false;
        WeakRef<Widget> shownAnchor;
        TooltipOptions shownOptions;
        std::optional<FrameTimePoint> hideDue;
        // 被显式收起（指针按下、滚轮、按键、菜单）的锚点：离开之前不再自动弹出。
        WeakRef<Widget> suppressed;
    };

    ~Impl() {
        for (const std::unique_ptr<WindowState>& state : states_) {
            if (state == nullptr || !state->showing) {
                continue;
            }
            if (Ref<Window> window = state->window.lock(); window != nullptr) {
                detail::TooltipAccess::hide(*window);
            }
        }
        states_.clear();
    }

    void show(Window& window, Widget& anchor, TooltipOptions options);
    void hide(Window& window);
    void hideAll();
    void dismiss(Window& window);
    bool isShowing(const Window& window) const noexcept;
    const TooltipOptions* currentOptions(const Window& window) const noexcept;
    void tick(FrameTimePoint now);
    void tickWindow(Window& window, FrameTimePoint now);
    void hoverChanged(Window& window, Widget* hovered);
    void focusChanged(Window& window, Widget* focused);
    void pointerMoved(Window& window, Widget* hovered);
    void windowHidden(Window& window);
    void windowClosing(Window& window);
    std::optional<milliseconds> nextWake(const Window& window) const;

private:
    WindowState* find(const Window* window) noexcept;
    const WindowState* find(const Window* window) const noexcept;
    WindowState& stateFor(Window& window);
    void refresh(WindowState& state, FrameTimePoint now);
    void showNow(WindowState& state,
                 const WeakRef<Widget>& anchor,
                 const TooltipOptions& options,
                 FrameTimePoint now);
    void cancelDue(WindowState& state) noexcept;
    void hideShown(WindowState& state);
    void hideOtherWindows(const Window* except);
    void scheduleWake(WindowState& state);

    std::vector<std::unique_ptr<WindowState>> states_;
};

TooltipService::Impl::WindowState* TooltipService::Impl::find(const Window* window) noexcept {
    for (const std::unique_ptr<WindowState>& state : states_) {
        if (state != nullptr && state->raw == window) {
            return state.get();
        }
    }
    return nullptr;
}

const TooltipService::Impl::WindowState* TooltipService::Impl::find(
    const Window* window) const noexcept {
    for (const std::unique_ptr<WindowState>& state : states_) {
        if (state != nullptr && state->raw == window) {
            return state.get();
        }
    }
    return nullptr;
}

TooltipService::Impl::WindowState& TooltipService::Impl::stateFor(Window& window) {
    if (WindowState* existing = find(&window); existing != nullptr) {
        return *existing;
    }
    auto state = std::make_unique<WindowState>();
    state->raw = &window;
    state->window = weakWindow(window);
    WindowState& reference = *state;
    states_.push_back(std::move(state));
    return reference;
}

void TooltipService::Impl::cancelDue(WindowState& state) noexcept {
    state.due.reset();
    state.dueAnchor.reset();
    state.dueOptions = TooltipOptions{};
}

void TooltipService::Impl::hideShown(WindowState& state) {
    state.hideDue.reset();
    if (!state.showing) {
        return;
    }
    state.showing = false;
    state.shownAnchor.reset();
    state.shownOptions = TooltipOptions{};
    if (Ref<Window> window = state.window.lock(); window != nullptr && !window->isClosed()) {
        detail::TooltipAccess::hide(*window);
    }
}

void TooltipService::Impl::hideOtherWindows(const Window* except) {
    for (const std::unique_ptr<WindowState>& state : states_) {
        if (state != nullptr && state->raw != except && state->showing) {
            hideShown(*state);
        }
    }
}

void TooltipService::Impl::scheduleWake(WindowState& state) {
    if (Ref<Window> window = state.window.lock(); window != nullptr && !window->isClosed()) {
        detail::TooltipAccess::scheduleWake(*window);
    }
}

void TooltipService::Impl::showNow(WindowState& state,
                                   const WeakRef<Widget>& anchorRef,
                                   const TooltipOptions& options,
                                   FrameTimePoint now) {
    cancelDue(state);
    Ref<Window> window = state.window.lock();
    Ref<Widget> anchor = anchorRef.lock();
    if (window == nullptr || window->isClosed() || anchor == nullptr || options.text.empty()) {
        hideShown(state);
        scheduleWake(state);
        return;
    }
    hideOtherWindows(state.raw);
    hideShown(state);
    state.showing = true;
    state.shownAnchor = anchorRef;
    state.shownOptions = options;
    const milliseconds duration = nonNegative(options.duration);
    if (duration > milliseconds::zero()) {
        state.hideDue = deadlineAfter(now, duration);
    }
    detail::TooltipAccess::show(*window, *anchor, options);
    scheduleWake(state);
}

void TooltipService::Impl::refresh(WindowState& state, FrameTimePoint now) {
    Ref<Window> window = state.window.lock();
    if (window == nullptr || window->isClosed()) {
        cancelDue(state);
        state.showing = false;
        state.hideDue.reset();
        return;
    }
    // 悬停优先于焦点：指针正指着的控件就是用户正在看的东西。
    const auto hover = resolveTarget(*window, state.hoverLeaf, TooltipTrigger::Hover);
    const auto suppressed = state.suppressed.lock();
    const auto focus = hover.anchor && !suppressed
                           ? TooltipTarget{}
                           : resolveTarget(*window, state.focusLeaf, TooltipTrigger::Focus);
    if (suppressed && suppressed != hover.anchor && suppressed != focus.anchor) {
        state.suppressed.reset();
    }
    const auto& [candidate, options] = hover.anchor ? hover : focus;
    if (!candidate || suppressed == candidate) {
        cancelDue(state);
        hideShown(state);
        scheduleWake(state);
        return;
    }
    if (state.showing) {
        if (state.shownAnchor.lock() == candidate) {
            return;
        }
        hideShown(state);
    }
    const WeakRef<Widget> anchor(candidate);
    if (state.due && state.dueAnchor.lock() == candidate) {
        if (now >= *state.due) {
            showNow(state, anchor, options, now);
        } else {
            state.dueOptions = options;
        }
        return;
    }
    cancelDue(state);
    const milliseconds delay = nonNegative(options.showDelay);
    if (delay <= milliseconds::zero()) {
        showNow(state, anchor, options, now);
        return;
    }
    state.dueAnchor = anchor;
    state.dueOptions = options;
    state.due = deadlineAfter(now, delay);
    scheduleWake(state);
}

void TooltipService::Impl::hoverChanged(Window& window, Widget* hovered) {
    WindowState& state = stateFor(window);
    state.hoverLeaf = weakWidget(hovered);
    refresh(state, FrameClock::now());
}

void TooltipService::Impl::focusChanged(Window& window, Widget* focused) {
    WindowState& state = stateFor(window);
    state.focusLeaf = weakWidget(focused);
    refresh(state, FrameClock::now());
}

void TooltipService::Impl::pointerMoved(Window& window, Widget* hovered) {
    WindowState* state = find(&window);
    if (state == nullptr || !state->showing) {
        return;
    }
    // 焦点触发的提示条与指针位置无关；只有悬停触发的提示条需要核对指针还在不在。
    if (state->hoverLeaf.expired() || hovered == state->hoverLeaf.lock().get()) {
        return;
    }
    state->hoverLeaf.reset();
    refresh(*state, FrameClock::now());
}

void TooltipService::Impl::show(Window& window, Widget& anchor, TooltipOptions options) {
    if (window.isClosed()) {
        throw Error{ErrorCode::InvalidHandle, "cannot show a tooltip on a closed window"};
    }
    if (options.text.empty()) {
        return;
    }
    WindowState& state = stateFor(window);
    showNow(state, weakWidget(&anchor), options, FrameClock::now());
}

void TooltipService::Impl::hide(Window& window) {
    WindowState* state = find(&window);
    if (state == nullptr) {
        return;
    }
    cancelDue(*state);
    hideShown(*state);
    scheduleWake(*state);
}

void TooltipService::Impl::hideAll() {
    for (const std::unique_ptr<WindowState>& state : states_) {
        if (state != nullptr) {
            cancelDue(*state);
            hideShown(*state);
            scheduleWake(*state);
        }
    }
}

void TooltipService::Impl::dismiss(Window& window) {
    WindowState* state = find(&window);
    if (state == nullptr) {
        return;
    }
    if (state->showing) {
        state->suppressed = state->shownAnchor;
    } else if (state->due) {
        state->suppressed = state->dueAnchor;
    }
    cancelDue(*state);
    hideShown(*state);
    scheduleWake(*state);
}

bool TooltipService::Impl::isShowing(const Window& window) const noexcept {
    const WindowState* state = find(&window);
    return state != nullptr && state->showing && !state->shownAnchor.expired();
}

const TooltipOptions* TooltipService::Impl::currentOptions(const Window& window) const noexcept {
    const WindowState* state = find(&window);
    if (state == nullptr) {
        return nullptr;
    }
    if (state->showing) {
        return &state->shownOptions;
    }
    if (state->due.has_value()) {
        return &state->dueOptions;
    }
    return nullptr;
}

void TooltipService::Impl::tick(FrameTimePoint now) {
    std::vector<Ref<Window>> windows;
    windows.reserve(states_.size());
    for (const std::unique_ptr<WindowState>& state : states_) {
        if (state != nullptr) {
            if (Ref<Window> window = state->window.lock(); window != nullptr) {
                windows.push_back(std::move(window));
            }
        }
    }
    for (const Ref<Window>& window : windows) {
        if (window != nullptr && !window->isClosed()) {
            tickWindow(*window, now);
        }
    }
}

void TooltipService::Impl::tickWindow(Window& window, FrameTimePoint now) {
    WindowState* state = find(&window);
    if (state == nullptr) {
        return;
    }
    if (state->showing) {
        if (state->shownAnchor.expired()) {
            hideShown(*state);
            scheduleWake(*state);
            return;
        }
        if (state->hideDue.has_value() && now >= *state->hideDue) {
            hideShown(*state);
            scheduleWake(*state);
        }
        return;
    }
    if (!state->due.has_value()) {
        return;
    }
    if (state->dueAnchor.expired() || now >= *state->due) {
        refresh(*state, now);
    }
}

void TooltipService::Impl::windowHidden(Window& window) {
    WindowState* state = find(&window);
    if (state == nullptr) {
        return;
    }
    cancelDue(*state);
    hideShown(*state);
    state->hoverLeaf.reset();
    state->focusLeaf.reset();
    state->suppressed.reset();
}

void TooltipService::Impl::windowClosing(Window& window) {
    for (auto it = states_.begin(); it != states_.end(); ++it) {
        if (*it != nullptr && (*it)->raw == &window) {
            WindowState& state = **it;
            cancelDue(state);
            hideShown(state);
            states_.erase(it);
            return;
        }
    }
}

std::optional<milliseconds> TooltipService::Impl::nextWake(const Window& window) const {
    const WindowState* state = find(&window);
    if (state == nullptr) {
        return std::nullopt;
    }
    std::optional<FrameTimePoint> deadline;
    if (state->showing) {
        if (state->hideDue.has_value()) {
            deadline = *state->hideDue;
        }
    } else if (state->due.has_value()) {
        deadline = *state->due;
    }
    if (!deadline.has_value()) {
        return std::nullopt;
    }
    return millisecondsUntil(FrameClock::now(), *deadline);
}

Element TooltipService::attach(Element child, const TooltipOptions& options) {
    if (!child.isValid()) {
        return child;
    }
    return child
        | TooltipService::Text << options.text
        | TooltipService::Placement << options.placement
        | TooltipService::Trigger << options.trigger
        | TooltipService::ShowDelay << nonNegative(options.showDelay)
        | TooltipService::Duration << nonNegative(options.duration)
        | TooltipService::Gap << (std::max)(options.gap, 0.0f)
        | TooltipService::ConstrainToOwner << options.constrainToOwner;
}

void TooltipService::attach(Widget& widget, const TooltipOptions& options) {
    widget.setProperty(TextProperty, options.text)
        .setProperty(PlacementProperty, options.placement)
        .setProperty(TriggerProperty, options.trigger)
        .setProperty(ShowDelayProperty, nonNegative(options.showDelay))
        .setProperty(DurationProperty, nonNegative(options.duration))
        .setProperty(GapProperty, (std::max)(options.gap, 0.0f))
        .setProperty(ConstrainToOwnerProperty, options.constrainToOwner);
}

TooltipOptions TooltipService::optionsOf(const Widget& widget) {
    TooltipOptions options;
    options.text = widget.getProperty(TextProperty);
    if (options.text.empty()) {
        options.text = widget.tooltip();
    }
    options.placement = widget.getProperty(PlacementProperty);
    options.trigger = widget.getProperty(TriggerProperty);
    options.showDelay = nonNegative(widget.getProperty(ShowDelayProperty));
    options.duration = nonNegative(widget.getProperty(DurationProperty));
    options.gap = (std::max)(widget.getProperty(GapProperty), 0.0f);
    options.constrainToOwner = widget.getProperty(ConstrainToOwnerProperty);
    if (const auto present = widget.getProperty(detail::TooltipAccess::PresentationProperty)) {
        present(widget, options);
    }
    return options;
}

TooltipService::TooltipService() : impl_(std::make_unique<Impl>()) {}

TooltipService::~TooltipService() = default;

void TooltipService::show(Window& window, Widget& anchor, TooltipOptions options) {
    impl_->show(window, anchor, std::move(options));
}

void TooltipService::hide(Window& window) { impl_->hide(window); }

void TooltipService::hideAll() { impl_->hideAll(); }

void TooltipService::dismiss(Window& window) { impl_->dismiss(window); }

bool TooltipService::isShowing(const Window& window) const noexcept {
    return impl_->isShowing(window);
}

const TooltipOptions* TooltipService::currentOptions(const Window& window) const noexcept {
    return impl_->currentOptions(window);
}

void TooltipService::tick(FrameTimePoint now) { impl_->tick(now); }

void TooltipService::tickWindow(Window& window, FrameTimePoint now) {
    impl_->tickWindow(window, now);
}

void TooltipService::hoverChanged(Window& window, Widget* hovered) {
    impl_->hoverChanged(window, hovered);
}

void TooltipService::focusChanged(Window& window, Widget* focused) {
    impl_->focusChanged(window, focused);
}

void TooltipService::pointerMoved(Window& window, Widget* hovered) {
    impl_->pointerMoved(window, hovered);
}

void TooltipService::windowHidden(Window& window) { impl_->windowHidden(window); }

void TooltipService::windowClosing(Window& window) { impl_->windowClosing(window); }

std::optional<milliseconds> TooltipService::nextWake(const Window& window) const {
    return impl_->nextWake(window);
}

} // namespace jewel
