#include <jewel/ui/snackbar_service.hpp>

#include <jewel/core/result.hpp>
#include <jewel/ui/application.hpp>
#include <jewel/ui/controls/snackbar.hpp>
#include <jewel/ui/window.hpp>

#include <chrono>
#include <deque>
#include <utility>
#include <vector>

namespace jewel {

namespace {

using std::chrono::milliseconds;

constexpr std::size_t kDefaultMaxQueued = 16;
constexpr std::size_t kAutoLongMessageCodePoints = 60;

std::size_t codePointCount(std::string_view text) noexcept {
    std::size_t count = 0;
    for (const char character : text) {
        if ((static_cast<unsigned char>(character) & 0xC0u) != 0x80u) {
            ++count;
        }
    }
    return count;
}

bool isLongMessage(const std::string& message) {
    if (message.find('\n') != std::string::npos) {
        return true;
    }
    return codePointCount(message) > kAutoLongMessageCodePoints;
}

milliseconds resolveTimeout(const SnackbarRequest& request) {
    if (request.duration.has_value()) {
        return *request.duration > milliseconds::zero() ? *request.duration : milliseconds::zero();
    }
    switch (request.timeout) {
    case SnackbarTimeout::Indefinite:
        return milliseconds::zero();
    case SnackbarTimeout::Long:
        return SnackbarService::kLongTimeout;
    case SnackbarTimeout::Short:
        return SnackbarService::kShortTimeout;
    case SnackbarTimeout::Auto:
        break;
    }
    if (!request.actionLabel.empty()) {
        return milliseconds::zero();
    }
    return isLongMessage(request.message) ? SnackbarService::kLongTimeout
                                          : SnackbarService::kShortTimeout;
}

bool wantsCloseIcon(const SnackbarRequest& request, milliseconds timeout) {
    return request.closeIcon ||
           (timeout <= milliseconds::zero() && request.actionLabel.empty());
}

milliseconds toWakeDelay(FrameDuration remaining) {
    milliseconds delay = std::chrono::duration_cast<milliseconds>(remaining);
    if (delay <= milliseconds::zero()) {
        delay = milliseconds{1};
    }
    return delay;
}

} // namespace

class SnackbarService::Impl {
public:
    struct Item {
        SnackbarTicket ticket;
        SnackbarRequest request;
        milliseconds timeout{0};
    };

    struct WindowState {
        Window* raw = nullptr;
        WeakRef<Window> window;
        std::deque<Item> queue;
        std::optional<Item> current;
        Ref<Snackbar> snackbar;
        milliseconds timeout{0};
        FrameDuration remaining{};
        std::optional<FrameTimePoint> deadline;
        bool awaitingReveal = false;
        bool paused = false;
    };

    explicit Impl(SnackbarService& owner) : owner_(&owner) {}

    ~Impl() {
        for (const std::unique_ptr<WindowState>& state : states_) {
            if (state == nullptr) {
                continue;
            }
            if (Ref<Window> window = state->window.lock(); window != nullptr) {
                owner_->bindWindow(*window, false);
            }
            if (state->snackbar != nullptr) {
                state->snackbar->onClosed(nullptr);
            }
        }
        states_.clear();
    }

    SnackbarTicket show(Window& window, SnackbarRequest request);
    void dismiss(SnackbarTicket ticket, SnackbarResult result);
    void dismissCurrent(Window& window, SnackbarResult result);
    void dismissAll(Window& window, SnackbarResult result);
    void dismissAll(SnackbarResult result);
    bool isShowing(const Window& window) const noexcept;
    std::size_t queuedCount(const Window& window) const noexcept;
    SnackbarTicket currentTicket(const Window& window) const noexcept;
    std::optional<milliseconds> nextWake(const Window& window) const;
    void tick(FrameTimePoint now);
    void tickWindow(Window& window, FrameTimePoint now);
    void windowClosing(Window& window);

    std::size_t maxQueued = kDefaultMaxQueued;

private:
    WindowState* findState(const Window* window) noexcept;
    const WindowState* findState(const Window* window) const noexcept;
    WindowState& stateFor(Window& window);
    SnackbarTicket nextTicket() noexcept;
    static void notifyClosed(const SnackbarRequest& request, SnackbarResult result);
    void enqueue(WindowState& state, Item item);
    void trimQueue(Window* rawWindow);
    void startItem(WindowState& state, Item item);
    void pump(Window* rawWindow);
    void handleClosed(Window* rawWindow, SnackbarTicket ticket, SnackbarResult result);
    void tickState(WindowState& state, FrameTimePoint now);
    void fireTimeout(WindowState& state);
    void requestWake(WindowState& state, FrameDuration remaining);

