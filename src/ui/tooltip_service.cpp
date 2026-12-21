#include <jewel/ui/tooltip_service.hpp>

#include <jewel/core/result.hpp>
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

namespace detail {

// 附加属性的身份标签：与 PropertyKey 的值标签同一套按地址区分身份的做法。
inline const char kTooltipTextTag = 0;
inline const char kTooltipPlacementTag = 0;
inline const char kTooltipTriggerTag = 0;
inline const char kTooltipShowDelayTag = 0;
inline const char kTooltipDurationTag = 0;
inline const char kTooltipGapTag = 0;
inline const char kTooltipConstrainTag = 0;

} // namespace detail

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

} // namespace

class TooltipService::Impl {
public:
    struct WindowState {
        Window* raw = nullptr;
        WeakRef<Window> window;
        // 当前悬停与焦点解析出的锚点（最近一个带提示文字且触发条件匹配的祖先）。
        WeakRef<Widget> hoverLeaf;
        WeakRef<Widget> hoverAnchor;
        TooltipOptions hoverOptions;
        WeakRef<Widget> focusAnchor;
        TooltipOptions focusOptions;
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

    explicit Impl(TooltipService& owner) : owner_(&owner) {}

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
    void clearSuppressedIfLeft(WindowState& state);
    void scheduleWake(WindowState& state);

