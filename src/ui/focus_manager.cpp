#include <jewel/ui/control.hpp>
#include <jewel/ui/input.hpp>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

#include "ui/input_internal.hpp"

namespace jewel {

namespace {

// 按视觉（声明）顺序深度优先排列的可获得焦点控件。
void collectFocusable(Widget& widget, std::vector<Ref<Widget>>& chain) {
    if (!widget.isVisible()) {
        return;
    }
    if (detail::InputAccess::isFocusable(widget)) {
        chain.push_back(detail::acquireWidget(&widget));
    }
    for (const Ref<Widget>& child : widget.children()) {
        collectFocusable(*child, chain);
    }
}

} // namespace

class FocusManager::Impl {
public:
    explicit Impl(Widget& root) : root_(&root) {}

    Widget* focused() const {
        if (focused_.expired()) {
            return nullptr;
        }
        Widget* widget = focusedRaw_;
        // A widget removed from the tree keeps existing but must not keep focus.
        return detail::widgetPath(*root_, *widget).empty() ? nullptr : widget;
    }

    std::vector<Ref<Widget>> tabChain() const {
        std::vector<Ref<Widget>> chain;
        collectFocusable(*root_, chain);
        std::stable_sort(
            chain.begin(), chain.end(), [](const Ref<Widget>& lhs, const Ref<Widget>& rhs) {
                return detail::InputAccess::tabIndex(*lhs) < detail::InputAccess::tabIndex(*rhs);
            });
        return chain;
    }

    void set(Widget* next) {
        Widget* current = focused();
        if (current == next) {
            return;
        }
        Ref<Widget> previous = focused_.expired() ? Ref<Widget>{} : focused_.lock();
        Ref<Widget> target = detail::acquireWidget(next);
        focused_ = WeakRef<Widget>(target);
        focusedRaw_ = target.get();

        if (previous) {
            setFlag(*previous, false);
            notify(*previous, false);
        }
        if (target) {
            setFlag(*target, true);
            notify(*target, true);
        }
        if (focusHandler_) {
            focusHandler_(target.get());
        }
    }

    Widget& root() const noexcept { return *root_; }

    void setFocusHandler(std::function<void(Widget*)> handler) {
        focusHandler_ = std::move(handler);
    }

private:
    static void setFlag(Widget& widget, bool focused) {
        if (auto* control = dynamic_cast<Control*>(&widget); control != nullptr) {
            detail::InputAccess::setFocused(*control, focused);
        }
    }

    // 把焦点变化从根节点向下路由到获得或失去焦点的控件，使容器能对后代获得
    // 焦点作出反应。
    void notify(Widget& widget, bool gained) {
        FocusEventArgs args;
        args.focused = gained;
        detail::routeToFocus(
            *root_, &widget, args, [](Widget& node, std::size_t, FocusEventArgs& event) {
                detail::InputAccess::dispatchFocus(node, event);
            });
    }

    Widget* root_ = nullptr;
    WeakRef<Widget> focused_;
    Widget* focusedRaw_ = nullptr;
    // “焦点控件变了”的回调，由窗口设置（见 `FocusManager::onFocusChanged`）。
    std::function<void(Widget*)> focusHandler_;
};

FocusManager::FocusManager(Widget& root) : impl_(std::make_unique<Impl>(root)) {}

FocusManager::~FocusManager() = default;

Widget& FocusManager::root() const noexcept {
    return impl_->root();
}

Widget* FocusManager::focused() const {
    return impl_->focused();
}

std::vector<Ref<Widget>> FocusManager::tabChain() const {
    return impl_->tabChain();
}

bool FocusManager::focus(Widget& widget) {
    if (!detail::InputAccess::isFocusable(widget)) {
        return false;
    }
    if (detail::widgetPath(impl_->root(), widget).empty()) {
        return false;
    }
    impl_->set(&widget);
    return true;
}

bool FocusManager::focusNext() {
    const std::vector<Ref<Widget>> chain = impl_->tabChain();
    if (chain.empty()) {
        return false;
    }
    Widget* current = impl_->focused();
    std::size_t next = 0;
    if (current != nullptr) {
        const auto found =
            std::find_if(chain.begin(), chain.end(), [current](const Ref<Widget>& entry) {
                return entry.get() == current;
            });
        next = found == chain.end()
                   ? 0
                   : (static_cast<std::size_t>(found - chain.begin()) + 1) % chain.size();
    }
    impl_->set(chain[next].get());
    return true;
}

bool FocusManager::focusPrevious() {
    const std::vector<Ref<Widget>> chain = impl_->tabChain();
    if (chain.empty()) {
        return false;
    }
    Widget* current = impl_->focused();
    std::size_t previous = chain.size() - 1;
    if (current != nullptr) {
        const auto found =
            std::find_if(chain.begin(), chain.end(), [current](const Ref<Widget>& entry) {
                return entry.get() == current;
            });
        if (found != chain.end()) {
            const std::size_t index = static_cast<std::size_t>(found - chain.begin());
            previous = index == 0 ? chain.size() - 1 : index - 1;
        }
    }
    impl_->set(chain[previous].get());
    return true;
}

void FocusManager::clear() {
    impl_->set(nullptr);
}

void FocusManager::onFocusChanged(std::function<void(Widget*)> handler) {
    impl_->setFocusHandler(std::move(handler));
}

} // namespace jewel