    SnackbarService* owner_ = nullptr;
    std::uint64_t nextTicket_ = 1;
    std::vector<std::unique_ptr<WindowState>> states_;
};

SnackbarService::Impl::WindowState* SnackbarService::Impl::findState(
    const Window* window) noexcept {
    for (const std::unique_ptr<WindowState>& state : states_) {
        if (state != nullptr && state->raw == window) {
            return state.get();
        }
    }
    return nullptr;
}

const SnackbarService::Impl::WindowState* SnackbarService::Impl::findState(
    const Window* window) const noexcept {
    for (const std::unique_ptr<WindowState>& state : states_) {
        if (state != nullptr && state->raw == window) {
            return state.get();
        }
    }
    return nullptr;
}

SnackbarService::Impl::WindowState& SnackbarService::Impl::stateFor(Window& window) {
    if (WindowState* existing = findState(&window); existing != nullptr) {
        return *existing;
    }
    auto state = std::make_unique<WindowState>();
    state->raw = &window;
    window.addRef();
    state->window = WeakRef<Window>(Ref<Window>(&window));
    WindowState& reference = *state;
    states_.push_back(std::move(state));
    owner_->bindWindow(window, true);
    return reference;
}

SnackbarTicket SnackbarService::Impl::nextTicket() noexcept {
    if (nextTicket_ == 0) {
        nextTicket_ = 1;
    }
    return SnackbarTicket{nextTicket_++};
}

void SnackbarService::Impl::notifyClosed(const SnackbarRequest& request, SnackbarResult result) {
    if (request.onClosed) {
        request.onClosed(result);
    }
}

void SnackbarService::Impl::enqueue(WindowState& state, Item item) {
    auto position = state.queue.end();
    for (auto it = state.queue.begin(); it != state.queue.end(); ++it) {
        if (it->request.priority < item.request.priority) {
            position = it;
            break;
        }
    }
    state.queue.insert(position, std::move(item));
    trimQueue(state.raw);
}

void SnackbarService::Impl::trimQueue(Window* rawWindow) {
    while (true) {
        WindowState* state = findState(rawWindow);
        if (state == nullptr || state->queue.size() <= maxQueued) {
            return;
        }
        Item dropped = std::move(state->queue.back());
        state->queue.pop_back();
        notifyClosed(dropped.request, SnackbarResult::Cancelled);
    }
}

void SnackbarService::Impl::startItem(WindowState& state, Item item) {
    Ref<Window> window = state.window.lock();
    if (window == nullptr || window->isClosed()) {
        notifyClosed(item.request, SnackbarResult::Cancelled);
        return;
    }
    const SnackbarTicket ticket = item.ticket;
    const milliseconds timeout = item.timeout;
    Ref<Snackbar> snackbar(new Snackbar(window->dispatcher()));
    snackbar->text(item.request.message);
    snackbar->action(item.request.actionLabel);
    snackbar->closeIcon(wantsCloseIcon(item.request, timeout));
    // 由服务统一计时：控件自身的自动收起关闭，避免两条计时器互相抢先。
    snackbar->duration(milliseconds::zero());
    snackbar->dismissOnEscape(true);
    Window* rawWindow = window.get();
    snackbar->onClosed([this, rawWindow, ticket](SnackbarResult result) {
        handleClosed(rawWindow, ticket, result);
    });

    state.current = std::move(item);
    state.snackbar = std::move(snackbar);
    state.timeout = timeout;
    state.remaining = timeout;
    state.deadline.reset();
    state.awaitingReveal = timeout > milliseconds::zero();
    state.paused = false;
    window->showSnackbar(state.snackbar);
    // 没有出现动画时不会有动画帧驱动服务：排一次很快的叫醒，让计时从那一帧开始。
    owner_->requestWindowFrame(*window, milliseconds{1});
}

void SnackbarService::Impl::pump(Window* rawWindow) {
    WindowState* state = findState(rawWindow);
    if (state == nullptr || state->current.has_value() || state->queue.empty()) {
        return;
    }
    Ref<Window> window = state->window.lock();
    if (window == nullptr || window->isClosed()) {
        return;
    }
    Item next = std::move(state->queue.front());
    state->queue.pop_front();
    startItem(*state, std::move(next));
}

void SnackbarService::Impl::handleClosed(Window* rawWindow, SnackbarTicket ticket,
                                         SnackbarResult result) {
    WindowState* state = findState(rawWindow);
    if (state == nullptr || !state->current.has_value() ||
        state->current->ticket != ticket) {
        return;
    }
    Item item = std::move(*state->current);
    state->current.reset();
    state->snackbar.reset();
    state->timeout = milliseconds::zero();
    state->remaining = FrameDuration::zero();
    state->deadline.reset();
    state->awaitingReveal = false;
    state->paused = false;

    // 保住窗口：回调可能释放调用方手里的最后一个引用。
    Ref<Window> window = state->window.lock();
    if (result == SnackbarResult::Action && item.request.onAction) {
        item.request.onAction();
    }
    notifyClosed(item.request, result);
    if (window != nullptr && !window->isClosed()) {
        pump(rawWindow);
    }
}

void SnackbarService::Impl::requestWake(WindowState& state, FrameDuration remaining) {
    Ref<Window> window = state.window.lock();
    if (window == nullptr) {
        return;
    }
    owner_->requestWindowFrame(*window, toWakeDelay(remaining));
}

void SnackbarService::Impl::fireTimeout(WindowState& state) {
    if (Ref<Window> window = state.window.lock(); window != nullptr) {
        window->dismissSnackbar(SnackbarResult::TimedOut);
    }
}

void SnackbarService::Impl::tickState(WindowState& state, FrameTimePoint now) {
    if (!state.current.has_value() || state.snackbar == nullptr) {
        return;
    }
    if (state.timeout <= milliseconds::zero()) {
        return;
    }
    Snackbar& snackbar = *state.snackbar;
    if (snackbar.isClosed() || snackbar.isClosing()) {
        return;
    }
    if (state.awaitingReveal) {
        if (snackbar.revealProgress() < 0.999f) {
            return;
        }
        state.awaitingReveal = false;
        state.remaining = state.timeout;
        state.deadline.reset();
        state.paused = false;
    }
    const bool paused = snackbar.isPointerOver() || snackbar.isFocused();
    if (paused) {
        if (state.deadline.has_value()) {
            const FrameDuration left = *state.deadline - now;
            state.remaining = left > FrameDuration::zero() ? left : FrameDuration::zero();
            state.deadline.reset();
        }
        state.paused = true;
        return;
    }
    if (!state.deadline.has_value()) {
        state.paused = false;
        if (state.remaining <= FrameDuration::zero()) {
            fireTimeout(state);
            return;
        }
        state.deadline = now + state.remaining;
        requestWake(state, state.remaining);
        return;
    }
    if (now >= *state.deadline) {
        state.deadline.reset();
        state.remaining = FrameDuration::zero();
        fireTimeout(state);
    }
}

SnackbarTicket SnackbarService::Impl::show(Window& window, SnackbarRequest request) {
    if (window.isClosed()) {
        throw Error{ErrorCode::InvalidHandle, "cannot show a snackbar on a closed window"};
    }
    Window* rawWindow = &window;
    WindowState& state = stateFor(window);
    const milliseconds timeout = resolveTimeout(request);
    const SnackbarPolicy policy = request.policy;
    const std::string key = request.key;

    if (policy == SnackbarPolicy::Replace) {
        std::deque<Item> dropped = std::move(state.queue);
        state.queue.clear();
        for (Item& item : dropped) {
            notifyClosed(item.request, SnackbarResult::Replaced);
        }
        WindowState* current = findState(rawWindow);
        if (current == nullptr) {
            return {};
        }
        Item item{nextTicket(), std::move(request), timeout};
        const SnackbarTicket ticket = item.ticket;
        current->queue.push_front(std::move(item));
        if (current->current.has_value()) {
            if (current->snackbar != nullptr && !current->snackbar->isClosing() &&
                !current->snackbar->isClosed()) {
                window.dismissSnackbar(SnackbarResult::Replaced);
            }
            return ticket;
        }
        pump(rawWindow);
        return ticket;
    }

    if (policy == SnackbarPolicy::Coalesce && !key.empty()) {
        if (state.current.has_value() && state.current->request.key == key &&
            state.snackbar != nullptr && !state.snackbar->isClosing() &&
            !state.snackbar->isClosed()) {
            Item previous = std::move(*state.current);
            Item item{nextTicket(), std::move(request), timeout};
            const SnackbarTicket ticket = item.ticket;
            Ref<Snackbar> snackbar = state.snackbar;
            snackbar->text(item.request.message);
            snackbar->action(item.request.actionLabel);
            snackbar->closeIcon(wantsCloseIcon(item.request, timeout));
            snackbar->onClosed([this, rawWindow, ticket](SnackbarResult result) {
                handleClosed(rawWindow, ticket, result);
            });
            state.current = std::move(item);
            state.timeout = timeout;
            state.remaining = timeout;
            state.deadline.reset();
            state.awaitingReveal = false;
            state.paused = false;
            notifyClosed(previous.request, SnackbarResult::Replaced);
            if (WindowState* refreshed = findState(rawWindow);
                refreshed != nullptr && refreshed->current.has_value() &&
                refreshed->current->ticket == ticket) {
                refreshed->remaining = timeout;
                refreshed->deadline.reset();
                refreshed->paused = false;
                if (timeout > milliseconds::zero()) {
                    refreshed->deadline = FrameClock::now() + timeout;
                    requestWake(*refreshed, timeout);
                }
            }
            return ticket;
        }
        for (auto it = state.queue.begin(); it != state.queue.end(); ++it) {
            if (it->request.key == key) {
                Item previous = std::move(*it);
                Item item{nextTicket(), std::move(request), timeout};
                const SnackbarTicket ticket = item.ticket;
                *it = std::move(item);
                notifyClosed(previous.request, SnackbarResult::Replaced);
                return ticket;
            }
        }
    }

    Item item{nextTicket(), std::move(request), timeout};
    const SnackbarTicket ticket = item.ticket;
    enqueue(state, std::move(item));
    pump(rawWindow);
    return ticket;
}

void SnackbarService::Impl::dismiss(SnackbarTicket ticket, SnackbarResult result) {
    if (!ticket) {
        return;
    }
    for (const std::unique_ptr<WindowState>& holder : states_) {
        if (holder == nullptr) {
            continue;
        }
        WindowState* state = holder.get();
        if (state->current.has_value() && state->current->ticket == ticket) {
            if (Ref<Window> window = state->window.lock();
                window != nullptr && !window->isClosed()) {
                window->dismissSnackbar(result);
            }
            return;
        }
        for (auto it = state->queue.begin(); it != state->queue.end(); ++it) {
            if (it->ticket == ticket) {
                Item item = std::move(*it);
                state->queue.erase(it);
                notifyClosed(item.request, result);
                return;
            }
        }
    }
}

void SnackbarService::Impl::dismissCurrent(Window& window, SnackbarResult result) {
    WindowState* state = findState(&window);
    if (state == nullptr || !state->current.has_value()) {
        return;
    }
    if (!window.isClosed()) {
        window.dismissSnackbar(result);
    }
}

void SnackbarService::Impl::dismissAll(Window& window, SnackbarResult result) {
    WindowState* state = findState(&window);
    if (state == nullptr) {
        return;
    }
    std::deque<Item> pending = std::move(state->queue);
    state->queue.clear();
    const bool hasCurrent = state->current.has_value();
    if (hasCurrent && !window.isClosed()) {
        window.dismissSnackbar(result);
    }
    for (Item& item : pending) {
        notifyClosed(item.request, result);
    }
}

void SnackbarService::Impl::dismissAll(SnackbarResult result) {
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
            dismissAll(*window, result);
        }
    }
}

