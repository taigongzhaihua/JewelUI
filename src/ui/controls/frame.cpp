#include <jewel/ui/controls/frame.hpp>
#include <jewel/core/result.hpp>

#include <jewel/ui/templates/control_template.hpp>
#include <jewel/ui/templates/template_part.hpp>

#include <algorithm>
#include <utility>

#include "ui/page_host.hpp"
#include "ui/templates/template_instantiation.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {
namespace {

struct JournalEntry {
    Element page;
    Ref<Page> instance;
    std::size_t slot = PageHost::kNoSlot;
};

} // namespace

class Frame::Impl {
public:
    void ensureParts(Frame& frame) {
        if (pageHost != nullptr || !frame.isAttached()) {
            return;
        }
        detail::TemplateAccess::applyTemplate(frame);
    }

    void bindSlots() {
        if (pageHost == nullptr) {
            return;
        }
        const auto bind = [this](JournalEntry& entry) {
            if (entry.slot == PageHost::kNoSlot || !pageHost->hasSlot(entry.slot)) {
                entry.slot = pageHost->createSlot(entry.page, entry.instance);
            }
        };
        for (JournalEntry& entry : back) {
            bind(entry);
        }
        for (JournalEntry& entry : forward) {
            bind(entry);
        }
        if (hasCurrent) {
            bind(current);
        }
    }

    void releaseEntry(const JournalEntry& entry) {
        if (pageHost != nullptr && entry.slot != PageHost::kNoSlot) {
            pageHost->releaseSlot(entry.slot);
        }
    }

    void activateCurrent() {
        if (pageHost == nullptr) {
            return;
        }
        pageHost->activate(hasCurrent ? current.slot : PageHost::kNoSlot);
    }

    bool notifyNavigating(NavigationEventArgs& args) {
        if (navigating) {
            navigating(args);
        }
        return args.cancel;
    }

    void notifyNavigated(NavigationEventArgs& args) {
        if (navigated) {
            navigated(args);
        }
    }

    std::vector<JournalEntry> back;
    std::vector<JournalEntry> forward;
    JournalEntry current;
    bool hasCurrent = false;
    PageHost* pageHost = nullptr;
    NavigationHandler navigating;
    NavigationHandler navigated;
};

Frame::Frame() : impl_(std::make_unique<Impl>()) { focusable(false); }

Frame::Frame(Dispatcher& dispatcher) : Control(dispatcher), impl_(std::make_unique<Impl>()) {
    focusable(false);
}

Frame::~Frame() = default;

ControlTemplate Frame::buildDefaultTemplate() const {
    Element host = Element(PageHost()).withPart(std::string(kPageHostPart));
    ControlTemplate tmpl{std::move(host)};
    tmpl.part(std::string(kPageHostPart), PageHost::typeTag());
    return tmpl;
}

void Frame::onApplyTemplate() {
    // 新模板带来新的承载件：旧槽随旧部件一起销毁，所有历史项重新建槽再恢复当前页。
    impl_->pageHost = part<PageHost>(kPageHostPart);
    for (JournalEntry& entry : impl_->back) {
        entry.slot = PageHost::kNoSlot;
    }
    for (JournalEntry& entry : impl_->forward) {
        entry.slot = PageHost::kNoSlot;
    }
    impl_->current.slot = PageHost::kNoSlot;
    impl_->bindSlots();
    impl_->activateCurrent();
}

void Frame::ensureParts() { impl_->ensureParts(*this); }

bool Frame::navigateTo(Element page) {
    return navigate(std::move(page), {});
}

Dispatcher& Frame::pageDispatcher() const {
    if (!isAttached()) {
        throw LogicError("Frame::navigateTo<TPage>() requires a dispatcher");
    }
    return dispatcher();
}

bool Frame::navigatePage(Ref<Page> page) {
    Element snapshot = *page;
    return navigate(std::move(snapshot), std::move(page));
}