    TooltipService* owner_ = nullptr;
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

void TooltipService::Impl::clearSuppressedIfLeft(WindowState& state) {
    Widget* suppressed = state.suppressed.lock().get();
    if (suppressed == nullptr) {
        state.suppressed.reset();
        return;
    }
    const Widget* hover = state.hoverAnchor.lock().get();
    const Widget* focus = state.focusAnchor.lock().get();
    if (suppressed != hover && suppressed != focus) {
        state.suppressed.reset();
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
    const Widget* hover = state.hoverAnchor.lock().get();
    const Widget* focus = state.focusAnchor.lock().get();
    WeakRef<Widget> anchor;
    if (hover != nullptr) {
        anchor = state.hoverAnchor;
    } else if (focus != nullptr) {
        anchor = state.focusAnchor;
    }
    const TooltipOptions options = hover != nullptr ? state.hoverOptions : state.focusOptions;
    const Widget* candidate = anchor.lock().get();
    if (candidate == nullptr || options.text.empty() ||
        state.suppressed.lock().get() == candidate) {
        cancelDue(state);
        hideShown(state);
        scheduleWake(state);
        return;
    }
    if (state.showing) {
        if (state.shownAnchor.lock().get() == candidate) {
            return;
        }
        hideShown(state);
    }
    if (state.due.has_value() && state.dueAnchor.lock().get() == candidate) {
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
    WeakRef<Widget> anchor;
    TooltipOptions options;
    for (Widget* node = hovered; node != nullptr; node = node->parent()) {
        TooltipOptions candidate = TooltipService::optionsOf(*node);
        if (!candidate.text.empty()) {
            if (hasFlag(candidate.trigger, TooltipTrigger::Hover)) {
                anchor = weakWidget(node);
                options = std::move(candidate);
            }
            break;
        }
    }
    state.hoverLeaf = hovered != nullptr ? weakWidget(hovered) : WeakRef<Widget>{};
    state.hoverAnchor = anchor;
    state.hoverOptions = std::move(options);
    clearSuppressedIfLeft(state);
    refresh(state, FrameClock::now());
}

void TooltipService::Impl::focusChanged(Window& window, Widget* focused) {
    WindowState& state = stateFor(window);
    WeakRef<Widget> anchor;
    TooltipOptions options;
    for (Widget* node = focused; node != nullptr; node = node->parent()) {
        TooltipOptions candidate = TooltipService::optionsOf(*node);
        if (!candidate.text.empty()) {
            if (hasFlag(candidate.trigger, TooltipTrigger::Focus)) {
                anchor = weakWidget(node);
                options = std::move(candidate);
            }
            break;
        }
    }
    state.focusAnchor = anchor;
    state.focusOptions = std::move(options);
    clearSuppressedIfLeft(state);
    refresh(state, FrameClock::now());
}

void TooltipService::Impl::pointerMoved(Window& window, Widget* hovered) {
    WindowState* state = find(&window);
    if (state == nullptr || !state->showing) {
        return;
    }
    // 焦点触发的提示条与指针位置无关；只有悬停触发的提示条需要核对指针还在不在。
    if (state->hoverAnchor.expired()) {
        return;
    }
    if (hovered != nullptr && hovered == state->hoverLeaf.lock().get()) {
        return;
    }
    state->hoverAnchor.reset();
    state->hoverOptions = TooltipOptions{};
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
    cancelDue(state);
    hideShown(state);
    hideOtherWindows(&window);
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
    Widget* target = nullptr;
    if (state->showing) {
        target = state->shownAnchor.lock().get();
    }
    if (target == nullptr && state->due.has_value()) {
        target = state->dueAnchor.lock().get();
    }
    if (target != nullptr) {
        state->suppressed = weakWidget(target);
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
    if (state->dueAnchor.expired()) {
        cancelDue(*state);
        refresh(*state, now);
        return;
    }
    if (now >= *state->due) {
        const WeakRef<Widget> anchor = state->dueAnchor;
        const TooltipOptions options = state->dueOptions;
        showNow(*state, anchor, options, now);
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
    state->hoverAnchor.reset();
    state->hoverOptions = TooltipOptions{};
    state->focusAnchor.reset();
    state->focusOptions = TooltipOptions{};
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

TypeId TooltipService::textProperty() noexcept { return TypeId{&detail::kTooltipTextTag}; }

TypeId TooltipService::placementProperty() noexcept {
    return TypeId{&detail::kTooltipPlacementTag};
}

TypeId TooltipService::triggerProperty() noexcept { return TypeId{&detail::kTooltipTriggerTag}; }

TypeId TooltipService::showDelayProperty() noexcept {
    return TypeId{&detail::kTooltipShowDelayTag};
}

TypeId TooltipService::durationProperty() noexcept {
    return TypeId{&detail::kTooltipDurationTag};
}

TypeId TooltipService::gapProperty() noexcept { return TypeId{&detail::kTooltipGapTag}; }

TypeId TooltipService::constrainToOwnerProperty() noexcept {
    return TypeId{&detail::kTooltipConstrainTag};
}

Element TooltipService::attach(Element child, const TooltipOptions& options) {
    if (!child.isValid()) {
        return child;
    }
    child = child.withAttached(textProperty(), AttachedValue(options.text));
    child = child.withAttached(placementProperty(),
                               AttachedValue(static_cast<std::int64_t>(options.placement)));
    child = child.withAttached(
        triggerProperty(),
        AttachedValue(static_cast<std::int64_t>(static_cast<std::uint8_t>(options.trigger))));
    child = child.withAttached(
        showDelayProperty(),
        AttachedValue(static_cast<float>(nonNegative(options.showDelay).count())));
    child = child.withAttached(
        durationProperty(),
        AttachedValue(static_cast<float>(nonNegative(options.duration).count())));
    child = child.withAttached(gapProperty(),
                               AttachedValue((std::max)(options.gap, 0.0f)));
    child = child.withAttached(constrainToOwnerProperty(),
                               AttachedValue(options.constrainToOwner ? std::int64_t{1}
                                                                      : std::int64_t{0}));
    return child;
}

void TooltipService::attach(Widget& widget, const TooltipOptions& options) {
    widget.attached(textProperty(), options.text);
    widget.attached(placementProperty(), options.placement);
    widget.attached(triggerProperty(), options.trigger);
    widget.attached(showDelayProperty(),
                    static_cast<float>(nonNegative(options.showDelay).count()));
    widget.attached(durationProperty(),
                    static_cast<float>(nonNegative(options.duration).count()));
    widget.attached(gapProperty(), (std::max)(options.gap, 0.0f));
    widget.attached(constrainToOwnerProperty(), options.constrainToOwner);
}

TooltipOptions TooltipService::optionsOf(const Widget& widget) {
    TooltipOptions options;
    options.text = widget.attachedOr<std::string>(textProperty(), std::string{});
    if (options.text.empty()) {
        options.text = widget.tooltip();
    }
    options.placement =
        widget.attachedOr<PopupPlacement>(placementProperty(), PopupPlacement::Below);
    options.trigger =
        widget.attachedOr<TooltipTrigger>(triggerProperty(), TooltipTrigger::Hover);
    const float delayMs = widget.attachedOr<float>(
        showDelayProperty(), static_cast<float>(kDefaultShowDelay.count()));
    options.showDelay = milliseconds(
        static_cast<std::int64_t>((std::max)(delayMs, 0.0f) + 0.5f));
    const float durationMs = widget.attachedOr<float>(durationProperty(), 0.0f);
    options.duration = milliseconds(
        static_cast<std::int64_t>((std::max)(durationMs, 0.0f) + 0.5f));
    const float gap = widget.attachedOr<float>(gapProperty(), kDefaultGap);
    options.gap = (std::max)(gap, 0.0f);
    options.constrainToOwner = widget.attachedOr<bool>(constrainToOwnerProperty(), false);
    return options;
}

TooltipService::TooltipService() : impl_(std::make_unique<Impl>(*this)) {}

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