bool SnackbarService::Impl::isShowing(const Window& window) const noexcept {
    const WindowState* state = findState(&window);
    return state != nullptr && state->current.has_value() && state->snackbar != nullptr &&
           !state->snackbar->isClosing() && !state->snackbar->isClosed();
}

std::size_t SnackbarService::Impl::queuedCount(const Window& window) const noexcept {
    const WindowState* state = findState(&window);
    return state != nullptr ? state->queue.size() : 0;
}

SnackbarTicket SnackbarService::Impl::currentTicket(const Window& window) const noexcept {
    const WindowState* state = findState(&window);
    if (state == nullptr || !state->current.has_value()) {
        return {};
    }
    return state->current->ticket;
}

std::optional<milliseconds> SnackbarService::Impl::nextWake(const Window& window) const {
    const WindowState* state = findState(&window);
    if (state == nullptr || !state->current.has_value() || state->snackbar == nullptr) {
        return std::nullopt;
    }
    if (state->timeout <= milliseconds::zero() || state->awaitingReveal || state->paused) {
        return std::nullopt;
    }
    if (state->snackbar->isClosing() || state->snackbar->isClosed()) {
        return std::nullopt;
    }
    if (!state->deadline.has_value()) {
        return std::nullopt;
    }
    const FrameDuration left = *state->deadline - FrameClock::now();
    return toWakeDelay(left > FrameDuration::zero() ? left : FrameDuration::zero());
}

