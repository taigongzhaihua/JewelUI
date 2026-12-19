#include "ui/page_host.hpp"

#include <jewel/ui/content_control.hpp>
#include <jewel/ui/input.hpp>

#include <algorithm>
#include <utility>

#include "ui/input_internal.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {
namespace {

// 每个页面槽的容器：只有一个子节点（页面根控件），铺满自己的内容盒。
// 作为独立容器存在，保活的页面才能各自挂着自己的页面树。
class PageSlot final : public ContentControl {
public:
    PageSlot() noexcept { focusable(false); }
    explicit PageSlot(Dispatcher& dispatcher) : ContentControl(dispatcher) { focusable(false); }

    static TypeId typeTag() noexcept { return typeIdOf<PageSlot>(); }
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(PageSlot)
};

} // namespace

PageHost::PageHost() noexcept { detail::WidgetAccess::ownChildTree(*this); }

PageHost::PageHost(Dispatcher& dispatcher) : Widget(dispatcher) {
    detail::WidgetAccess::ownChildTree(*this);
}

PageHost::~PageHost() { clear(); }

PageHost::Slot* PageHost::find(std::size_t id) {
    const auto found = std::find_if(slots_.begin(), slots_.end(),
                                    [id](const Slot& slot) { return slot.id == id; });
    return found == slots_.end() ? nullptr : &*found;
}

const PageHost::Slot* PageHost::find(std::size_t id) const {
    const auto found = std::find_if(slots_.begin(), slots_.end(),
                                    [id](const Slot& slot) { return slot.id == id; });
    return found == slots_.end() ? nullptr : &*found;
}

bool PageHost::hasSlot(std::size_t slot) const { return find(slot) != nullptr; }

const Element& PageHost::slotPage(std::size_t slot) const {
    const Slot* entry = find(slot);
    if (entry != nullptr) {
        return entry->page;
    }
    static const Element empty;
    return empty;
}

Ref<Widget> PageHost::slotView(std::size_t slot) const {
    const Slot* entry = find(slot);
    if (entry == nullptr || entry->host == nullptr || entry->host->children().empty()) {
        return {};
    }
    return entry->host->children().front();
}

std::size_t PageHost::createSlot(Element page, Ref<Widget> instance) {
    // 槽标识只增不减：调用方可以安全地把旧标识当成"已释放"处理。
    static thread_local std::size_t nextId = 1;
    Slot slot;
    slot.id = nextId++;
    slot.page = std::move(page);
    slot.instance = std::move(instance);
    slots_.push_back(std::move(slot));
    return slots_.back().id;
}

void PageHost::ensureHost(Slot& slot) {
    if (slot.host != nullptr || !isAttached()) {
        return;
    }
    slot.host = Ref<Widget>(new PageSlot(dispatcher()));
    slot.host->visibility(Visibility::Collapsed);
    std::vector<Ref<Widget>> next(children().begin(), children().end());
    next.push_back(slot.host);
    detail::WidgetAccess::setChildren(*this, std::move(next));
}

void PageHost::mountIfNeeded(Slot& slot) {
    if (slot.mounted || slot.host == nullptr) {
        return;
    }
    if (slot.instance != nullptr) {
        detail::WidgetAccess::setChildren(*slot.host, {slot.instance});
        detail::WidgetAccess::setLoaded(*slot.instance, slot.host->isLoaded());
        if (slot.page.isValid()) {
            reconciler_.reconcile(slot.page, *slot.instance);
        } else if (!slot.instance->declaredChildren().empty()) {
            reconciler_.reconcile(Element(*slot.instance), *slot.instance);
        } else {
            reconciler_.mountHosted(*slot.instance);
        }
    } else {
        reconciler_.reconcileChild(slot.page, *slot.host);
    }
    slot.mounted = true;
}

void PageHost::reconcile(Slot& slot) {
    if (slot.host == nullptr) {
        return;
    }
    reconciler_.reconcileChild(slot.page, *slot.host);
    slot.mounted = true;
    invalidateMeasure();
}

void PageHost::updateSlot(std::size_t slot, Element page) {
    Slot* entry = find(slot);
    if (entry == nullptr) {
        return;
    }
    entry->page = std::move(page);
    if (entry->mounted) {
        reconcile(*entry);
        return;
    }
    if (active_ == slot) {
        ensureHost(*entry);
        mountIfNeeded(*entry);
        invalidateMeasure();
    }
}

void PageHost::clearFocusInside(Widget& root) {
    InputRouter* router = detail::InputAccess::router(*this);
    if (router == nullptr) {
        return;
    }
    Widget* focused = router->focus().focused();
    for (Widget* node = focused; node != nullptr; node = node->parent()) {
        if (node == &root) {
            router->focus().clear();
            return;
        }
    }
}

void PageHost::activate(std::size_t slot) {
    if (slot != kNoSlot && find(slot) == nullptr) {
        return;
    }
    if (active_ == slot) {
        if (slot != kNoSlot) {
            Slot* entry = find(slot);
            ensureHost(*entry);
            mountIfNeeded(*entry);
            if (entry->host != nullptr) {
                entry->host->visibility(Visibility::Visible);
            }
        }
        return;
    }
    if (active_ != kNoSlot) {
        if (Slot* previous = find(active_); previous != nullptr && previous->host != nullptr) {
            clearFocusInside(*previous->host);
            previous->host->visibility(Visibility::Collapsed);
        }
    }
    active_ = slot;
    if (slot != kNoSlot) {
        Slot* entry = find(slot);
        ensureHost(*entry);
        mountIfNeeded(*entry);
        if (entry->host != nullptr) {
            entry->host->visibility(Visibility::Visible);
        }
    }
    detail::invalidateMeasureAndPaint(*this);
}

void PageHost::releaseSlot(std::size_t slot) {
    const auto found = std::find_if(slots_.begin(), slots_.end(),
                                    [slot](const Slot& entry) { return entry.id == slot; });
    if (found == slots_.end()) {
        return;
    }
    Ref<Widget> host = found->host;
    const bool wasActive = active_ == slot;
    if (wasActive) {
        active_ = kNoSlot;
    }
    // 移除槽容器之前先让协调器卸载页面子树，`onUnmounted` 才会派发。
    if (host != nullptr) {
        if (wasActive) {
            clearFocusInside(*host);
        }
        reconciler_.reconcileChild(Element{}, *host);
        std::vector<Ref<Widget>> next;
        next.reserve(children().size());
        for (const Ref<Widget>& child : children()) {
            if (child.get() != host.get()) {
                next.push_back(child);
            }
        }
        detail::WidgetAccess::setChildren(*this, std::move(next));
    }
    slots_.erase(found);
    detail::invalidateMeasureAndPaint(*this);
}

void PageHost::clear() {
    std::vector<std::size_t> ids;
    ids.reserve(slots_.size());
    for (const Slot& slot : slots_) {
        ids.push_back(slot.id);
    }
    for (const std::size_t id : ids) {
        releaseSlot(id);
    }
}

Size PageHost::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    Size desired;
    for (const Ref<Widget>& child : children()) {
        if (!child->participatesInLayout()) {
            continue;
        }
        const Size size = detail::measureWidget(*child, inner);
        desired.width = (std::max)(desired.width, size.width);
        desired.height = (std::max)(desired.height, size.height);
    }
    return desired;
}

void PageHost::arrange(Rect finalRect) {
    (void)finalRect;
    const Rect content = contentSlot();
    for (const Ref<Widget>& child : children()) {
        if (!child->participatesInLayout()) {
            continue;
        }
        detail::arrangeWidget(*child, content);
    }
}

} // namespace jewel