bool Frame::navigate(Element page, Ref<Page> instance) {
    if (!page.isValid()) {
        return false;
    }
    ensureParts();
    impl_->bindSlots();

    NavigationEventArgs args;
    args.direction = NavigationDirection::New;
    args.from = impl_->hasCurrent ? impl_->current.page : Element{};
    args.to = page;
    if (impl_->notifyNavigating(args)) {
        return false;
    }

    if (impl_->hasCurrent) {
        impl_->back.push_back(impl_->current);
    }
    for (const JournalEntry& entry : impl_->forward) {
        impl_->releaseEntry(entry);
    }
    impl_->forward.clear();

    JournalEntry next;
    next.page = page;
    next.instance = std::move(instance);
    if (impl_->pageHost != nullptr) {
        next.slot = impl_->pageHost->createSlot(page, next.instance);
    }
    impl_->current = std::move(next);
    impl_->hasCurrent = true;
    impl_->activateCurrent();
    impl_->notifyNavigated(args);
    return true;
}

bool Frame::canGoBack() const { return impl_ != nullptr && !impl_->back.empty(); }

bool Frame::canGoForward() const { return impl_ != nullptr && !impl_->forward.empty(); }

bool Frame::goBack() {
    ensureParts();
    impl_->bindSlots();
    if (impl_->back.empty()) {
        return false;
    }
    const JournalEntry target = impl_->back.back();
    NavigationEventArgs args;
    args.direction = NavigationDirection::Back;
    args.from = impl_->hasCurrent ? impl_->current.page : Element{};
    args.to = target.page;
    if (impl_->notifyNavigating(args)) {
        return false;
    }
    if (impl_->hasCurrent) {
        impl_->forward.push_back(impl_->current);
    }
    impl_->back.pop_back();
    impl_->current = target;
    impl_->hasCurrent = true;
    impl_->activateCurrent();
    impl_->notifyNavigated(args);
    return true;
}

bool Frame::goForward() {
    ensureParts();
    impl_->bindSlots();
    if (impl_->forward.empty()) {
        return false;
    }
    const JournalEntry target = impl_->forward.back();
    NavigationEventArgs args;
    args.direction = NavigationDirection::Forward;
    args.from = impl_->hasCurrent ? impl_->current.page : Element{};
    args.to = target.page;
    if (impl_->notifyNavigating(args)) {
        return false;
    }
    if (impl_->hasCurrent) {
        impl_->back.push_back(impl_->current);
    }
    impl_->forward.pop_back();
    impl_->current = target;
    impl_->hasCurrent = true;
    impl_->activateCurrent();
    impl_->notifyNavigated(args);
    return true;
}

void Frame::clearHistory() {
    ensureParts();
    impl_->bindSlots();
    for (const JournalEntry& entry : impl_->back) {
        impl_->releaseEntry(entry);
    }
    impl_->back.clear();
    for (const JournalEntry& entry : impl_->forward) {
        impl_->releaseEntry(entry);
    }
    impl_->forward.clear();
}

Element Frame::currentPage() const {
    return impl_->hasCurrent ? impl_->current.page : Element{};
}

Page* Frame::currentPageView() const {
    if (!impl_->hasCurrent || impl_->pageHost == nullptr) {
        return nullptr;
    }
    return dynamic_cast<Page*>(impl_->pageHost->slotView(impl_->current.slot).get());
}

bool Frame::hasPage() const { return impl_->hasCurrent; }

std::size_t Frame::backDepth() const { return impl_->back.size(); }

std::size_t Frame::forwardDepth() const { return impl_->forward.size(); }

std::shared_ptr<const detail::ElementPayload> Frame::snapshotPayload() const {
    return std::make_shared<detail::EventPayload>(nullptr, TypeId{},
        [before = impl_->navigating, after = impl_->navigated](Widget& widget) {
            dynamic_cast<Frame&>(widget).onNavigating(before).onNavigated(after);
        });
}

Frame& Frame::onNavigating(NavigationHandler handler) {
    impl_->navigating = std::move(handler);
    return *this;
}

Frame& Frame::onNavigated(NavigationHandler handler) {
    impl_->navigated = std::move(handler);
    return *this;
}

Size Frame::measure(Size availableSize) {
    ensureParts();
    const Size inner = contentConstraint(availableSize);
    Size desired;
    for (const Ref<Widget>& child : children()) {
        const Size size = detail::measureWidget(*child, inner);
        desired.width = (std::max)(desired.width, size.width);
        desired.height = (std::max)(desired.height, size.height);
    }
    return desired;
}

void Frame::arrange(Rect finalRect) {
    (void)finalRect;
    const Rect content = contentSlot();
    for (const Ref<Widget>& child : children()) {
        detail::arrangeWidget(*child, content);
    }
}

} // namespace jewel