void SnackbarService::Impl::tick(FrameTimePoint now) {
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

void SnackbarService::Impl::tickWindow(Window& window, FrameTimePoint now) {
    WindowState* state = findState(&window);
    if (state != nullptr) {
        tickState(*state, now);
    }
}

void SnackbarService::Impl::windowClosing(Window& window) {
    std::unique_ptr<WindowState> state;
    for (auto it = states_.begin(); it != states_.end(); ++it) {
        if (*it != nullptr && (*it)->raw == &window) {
            state = std::move(*it);
            states_.erase(it);
            break;
        }
    }
    owner_->bindWindow(window, false);
    if (state == nullptr) {
        return;
    }
    std::optional<Item> current = std::move(state->current);
    std::deque<Item> pending = std::move(state->queue);
    state->current.reset();
    state->queue.clear();
    if (state->snackbar != nullptr) {
        // 窗口即将摘除控件：先让控件安静结束，结果由请求回调统一报告。
        state->snackbar->onClosed(nullptr);
        state->snackbar->complete(SnackbarResult::Cancelled);
        state->snackbar.reset();
    }
    if (current.has_value()) {
        notifyClosed(current->request, SnackbarResult::Cancelled);
    }
    for (Item& item : pending) {
        notifyClosed(item.request, SnackbarResult::Cancelled);
    }
}

SnackbarService::SnackbarService() : impl_(std::make_unique<Impl>(*this)) {}

SnackbarService::~SnackbarService() = default;

SnackbarTicket SnackbarService::show(SnackbarRequest request, Window* target) {
    Window* window = target;
    if (window == nullptr) {
        if (Application* application = Application::currentOrNull(); application != nullptr) {
            window = application->activeWindow();
        }
    }
    if (window == nullptr) {
        throw Error{ErrorCode::InvalidHandle, "no active window is available for the snackbar"};
    }
    return impl_->show(*window, std::move(request));
}

void SnackbarService::dismiss(SnackbarTicket ticket, SnackbarResult result) {
    impl_->dismiss(ticket, result);
}

void SnackbarService::dismissCurrent(Window& window, SnackbarResult result) {
    impl_->dismissCurrent(window, result);
}

void SnackbarService::dismissAll(Window& window, SnackbarResult result) {
    impl_->dismissAll(window, result);
}

void SnackbarService::dismissAll(SnackbarResult result) { impl_->dismissAll(result); }

bool SnackbarService::isShowing(const Window& window) const noexcept {
    return impl_->isShowing(window);
}

std::size_t SnackbarService::queuedCount(const Window& window) const noexcept {
    return impl_->queuedCount(window);
}

SnackbarTicket SnackbarService::currentTicket(const Window& window) const noexcept {
    return impl_->currentTicket(window);
}

std::size_t SnackbarService::maxQueued() const noexcept { return impl_->maxQueued; }

void SnackbarService::maxQueued(std::size_t value) noexcept { impl_->maxQueued = value; }

void SnackbarService::tick(FrameTimePoint now) { impl_->tick(now); }

void SnackbarService::tickWindow(Window& window, FrameTimePoint now) {
    impl_->tickWindow(window, now);
}

void SnackbarService::windowClosing(Window& window) { impl_->windowClosing(window); }

void SnackbarService::bindWindow(Window& window, bool bind) {
    window.bindSnackbarService(bind ? this : nullptr);
}

void SnackbarService::requestWindowFrame(Window& window, milliseconds delay) {
    window.requestSnackbarFrame(delay);
}

std::optional<milliseconds> SnackbarService::nextWake(const Window& window) const {
    return impl_->nextWake(window);
}

} // namespace jewel
