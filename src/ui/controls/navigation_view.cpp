#include <jewel/ui/controls/navigation_view.hpp>
#include <jewel/core/result.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/control_paint.hpp>
#include <jewel/ui/controls/icon_button.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/panel.hpp>
#include <jewel/ui/templates/control_template.hpp>
#include <jewel/ui/templates/template_part.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "ui/element_payloads.hpp"
#include "ui/input_internal.hpp"
#include "ui/page_host.hpp"
#include "ui/templates/template_instantiation.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {
namespace {

constexpr std::string_view kContentHostPart = "PART_ContentHost";
constexpr std::string_view kHeaderHostPart = "PART_HeaderHost";
constexpr std::string_view kContentTogglePart = "PART_ContentToggle";
constexpr std::string_view kScrimPart = "PART_Scrim";
constexpr std::string_view kPaneBackdropPart = "PART_PaneBackdrop";
constexpr std::string_view kPanePart = "PART_Pane";
constexpr std::string_view kPaneTogglePart = "PART_PaneToggle";
constexpr std::string_view kPaneHeaderHostPart = "PART_PaneHeaderHost";
constexpr std::string_view kSearchBoxPart = "PART_SearchBox";
constexpr std::string_view kItemsHostPart = "PART_ItemsHost";
constexpr std::string_view kFooterItemsHostPart = "PART_FooterItemsHost";
constexpr std::string_view kPaneFooterHostPart = "PART_PaneFooterHost";

constexpr float kUnbounded = std::numeric_limits<float>::infinity();
constexpr float kPaneHeaderHeight = 56.0f;
constexpr float kToggleSize = 40.0f;
constexpr float kContentHeaderMinHeight = 48.0f;
constexpr float kCompactThreshold = 640.0f;
constexpr float kLeftThreshold = 1000.0f;
constexpr float kWheelStep = 48.0f;
constexpr float kPaneSearchMargin = 12.0f;
constexpr float kPaneHeaderInset = 8.0f;

// 模板根：除了挂住各个部件，还负责画整块导航视图的底色（带模板的控件自身不绘制）。
class NavigationViewStage final : public Control {
public:
    NavigationViewStage() { init(); }
    explicit NavigationViewStage(Dispatcher& dispatcher) : Control(dispatcher) { init(); }

    static TypeId typeTag() noexcept { return typeIdOf<NavigationViewStage>(); }
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(NavigationViewStage)

    using Painter = std::function<void(PaintContext&, const Rect&)>;
    void setPainter(Painter painter) {
        painter_ = std::move(painter);
        invalidatePaint();
    }

protected:
    void paint(PaintContext& context) override {
        if (painter_) {
            painter_(context, localBounds());
        }
    }

private:
    void init() { focusable(false); }

    Painter painter_;
};

class NavigationPaneBackdrop final : public Control {
public:
    NavigationPaneBackdrop() { init(); }
    explicit NavigationPaneBackdrop(Dispatcher& dispatcher) : Control(dispatcher) { init(); }

    static TypeId typeTag() noexcept { return typeIdOf<NavigationPaneBackdrop>(); }
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(NavigationPaneBackdrop)

    using Painter = std::function<void(PaintContext&, const Rect&)>;
    void setPainter(Painter painter) {
        painter_ = std::move(painter);
        invalidatePaint();
    }

protected:
    void paint(PaintContext& context) override {
        if (painter_) {
            painter_(context, localBounds());
        }
    }

private:
    void init() {
        focusable(false);
        hitTestVisible(false);
    }

    Painter painter_;
};

class NavigationPaneScrim final : public Control {
public:
    NavigationPaneScrim() { init(); }
    explicit NavigationPaneScrim(Dispatcher& dispatcher) : Control(dispatcher) { init(); }

    static TypeId typeTag() noexcept { return typeIdOf<NavigationPaneScrim>(); }
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(NavigationPaneScrim)

    using Painter = std::function<void(PaintContext&, const Rect&)>;
    void setPainter(Painter painter) {
        painter_ = std::move(painter);
        invalidatePaint();
    }
    void setDismissHandler(std::function<void()> handler) { dismiss_ = std::move(handler); }

protected:
    void paint(PaintContext& context) override {
        if (painter_) {
            painter_(context, localBounds());
        }
    }

    void onPointerEvent(PointerEventArgs& args) override {
        if (args.phase != RoutingPhase::Target) {
            return;
        }
        if (args.action == PointerAction::Cancel) {
            if (!pressed_) {
                return;
            }
            pressed_ = false;
            releasePointer();
            args.handled = true;
            return;
        }
        if (args.button != PointerButton::Left) {
            return;
        }
        if (args.action == PointerAction::Down) {
            pressed_ = true;
            capturePointer();
            args.handled = true;
            return;
        }
        if (args.action == PointerAction::Up) {
            if (!pressed_) {
                return;
            }
            args.handled = true;
            const bool inside = localBounds().contains(args.position);
            pressed_ = false;
            releasePointer();
            if (inside && dismiss_) {
                dismiss_();
            }
        }
    }

private:
    void init() { focusable(false); }

    Painter painter_;
    std::function<void()> dismiss_;
    bool pressed_ = false;
};

// 导航条目宿主：竖排一组 `ListItem`，支持滚轮滚动与把聚焦项滚进可视区。
class NavigationItemHost final : public Control {
public:
    NavigationItemHost() { init(); }
    explicit NavigationItemHost(Dispatcher& dispatcher) : Control(dispatcher) { init(); }

    static TypeId typeTag() noexcept { return typeIdOf<NavigationItemHost>(); }
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(NavigationItemHost)

    void setItems(const std::vector<Ref<ListItem>>& items) {
        std::vector<Ref<Widget>> children;
        children.reserve(items.size());
        for (const Ref<ListItem>& item : items) {
            if (item != nullptr) {
                children.emplace_back(item);
            }
        }
        setChildren(std::move(children));
        scrollOffset_ = 0.0f;
        contentHeight_ = 0.0f;
        invalidateMeasure();
        invalidatePaint();
    }

    void ensureVisible(const Widget& child) {
        if (child.parent() != this) {
            return;
        }
        float y = 0.0f;
        bool found = false;
        float childHeight = 0.0f;
        for (const Ref<Widget>& candidate : children()) {
            if (candidate == nullptr || !candidate->participatesInLayout()) {
                continue;
            }
            const Size outer = candidate->margin().grow(candidate->desiredSize());
            if (candidate.get() == &child) {
                found = true;
                childHeight = outer.height;
                break;
            }
            y += outer.height;
        }
        if (!found) {
            return;
        }
        float next = scrollOffset_;
        if (y < next) {
            next = y;
        } else if (viewportHeight_ > 0.0f && y + childHeight > next + viewportHeight_) {
            next = y + childHeight - viewportHeight_;
        }
        const float maxOffset = (std::max)(contentHeight_ - viewportHeight_, 0.0f);
        next = std::clamp(next, 0.0f, maxOffset);
        if (next != scrollOffset_) {
            scrollOffset_ = next;
            invalidateArrange();
        }
    }

protected:
    Size measure(Size availableSize) override {
        float totalHeight = 0.0f;
        float widest = 0.0f;
        for (const Ref<Widget>& child : children()) {
            if (child == nullptr || !child->participatesInLayout()) {
                continue;
            }
            const Size desired =
                detail::measureWidget(*child, Size{availableSize.width, kUnbounded});
            const Size outer = child->margin().grow(desired);
            widest = (std::max)(widest, outer.width);
            totalHeight += outer.height;
        }
        contentHeight_ = totalHeight;
        viewportHeight_ = std::isfinite(availableSize.height)
                              ? (std::max)(availableSize.height, 0.0f)
                              : totalHeight;
        const float maxOffset = (std::max)(contentHeight_ - viewportHeight_, 0.0f);
        scrollOffset_ = std::clamp(scrollOffset_, 0.0f, maxOffset);
        return Size{widest, totalHeight};
    }

    void arrange(Rect finalRect) override {
        (void)finalRect;
        const float width = (std::max)(localBounds().width, 0.0f);
        viewportHeight_ = (std::max)(localBounds().height, 0.0f);
        float y = -scrollOffset_;
        float content = 0.0f;
        for (const Ref<Widget>& child : children()) {
            if (child == nullptr || !child->participatesInLayout()) {
                continue;
            }
            const Size desired = child->desiredSize();
            const Thickness margin = child->margin();
            const Size outer = margin.grow(desired);
            const float childWidth = (std::max)(width - margin.left - margin.right, 0.0f);
            detail::arrangeWidget(*child,
                                  Rect{margin.left, y + margin.top, childWidth, desired.height});
            y += outer.height;
            content += outer.height;
        }
        contentHeight_ = content;
        const float maxOffset = (std::max)(contentHeight_ - viewportHeight_, 0.0f);
        scrollOffset_ = std::clamp(scrollOffset_, 0.0f, maxOffset);
    }

    void onPointerEvent(PointerEventArgs& args) override {
        if (args.action != PointerAction::Wheel) {
            return;
        }
        if (args.phase != RoutingPhase::Target && args.phase != RoutingPhase::Bubble) {
            return;
        }
        const float maxOffset = (std::max)(contentHeight_ - viewportHeight_, 0.0f);
        if (maxOffset <= 0.0f) {
            return;
        }
        const float next =
            std::clamp(scrollOffset_ - args.wheelDelta * kWheelStep, 0.0f, maxOffset);
        if (next != scrollOffset_) {
            scrollOffset_ = next;
            invalidateArrange();
            args.handled = true;
        }
    }

private:
    void init() {
        focusable(false);
        clipToBounds(true);
    }

    float scrollOffset_ = 0.0f;
    float contentHeight_ = 0.0f;
    float viewportHeight_ = 0.0f;
};

// 面板骨架：开合按钮、面板标题、搜索框、主条目、页脚条目与面板底栏。
class NavigationPaneHost final : public Panel {
public:
    NavigationPaneHost() noexcept = default;
    explicit NavigationPaneHost(Dispatcher& dispatcher) : Panel(dispatcher) {}

    static TypeId typeTag() noexcept { return typeIdOf<NavigationPaneHost>(); }
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(NavigationPaneHost)

    void bindParts(IconButton* toggle,
                   PageHost* header,
                   SearchBox* search,
                   NavigationItemHost* items,
                   NavigationItemHost* footerItems,
                   PageHost* paneFooter) {
        toggle_ = toggle;
        headerHost_ = header;
        searchBox_ = search;
        itemsHost_ = items;
        footerItemsHost_ = footerItems;
        paneFooterHost_ = paneFooter;
        invalidateMeasure();
    }

    void setPresentation(bool compact, bool searchVisible) {
        if (compact_ == compact && searchVisible_ == searchVisible) {
            return;
        }
        compact_ = compact;
        searchVisible_ = searchVisible;
        invalidateMeasure();
    }

protected:
    Size measure(Size availableSize) override {
        const float width = std::isfinite(availableSize.width)
                                ? (std::max)(availableSize.width, 0.0f)
                                : 0.0f;
        if (toggle_ != nullptr) {
            detail::measureWidget(*toggle_, Size{kToggleSize, kToggleSize});
        }

        const bool showHeader = !compact_ && headerHost_ != nullptr &&
                                headerHost_->activeSlot() != PageHost::kNoSlot;
        if (headerHost_ != nullptr) {
            headerHost_->visibility(showHeader ? Visibility::Visible : Visibility::Collapsed);
        }
        headerHeight_ = kPaneHeaderHeight;
        if (showHeader) {
            const Size headerDesired = detail::measureWidget(
                *headerHost_, Size{(std::max)(width - kPaneHeaderInset - 48.0f, 0.0f),
                                   kUnbounded});
            headerHeight_ = (std::max)(kPaneHeaderHeight, headerDesired.height + 8.0f);
        }

        const bool showSearch = !compact_ && searchVisible_ && searchBox_ != nullptr;
        if (searchBox_ != nullptr) {
            searchBox_->visibility(showSearch ? Visibility::Visible : Visibility::Collapsed);
        }
        searchHeight_ = 0.0f;
        if (showSearch) {
            const Size searchDesired = detail::measureWidget(
                *searchBox_,
                Size{(std::max)(width - 2.0f * kPaneSearchMargin, 0.0f), kUnbounded});
            searchHeight_ = searchDesired.height;
        }

        const bool showFooter = !compact_ && paneFooterHost_ != nullptr &&
                                paneFooterHost_->activeSlot() != PageHost::kNoSlot;
        if (paneFooterHost_ != nullptr) {
            paneFooterHost_->visibility(showFooter ? Visibility::Visible : Visibility::Collapsed);
        }
        footerHeight_ = 0.0f;
        if (showFooter) {
            const Size footerDesired =
                detail::measureWidget(*paneFooterHost_, Size{width, kUnbounded});
            footerHeight_ = footerDesired.height;
        }

        footerItemsHeight_ = 0.0f;
        if (footerItemsHost_ != nullptr) {
            const Size footerItemsDesired =
                detail::measureWidget(*footerItemsHost_, Size{width, kUnbounded});
            footerItemsHeight_ = footerItemsDesired.height;
        }

        const float top =
            headerHeight_ + (showSearch ? searchHeight_ + 8.0f : 0.0f);
        const float bottom = footerHeight_ + footerItemsHeight_;
        const float remaining = std::isfinite(availableSize.height)
                                    ? (std::max)(availableSize.height - top - bottom, 0.0f)
                                    : kUnbounded;
        if (itemsHost_ != nullptr) {
            detail::measureWidget(*itemsHost_, Size{width, remaining});
        }
        const float contentHeight =
            top + bottom +
            (itemsHost_ != nullptr ? itemsHost_->desiredSize().height : 0.0f);
        const float desiredWidth =
            std::isfinite(availableSize.width) ? width : (std::max)(width, 0.0f);
        const float desiredHeight =
            std::isfinite(availableSize.height) ? availableSize.height : contentHeight;
        return Size{desiredWidth, desiredHeight};
    }

    void arrange(Rect finalRect) override {
        (void)finalRect;
        const float width = (std::max)(localBounds().width, 0.0f);
        const float height = (std::max)(localBounds().height, 0.0f);
        if (compact_) {
            if (toggle_ != nullptr) {
                detail::arrangeWidget(*toggle_,
                                      Rect{(width - kToggleSize) * 0.5f, 8.0f, kToggleSize,
                                           kToggleSize});
            }
            const float top = headerHeight_;
            const float footerH =
                (std::min)(footerItemsHeight_, (std::max)(height - top, 0.0f));
            const float footerY = height - footerH;
            if (footerItemsHost_ != nullptr) {
                detail::arrangeWidget(*footerItemsHost_,
                                      Rect{0.0f, footerY, width, footerH});
            }
            if (itemsHost_ != nullptr) {
                detail::arrangeWidget(
                    *itemsHost_, Rect{0.0f, top, width, (std::max)(footerY - top, 0.0f)});
            }
            return;
        }

        if (toggle_ != nullptr) {
            detail::arrangeWidget(*toggle_, Rect{8.0f, 8.0f, kToggleSize, kToggleSize});
        }
        if (headerHost_ != nullptr && headerHost_->isVisible()) {
            detail::arrangeWidget(
                *headerHost_,
                Rect{56.0f, 4.0f, (std::max)(width - 64.0f, 0.0f),
                     (std::max)(headerHeight_ - 8.0f, 0.0f)});
        }
        float y = headerHeight_;
        if (searchBox_ != nullptr && searchBox_->isVisible() && searchHeight_ > 0.0f) {
            y += 4.0f;
            detail::arrangeWidget(
                *searchBox_,
                Rect{kPaneSearchMargin, y,
                     (std::max)(width - 2.0f * kPaneSearchMargin, 0.0f), searchHeight_});
            y += searchHeight_ + 4.0f;
        }
        float bottom = height;
        if (paneFooterHost_ != nullptr && paneFooterHost_->isVisible() && footerHeight_ > 0.0f) {
            const float h = (std::min)(footerHeight_, (std::max)(bottom - y, 0.0f));
            bottom -= h;
            detail::arrangeWidget(*paneFooterHost_, Rect{0.0f, bottom, width, h});
        }
        if (footerItemsHost_ != nullptr && footerItemsHeight_ > 0.0f) {
            const float h =
                (std::min)(footerItemsHeight_, (std::max)(bottom - y, 0.0f));
            bottom -= h;
            detail::arrangeWidget(*footerItemsHost_, Rect{0.0f, bottom, width, h});
        }
        if (itemsHost_ != nullptr) {
            detail::arrangeWidget(
                *itemsHost_, Rect{0.0f, y, width, (std::max)(bottom - y, 0.0f)});
        }
    }

private:
    IconButton* toggle_ = nullptr;
    PageHost* headerHost_ = nullptr;
    SearchBox* searchBox_ = nullptr;
    NavigationItemHost* itemsHost_ = nullptr;
    NavigationItemHost* footerItemsHost_ = nullptr;
    PageHost* paneFooterHost_ = nullptr;
    bool compact_ = false;
    bool searchVisible_ = false;
    float headerHeight_ = kPaneHeaderHeight;
    float searchHeight_ = 0.0f;
    float footerHeight_ = 0.0f;
    float footerItemsHeight_ = 0.0f;
};

} // namespace

class NavigationView::Impl {
public:
    void ensureParts(NavigationView& self) {
        if (paneHost != nullptr || !self.isAttached()) {
            return;
        }
        detail::TemplateAccess::applyTemplate(self);
    }

    Widget* templateRoot = nullptr;
    NavigationPaneHost* paneHost = nullptr;
    NavigationPaneBackdrop* paneBackdrop = nullptr;
    NavigationPaneScrim* scrim = nullptr;
    IconButton* paneToggle = nullptr;
    IconButton* contentToggle = nullptr;
    PageHost* paneHeaderHost = nullptr;
    PageHost* paneFooterHost = nullptr;
    SearchBox* searchBox = nullptr;
    NavigationItemHost* itemsHost = nullptr;
    NavigationItemHost* footerItemsHost = nullptr;
    PageHost* headerHost = nullptr;
    PageHost* contentHost = nullptr;

    std::size_t paneHeaderSlot = PageHost::kNoSlot;
    std::size_t paneFooterSlot = PageHost::kNoSlot;
    std::size_t headerSlot = PageHost::kNoSlot;
    std::size_t contentSlot = PageHost::kNoSlot;

    float contentHeaderHeight = 0.0f;
};

NavigationView::NavigationView() : impl_(std::make_unique<Impl>()) { init(); }

NavigationView::NavigationView(Dispatcher& dispatcher)
    : Control(dispatcher), impl_(std::make_unique<Impl>()) {
    init();
}

NavigationView::~NavigationView() = default;

void NavigationView::init() {
    focusable(false);
    paneProgress_.onChanged([this] { onPaneProgressChanged(); });
    paneProgress_.set(paneOpen_ ? 1.0f : 0.0f);
}

NavigationViewPaneDisplayMode NavigationView::effectivePaneDisplayMode() const noexcept {
    return resolvedMode_;
}

bool NavigationView::isOverlayMode() const noexcept {
    return resolvedMode_ == NavigationViewPaneDisplayMode::LeftMinimal;
}

bool NavigationView::isCompactMode() const noexcept {
    return resolvedMode_ == NavigationViewPaneDisplayMode::LeftCompact;
}

float NavigationView::currentPaneWidth() const noexcept {
    const float closed = isCompactMode() ? compactPaneLength_ : 0.0f;
    const float progress = std::clamp(paneProgress_.get(), 0.0f, 1.0f);
    return closed + (openPaneLength_ - closed) * progress;
}

style::NavigationViewView NavigationView::view() const {
    return style::NavigationViewView{
        .theme = theme(),
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .overlay = isOverlayMode(),
        .compact = compactPresentation_,
        .reveal = std::clamp(paneProgress_.get(), 0.0f, 1.0f),
    };
}

void NavigationView::animatePaneProgress() {
    const float target = paneOpen_ ? 1.0f : 0.0f;
    if (paneAnimation_.isValid()) {
        paneAnimation_.cancel();
    }
    const detail::AnimMotion motion = detail::motionOf(
        theme(), paneOpen_ ? style::MotionToken::StandardDecelerate
                           : style::MotionToken::StandardAccelerate);
    if (!(motion.duration > anim::Duration::zero())) {
        paneProgress_.set(target);
        return;
    }
    paneAnimation_ = animate(anim::tween(paneProgress_, target, motion.duration, motion.easing));
}

void NavigationView::onPaneProgressChanged() {
    syncVisualState();
    if (impl_ != nullptr) {
        if (impl_->paneBackdrop != nullptr) {
            impl_->paneBackdrop->invalidatePaint();
        }
        if (impl_->scrim != nullptr) {
            impl_->scrim->invalidatePaint();
        }
    }
    invalidateMeasure();
    invalidatePaint();
}

void NavigationView::updateAdaptiveMode(float availableWidth) {
    NavigationViewPaneDisplayMode next = displayMode_;
    if (next == NavigationViewPaneDisplayMode::Auto) {
        if (!std::isfinite(availableWidth) || availableWidth >= kLeftThreshold) {
            next = NavigationViewPaneDisplayMode::Left;
        } else if (availableWidth >= kCompactThreshold) {
            next = NavigationViewPaneDisplayMode::LeftCompact;
        } else {
            next = NavigationViewPaneDisplayMode::LeftMinimal;
        }
    }
    const bool first = !hasMeasured_;
    const bool changed = next != resolvedMode_;
    resolvedMode_ = next;
    hasMeasured_ = true;
    lastAvailableWidth_ = availableWidth;
    if (displayMode_ == NavigationViewPaneDisplayMode::Auto && (first || changed)) {
        const bool shouldOpen = resolvedMode_ == NavigationViewPaneDisplayMode::Left;
        if (paneOpen_ != shouldOpen) {
            paneOpen_ = shouldOpen;
            animatePaneProgress();
            notifyPropertyChanged(IsPaneOpenKey);
        }
    }
}

void NavigationView::syncVisualState() {
    if (impl_ == nullptr || impl_->paneHost == nullptr) {
        return;
    }
    const float progress = std::clamp(paneProgress_.get(), 0.0f, 1.0f);
    const float paneWidth = currentPaneWidth();
    const bool paneVisible = paneWidth > 0.0f;
    impl_->paneHost->visibility(paneVisible ? Visibility::Visible : Visibility::Collapsed);
    if (impl_->paneBackdrop != nullptr) {
        impl_->paneBackdrop->visibility(paneVisible ? Visibility::Visible
                                                    : Visibility::Collapsed);
        impl_->paneBackdrop->invalidatePaint();
    }
    setCompactPresentation(isCompactMode() && progress < 0.5f);
    if (impl_->paneToggle != nullptr) {
        impl_->paneToggle->visibility(paneToggleVisible_ ? Visibility::Visible
                                                         : Visibility::Collapsed);
    }
    const bool contentToggleVisible =
        paneToggleVisible_ && paneWidth <= 0.5f && impl_->contentToggle != nullptr;
    if (impl_->contentToggle != nullptr) {
        impl_->contentToggle->visibility(contentToggleVisible ? Visibility::Visible
                                                              : Visibility::Collapsed);
    }
    if (impl_->scrim != nullptr) {
        const bool scrimVisible = isOverlayMode() && progress > 0.0f && paneVisible;
        impl_->scrim->visibility(scrimVisible ? Visibility::Visible : Visibility::Collapsed);
        impl_->scrim->hitTestVisible(scrimVisible && paneOpen_ && isEnabled());
        impl_->scrim->invalidatePaint();
    }
    if (!paneOpen_ && !isCompactMode()) {
        if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr) {
            Widget* focused = router->focus().focused();
            for (Widget* node = focused; node != nullptr; node = node->parent()) {
                if (node == impl_->paneHost) {
                    (void)router->focus().clear();
                    break;
                }
            }
        }
    }
    syncPartState();
}

void NavigationView::invalidatePresentation() {
    syncVisualState();
    invalidateMeasure();
    invalidatePaint();
}

void NavigationView::syncPartState() {
    if (impl_ == nullptr) {
        return;
    }
    if (impl_->searchBox != nullptr) {
        impl_->searchBox->placeholder(searchPlaceholder_);
        impl_->searchBox->text(searchText_);
    }
}

void NavigationView::syncSlots() {
    impl_->ensureParts(*this);
    const auto sync = [this](PageHost* host, std::size_t& slot, const Element& element) {
        if (host == nullptr) {
            return;
        }
        if (element.isValid()) {
            if (slot == PageHost::kNoSlot || !host->hasSlot(slot)) {
                slot = host->createSlot(element);
            } else {
                host->updateSlot(slot, element);
            }
            host->activate(slot);
        } else {
            if (slot != PageHost::kNoSlot) {
                host->releaseSlot(slot);
                slot = PageHost::kNoSlot;
            }
            host->activate(PageHost::kNoSlot);
        }
    };
    if (contentView_ != nullptr && impl_->contentHost != nullptr) {
        PageHost& host = *impl_->contentHost;
        if (host.slotView(impl_->contentSlot) != contentView_) {
            host.releaseSlot(impl_->contentSlot);
            impl_->contentSlot = host.createSlot({}, contentView_);
            host.activate(impl_->contentSlot);
        }
    } else {
        sync(impl_->contentHost, impl_->contentSlot, content_);
    }
    sync(impl_->headerHost, impl_->headerSlot, header_);
    sync(impl_->paneHeaderHost, impl_->paneHeaderSlot, paneHeader_);
    sync(impl_->paneFooterHost, impl_->paneFooterSlot, paneFooter_);
}

void NavigationView::syncItems() {
    impl_->ensureParts(*this);
    const int previous = selectedIndex_;
    const int count = static_cast<int>(itemCount());
    if (selectedIndex_ >= count) {
        selectedIndex_ = -1;
    }
    if (impl_->itemsHost != nullptr) {
        impl_->itemsHost->setItems(items_);
    }
    if (impl_->footerItemsHost != nullptr) {
        impl_->footerItemsHost->setItems(footerItems_);
    }

    const WeakRef<Widget> guard = weakSelf();
    int global = 0;
    const auto bind = [&guard, &global](const Ref<ListItem>& item) {
        const int index = global++;
        if (item == nullptr) {
            return;
        }
        item->onClick([guard, index](const RoutedEventArgs&) {
            const Ref<Widget> alive = guard.lock();
            if (alive == nullptr) {
                return;
            }
            if (auto* view = dynamic_cast<NavigationView*>(alive.get()); view != nullptr) {
                view->activateItem(index);
            }
        });
    };
    for (const Ref<ListItem>& item : items_) {
        bind(item);
    }
    for (const Ref<ListItem>& item : footerItems_) {
        bind(item);
    }
    applyItemPresentation();
    if (selectedIndex_ != previous) {
        notifyPropertyChanged(SelectedIndexKey);
    }
    invalidateMeasure();
    invalidatePaint();
}

void NavigationView::applyItemPresentation() {
    const char* variant = compactPresentation_ ? "navigation-compact" : "navigation";
    int global = 0;
    const auto apply = [this, variant, &global](const Ref<ListItem>& item) {
        const int index = global++;
        if (item == nullptr) {
            return;
        }
        item->variant(variant);
        item->showDivider(false);
        item->selected(index == selectedIndex_);
    };
    for (const Ref<ListItem>& item : items_) {
        apply(item);
    }
    for (const Ref<ListItem>& item : footerItems_) {
        apply(item);
    }
}

void NavigationView::applySelection() {
    int global = 0;
    const auto apply = [this, &global](const Ref<ListItem>& item) {
        const int index = global++;
        if (item != nullptr) {
            item->selected(index == selectedIndex_);
        }
    };
    for (const Ref<ListItem>& item : items_) {
        apply(item);
    }
    for (const Ref<ListItem>& item : footerItems_) {
        apply(item);
    }
}

void NavigationView::setCompactPresentation(bool compact) {
    if (impl_ != nullptr && impl_->paneHost != nullptr) {
        impl_->paneHost->setPresentation(compact, searchVisible_);
    }
    if (compactPresentation_ == compact) {
        return;
    }
    compactPresentation_ = compact;
    applyItemPresentation();
    invalidateMeasure();
    invalidatePaint();
}

void NavigationView::togglePaneFromUser() {
    if (!isEnabled() || !paneToggleVisible_) {
        return;
    }
    const bool next = !paneOpen_;
    isPaneOpen(next);
    PaneOpenHandler handler = paneOpenChanged_;
    if (handler) {
        handler(next);
    }
}

void NavigationView::dismissPaneFromUser() {
    if (!isEnabled() || !paneOpen_ || !isOverlayMode()) {
        return;
    }
    isPaneOpen(false);
    PaneOpenHandler handler = paneOpenChanged_;
    if (handler) {
        handler(false);
    }
}

void NavigationView::activateItem(int index) {
    if (!isEnabled() || index < 0 || static_cast<std::size_t>(index) >= itemCount()) {
        return;
    }
    ListItem* item = itemAt(static_cast<std::size_t>(index));
    if (item == nullptr || !item->isEnabled()) {
        return;
    }
    const WeakRef<Widget> guard = weakSelf();
    if (selectedIndex_ != index) {
        selectedIndex_ = index;
        applySelection();
        invalidatePaint();
        notifyPropertyChanged(SelectedIndexKey);
        SelectionHandler handler = selectionChanged_;
        if (handler) {
            handler(index);
            if (guard.lock() == nullptr) {
                return;
            }
        }
    }
    if (isOverlayMode() && paneOpen_) {
        isPaneOpen(false);
        PaneOpenHandler openHandler = paneOpenChanged_;
        if (openHandler) {
            openHandler(false);
            if (guard.lock() == nullptr) {
                return;
            }
        }
    }
    InvokeHandler handler = itemInvoked_;
    if (handler) {
        handler(index);
    }
}

void NavigationView::focusItem(ListItem& item) {
    if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr) {
        (void)router->focus().focus(item);
    }
    ensureItemVisible(item);
}

void NavigationView::ensureItemVisible(ListItem& item) {
    Widget* parent = item.parent();
    if (auto* host = dynamic_cast<NavigationItemHost*>(parent); host != nullptr) {
        host->ensureVisible(item);
    }
}

ListItem* NavigationView::itemAt(std::size_t index) const noexcept {
    if (index < items_.size()) {
        return items_[index].get();
    }
    index -= items_.size();
    if (index < footerItems_.size()) {
        return footerItems_[index].get();
    }
    return nullptr;
}

std::size_t NavigationView::itemCount() const noexcept {
    return items_.size() + footerItems_.size();
}

ListItem* NavigationView::selectedItem() const noexcept {
    if (selectedIndex_ < 0) {
        return nullptr;
    }
    return itemAt(static_cast<std::size_t>(selectedIndex_));
}

NavigationView& NavigationView::paneDisplayMode(NavigationViewPaneDisplayMode value) {
    return static_cast<NavigationView&>(setProperty(PaneDisplayModeKey, value));
}

void NavigationView::writePaneDisplayMode(NavigationViewPaneDisplayMode value) {
    if (displayMode_ == value) {
        return;
    }
    displayMode_ = value;
    if (value != NavigationViewPaneDisplayMode::Auto) {
        resolvedMode_ = value;
    }
    hasMeasured_ = false;
    invalidatePresentation();
}

NavigationView& NavigationView::isPaneOpen(bool value) {
    return static_cast<NavigationView&>(setProperty(IsPaneOpenKey, value));
}

void NavigationView::writePaneOpen(bool value) {
    if (paneOpen_ == value) {
        return;
    }
    paneOpen_ = value;
    animatePaneProgress();
    invalidatePresentation();
}

NavigationView& NavigationView::openPaneLength(float value) {
    return static_cast<NavigationView&>(setProperty(OpenPaneLengthKey, value));
}

void NavigationView::writeOpenPaneLength(float value) {
    const float clamped = std::isfinite(value) && value > 0.0f ? value : 0.0f;
    if (openPaneLength_ == clamped) {
        return;
    }
    openPaneLength_ = clamped;
    invalidatePresentation();
}

NavigationView& NavigationView::compactPaneLength(float value) {
    return static_cast<NavigationView&>(setProperty(CompactPaneLengthKey, value));
}

void NavigationView::writeCompactPaneLength(float value) {
    const float clamped = std::isfinite(value) && value > 0.0f ? value : 0.0f;
    if (compactPaneLength_ == clamped) {
        return;
    }
    compactPaneLength_ = clamped;
    invalidatePresentation();
}

NavigationView& NavigationView::paneToggleVisible(bool value) {
    return static_cast<NavigationView&>(setProperty(PaneToggleVisibleKey, value));
}

void NavigationView::writePaneToggleVisible(bool value) {
    if (paneToggleVisible_ == value) {
        return;
    }
    paneToggleVisible_ = value;
    invalidatePresentation();
}

NavigationView& NavigationView::paneHeader(Element value) {
    return static_cast<NavigationView&>(setProperty(PaneHeaderKey, std::move(value)));
}

void NavigationView::writePaneHeader(Element value) {
    if (paneHeader_ == value) {
        return;
    }
    paneHeader_ = std::move(value);
    syncSlots();
    invalidateMeasure();
    invalidatePaint();
}

NavigationView& NavigationView::paneFooter(Element value) {
    return static_cast<NavigationView&>(setProperty(PaneFooterKey, std::move(value)));
}

void NavigationView::writePaneFooter(Element value) {
    if (paneFooter_ == value) {
        return;
    }
    paneFooter_ = std::move(value);
    syncSlots();
    invalidateMeasure();
    invalidatePaint();
}

NavigationView& NavigationView::header(Element value) {
    return static_cast<NavigationView&>(setProperty(HeaderKey, std::move(value)));
}

void NavigationView::writeHeader(Element value) {
    if (header_ == value) {
        return;
    }
    header_ = std::move(value);
    syncSlots();
    invalidateMeasure();
    invalidatePaint();
}

NavigationView& NavigationView::content(Element value) {
    return static_cast<NavigationView&>(setProperty(ContentKey, std::move(value)));
}

void NavigationView::writeContent(Element value) {
    if (contentView_ == nullptr && content_ == value) {
        return;
    }
    if (contentView_ != nullptr && impl_->contentHost != nullptr) {
        impl_->contentHost->releaseSlot(impl_->contentSlot);
        impl_->contentSlot = PageHost::kNoSlot;
    }
    contentView_.reset();
    content_ = std::move(value);
    syncSlots();
    invalidateMeasure();
    invalidatePaint();
}

NavigationView& NavigationView::content(Ref<Widget> value) {
    return static_cast<NavigationView&>(setProperty(ContentViewKey, std::move(value)));
}

void NavigationView::writeContentView(Ref<Widget> value) {
    if (value == nullptr) {
        writeContent({});
        return;
    }
    if (value == contentView_) {
        return;
    }
    if (!value->isAttached() || (isAttached() && (&value->dispatcher() != &dispatcher() ||
        value->parent() != nullptr || value.get() == this))) {
        throw LogicError("NavigationView content requires an unparented widget on the same dispatcher");
    }
    content_ = {};
    contentView_ = std::move(value);
    syncSlots();
    invalidateMeasure();
    invalidatePaint();
}

NavigationView& NavigationView::items(std::vector<Ref<ListItem>> value) {
    return static_cast<NavigationView&>(setProperty(ItemsKey, std::move(value)));
}

void NavigationView::writeItems(std::vector<Ref<ListItem>> value) {
    if (items_ == value) {
        return;
    }
    items_ = std::move(value);
    syncItems();
}

NavigationView& NavigationView::footerItems(std::vector<Ref<ListItem>> value) {
    return static_cast<NavigationView&>(setProperty(FooterItemsKey, std::move(value)));
}

void NavigationView::writeFooterItems(std::vector<Ref<ListItem>> value) {
    if (footerItems_ == value) {
        return;
    }
    footerItems_ = std::move(value);
    syncItems();
}

NavigationView& NavigationView::selectedIndex(int value) {
    return static_cast<NavigationView&>(setProperty(SelectedIndexKey, value));
}

void NavigationView::writeSelectedIndex(int value) {
    if (value < 0 || static_cast<std::size_t>(value) >= itemCount() ||
        itemAt(static_cast<std::size_t>(value)) == nullptr) {
        value = -1;
    }
    if (selectedIndex_ == value) {
        return;
    }
    selectedIndex_ = value;
    applySelection();
    invalidatePaint();
}

NavigationView& NavigationView::onSelectionChanged(SelectionHandler handler) {
    selectionChanged_ = std::move(handler);
    return *this;
}

NavigationView& NavigationView::onItemInvoked(InvokeHandler handler) {
    itemInvoked_ = std::move(handler);
    return *this;
}

NavigationView& NavigationView::onPaneOpenChanged(PaneOpenHandler handler) {
    paneOpenChanged_ = std::move(handler);
    return *this;
}

NavigationView& NavigationView::searchVisible(bool value) {
    return static_cast<NavigationView&>(setProperty(SearchVisibleKey, value));
}

void NavigationView::writeSearchVisible(bool value) {
    if (searchVisible_ == value) {
        return;
    }
    searchVisible_ = value;
    if (impl_ != nullptr && impl_->paneHost != nullptr) {
        impl_->paneHost->setPresentation(compactPresentation_, searchVisible_);
    }
    invalidateMeasure();
    invalidatePaint();
}

NavigationView& NavigationView::searchPlaceholder(std::string value) {
    return static_cast<NavigationView&>(setProperty(SearchPlaceholderKey, std::move(value)));
}

void NavigationView::writeSearchPlaceholder(std::string value) {
    if (searchPlaceholder_ == value) {
        return;
    }
    searchPlaceholder_ = std::move(value);
    if (impl_ != nullptr && impl_->searchBox != nullptr) {
        impl_->searchBox->placeholder(searchPlaceholder_);
    }
    invalidatePaint();
}

NavigationView& NavigationView::searchText(std::string value) {
    return static_cast<NavigationView&>(setProperty(SearchTextKey, std::move(value)));
}

void NavigationView::writeSearchText(std::string value) {
    if (searchText_ == value) {
        return;
    }
    searchText_ = std::move(value);
    if (impl_ != nullptr && impl_->searchBox != nullptr) {
        impl_->searchBox->text(searchText_);
    }
    invalidatePaint();
}

NavigationView& NavigationView::onSearchTextChanged(TextHandler handler) {
    searchTextChanged_ = std::move(handler);
    return *this;
}

NavigationView& NavigationView::onSearchSubmitted(TextHandler handler) {
    searchSubmitted_ = std::move(handler);
    return *this;
}

ControlTemplate NavigationView::buildDefaultTemplate() const {
    const auto toggleIcon = [] {
        Element icon(VectorImage(style::standardIcon(style::StandardIcon::Menu)));
        return Element(IconButton(std::move(icon)));
    };
    NavigationPaneHost pane;
    pane.children({
        toggleIcon().withPart(std::string(kPaneTogglePart)),
        Element(PageHost()).withPart(std::string(kPaneHeaderHostPart)),
        Element(SearchBox()).withPart(std::string(kSearchBoxPart)),
        Element(NavigationItemHost()).withPart(std::string(kItemsHostPart)),
        Element(NavigationItemHost()).withPart(std::string(kFooterItemsHostPart)),
        Element(PageHost()).withPart(std::string(kPaneFooterHostPart)),
    });
    NavigationViewStage stage;
    stage.children({
        Element(PageHost()).withPart(std::string(kContentHostPart)),
        Element(PageHost()).withPart(std::string(kHeaderHostPart)),
        toggleIcon().withPart(std::string(kContentTogglePart)),
        Element(NavigationPaneScrim()).withPart(std::string(kScrimPart)),
        Element(NavigationPaneBackdrop()).withPart(std::string(kPaneBackdropPart)),
        Element(std::move(pane)).withPart(std::string(kPanePart)),
    });

    ControlTemplate tmpl{Element(std::move(stage))};
    tmpl.part(std::string(kContentHostPart), PageHost::typeTag());
    tmpl.part(std::string(kHeaderHostPart), PageHost::typeTag(), /*required=*/false);
    tmpl.part(std::string(kContentTogglePart), IconButton::typeTag(), /*required=*/false);
    tmpl.part(std::string(kScrimPart), NavigationPaneScrim::typeTag());
    tmpl.part(std::string(kPaneBackdropPart), NavigationPaneBackdrop::typeTag());
    tmpl.part(std::string(kPanePart), NavigationPaneHost::typeTag());
    tmpl.part(std::string(kPaneTogglePart), IconButton::typeTag(), /*required=*/false);
    tmpl.part(std::string(kPaneHeaderHostPart), PageHost::typeTag(), /*required=*/false);
    tmpl.part(std::string(kSearchBoxPart), SearchBox::typeTag(), /*required=*/false);
    tmpl.part(std::string(kItemsHostPart), NavigationItemHost::typeTag());
    tmpl.part(std::string(kFooterItemsHostPart), NavigationItemHost::typeTag());
    tmpl.part(std::string(kPaneFooterHostPart), PageHost::typeTag(), /*required=*/false);
    return tmpl;
}

void NavigationView::onApplyTemplate() {
    impl_->templateRoot = children().empty() ? nullptr : children().front().get();
    if (auto* stage = dynamic_cast<NavigationViewStage*>(impl_->templateRoot);
        stage != nullptr) {
        stage->setPainter([this](PaintContext& context, const Rect& bounds) {
            style::NavigationViewView snapshot = view();
            snapshot.bounds = bounds;
            visual_->paintBackground(context, snapshot);
        });
    }
    impl_->contentHost = part<PageHost>(kContentHostPart);
    impl_->headerHost = part<PageHost>(kHeaderHostPart);
    impl_->contentToggle = part<IconButton>(kContentTogglePart);
    impl_->scrim = part<NavigationPaneScrim>(kScrimPart);
    impl_->paneBackdrop = part<NavigationPaneBackdrop>(kPaneBackdropPart);
    impl_->paneHost = part<NavigationPaneHost>(kPanePart);
    impl_->paneToggle = part<IconButton>(kPaneTogglePart);
    impl_->paneHeaderHost = part<PageHost>(kPaneHeaderHostPart);
    impl_->searchBox = part<SearchBox>(kSearchBoxPart);
    impl_->itemsHost = part<NavigationItemHost>(kItemsHostPart);
    impl_->footerItemsHost = part<NavigationItemHost>(kFooterItemsHostPart);
    impl_->paneFooterHost = part<PageHost>(kPaneFooterHostPart);

    impl_->paneHeaderSlot = PageHost::kNoSlot;
    impl_->paneFooterSlot = PageHost::kNoSlot;
    impl_->headerSlot = PageHost::kNoSlot;
    impl_->contentSlot = PageHost::kNoSlot;

    if (impl_->paneHost != nullptr) {
        impl_->paneHost->bindParts(impl_->paneToggle, impl_->paneHeaderHost, impl_->searchBox,
                                   impl_->itemsHost, impl_->footerItemsHost,
                                   impl_->paneFooterHost);
        impl_->paneHost->clipToBounds(true);
    }
    if (impl_->contentHost != nullptr) {
        impl_->contentHost->clipToBounds(true);
    }
    if (impl_->headerHost != nullptr) {
        impl_->headerHost->clipToBounds(true);
    }
    if (impl_->paneHeaderHost != nullptr) {
        impl_->paneHeaderHost->clipToBounds(true);
    }
    if (impl_->paneFooterHost != nullptr) {
        impl_->paneFooterHost->clipToBounds(true);
    }

    const WeakRef<Widget> guard = weakSelf();
    const auto wireToggle = [guard](IconButton* button) {
        if (button == nullptr) {
            return;
        }
        button->onClick([guard](const RoutedEventArgs&) {
            const Ref<Widget> alive = guard.lock();
            if (alive == nullptr) {
                return;
            }
            if (auto* view = dynamic_cast<NavigationView*>(alive.get()); view != nullptr) {
                view->togglePaneFromUser();
            }
        });
    };
    wireToggle(impl_->paneToggle);
    wireToggle(impl_->contentToggle);

    if (impl_->searchBox != nullptr) {
        impl_->searchBox->onTextChanged([guard](const std::string& text) {
            const Ref<Widget> alive = guard.lock();
            if (alive == nullptr) {
                return;
            }
            auto* view = dynamic_cast<NavigationView*>(alive.get());
            if (view == nullptr) {
                return;
            }
            view->searchText_ = text;
            view->notifyPropertyChanged(SearchTextKey);
            TextHandler handler = view->searchTextChanged_;
            if (handler) {
                handler(text);
            }
        });
        impl_->searchBox->onSubmit([guard](const std::string& text) {
            const Ref<Widget> alive = guard.lock();
            if (alive == nullptr) {
                return;
            }
            auto* view = dynamic_cast<NavigationView*>(alive.get());
            if (view == nullptr) {
                return;
            }
            TextHandler handler = view->searchSubmitted_;
            if (handler) {
                handler(text);
            }
        });
    }

    if (impl_->paneBackdrop != nullptr) {
        impl_->paneBackdrop->setPainter([this](PaintContext& context, const Rect& bounds) {
            style::NavigationViewView snapshot = view();
            snapshot.bounds = bounds;
            visual_->paintPane(context, snapshot);
        });
    }
    if (impl_->scrim != nullptr) {
        impl_->scrim->setPainter([this](PaintContext& context, const Rect& bounds) {
            style::NavigationViewView snapshot = view();
            snapshot.bounds = bounds;
            visual_->paintScrim(context, snapshot);
        });
        impl_->scrim->setDismissHandler([this] { dismissPaneFromUser(); });
    }

    syncSlots();
    syncItems();
    syncPartState();
    syncVisualState();
    invalidateMeasure();
}

Size NavigationView::measure(Size availableSize) {
    impl_->ensureParts(*this);
    const Size inner = contentConstraint(availableSize);
    updateAdaptiveMode(inner.width);
    syncVisualState();

    const float paneWidth = currentPaneWidth();
    const bool paneVisible = paneWidth > 0.0f && impl_->paneHost != nullptr;
    Size paneDesired;
    if (paneVisible) {
        if (impl_->paneBackdrop != nullptr) {
            detail::measureWidget(*impl_->paneBackdrop, Size{paneWidth, inner.height});
        }
        paneDesired = detail::measureWidget(*impl_->paneHost, Size{paneWidth, inner.height});
    }

    const bool overlay = isOverlayMode();
    float contentWidth = inner.width;
    if (!overlay && paneVisible && std::isfinite(contentWidth)) {
        contentWidth = (std::max)(contentWidth - paneWidth, 0.0f);
    }

    const bool hasHeader = header_.isValid() && impl_->headerHost != nullptr;
    const bool showContentToggle =
        paneToggleVisible_ && currentPaneWidth() <= 0.5f && impl_->contentToggle != nullptr;
    impl_->contentHeaderHeight = 0.0f;
    if (hasHeader || showContentToggle) {
        float height = kContentHeaderMinHeight;
        if (hasHeader) {
            const float left = showContentToggle ? 56.0f : 16.0f;
            const float headerWidth =
                std::isfinite(contentWidth)
                    ? (std::max)(contentWidth - left - 16.0f, 0.0f)
                    : kUnbounded;
            const Size headerDesired =
                detail::measureWidget(*impl_->headerHost, Size{headerWidth, inner.height});
            height = (std::max)(kContentHeaderMinHeight, headerDesired.height + 8.0f);
        }
        impl_->contentHeaderHeight = height;
    }
    if (impl_->contentToggle != nullptr) {
        detail::measureWidget(*impl_->contentToggle, Size{kToggleSize, kToggleSize});
    }

    const float bodyHeight =
        std::isfinite(inner.height)
            ? (std::max)(inner.height - impl_->contentHeaderHeight, 0.0f)
            : kUnbounded;
    Size contentDesired;
    if (impl_->contentHost != nullptr) {
        contentDesired =
            detail::measureWidget(*impl_->contentHost, Size{contentWidth, bodyHeight});
    }
    if (impl_->scrim != nullptr) {
        detail::measureWidget(*impl_->scrim, inner);
    }

    Size desired = contentDesired;
    desired.height += impl_->contentHeaderHeight;
    if (!overlay && paneVisible) {
        desired.width += paneWidth;
        desired.height = (std::max)(desired.height, paneDesired.height);
    } else if (paneVisible) {
        desired.height = (std::max)(desired.height, paneDesired.height);
    }
    return desired;
}

void NavigationView::arrange(Rect finalRect) {
    (void)finalRect;
    impl_->ensureParts(*this);
    syncVisualState();
    const Rect content = contentSlot();
    if (impl_->templateRoot != nullptr) {
        detail::arrangeWidget(*impl_->templateRoot, content);
    }
    const float width = (std::max)(content.width, 0.0f);
    const float height = (std::max)(content.height, 0.0f);
    const bool overlay = isOverlayMode();
    const float paneWidth =
        (std::min)((std::max)(currentPaneWidth(), 0.0f), width);
    const bool paneVisible = paneWidth > 0.0f && impl_->paneHost != nullptr;
    Rect contentRect{0.0f, 0.0f, width, height};
    Rect paneRect{};
    if (paneVisible) {
        paneRect = Rect{0.0f, 0.0f, paneWidth, height};
        if (!overlay) {
            contentRect = Rect{paneWidth, 0.0f, (std::max)(width - paneWidth, 0.0f), height};
        }
    }

    const bool hasHeader = header_.isValid() && impl_->headerHost != nullptr;
    const bool showContentToggle =
        paneToggleVisible_ && currentPaneWidth() <= 0.5f && impl_->contentToggle != nullptr;
    const float headerHeight = impl_->contentHeaderHeight;

    if (impl_->contentToggle != nullptr) {
        if (showContentToggle) {
            detail::arrangeWidget(*impl_->contentToggle,
                                  Rect{contentRect.x + 8.0f,
                                       contentRect.y + (headerHeight - kToggleSize) * 0.5f,
                                       kToggleSize, kToggleSize});
        }
        impl_->contentToggle->visibility(showContentToggle ? Visibility::Visible
                                                           : Visibility::Collapsed);
    }
    if (impl_->headerHost != nullptr) {
        impl_->headerHost->visibility(hasHeader ? Visibility::Visible
                                                : Visibility::Collapsed);
        if (hasHeader) {
            const float left = showContentToggle ? 56.0f : 16.0f;
            detail::arrangeWidget(
                *impl_->headerHost,
                Rect{contentRect.x + left, contentRect.y + 4.0f,
                     (std::max)(contentRect.width - left - 16.0f, 0.0f),
                     (std::max)(headerHeight - 8.0f, 0.0f)});
        }
    }
    if (impl_->contentHost != nullptr) {
        detail::arrangeWidget(
            *impl_->contentHost,
            Rect{contentRect.x, contentRect.y + headerHeight, contentRect.width,
                 (std::max)(contentRect.height - headerHeight, 0.0f)});
    }
    if (impl_->scrim != nullptr && impl_->scrim->isVisible()) {
        detail::arrangeWidget(*impl_->scrim, Rect{0.0f, 0.0f, width, height});
    }
    if (paneVisible) {
        if (impl_->paneBackdrop != nullptr) {
            detail::arrangeWidget(*impl_->paneBackdrop, paneRect);
        }
        if (impl_->paneHost != nullptr) {
            detail::arrangeWidget(*impl_->paneHost, paneRect);
        }
    }
}

void NavigationView::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled()) {
        if (args.phase == RoutingPhase::Capture) {
            if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr) {
                Widget* focused = router->focus().focused();
                for (Widget* node = focused; node != nullptr; node = node->parent()) {
                    if (node == this) {
                        args.handled = true;
                        break;
                    }
                }
            }
        }
        return;
    }
    if (args.action != KeyAction::Down || args.handled) {
        return;
    }
    if (args.phase != RoutingPhase::Target && args.phase != RoutingPhase::Bubble) {
        return;
    }
    if (args.code == KeyCode::Escape) {
        if (isOverlayMode() && paneOpen_) {
            dismissPaneFromUser();
            args.handled = true;
        }
        return;
    }
    if (args.code != KeyCode::Up && args.code != KeyCode::Down && args.code != KeyCode::Home &&
        args.code != KeyCode::End) {
        return;
    }
    InputRouter* router = detail::InputAccess::router(*this);
    if (router == nullptr) {
        return;
    }
    Widget* focused = router->focus().focused();
    if (focused == nullptr) {
        return;
    }
    std::vector<ListItem*> order;
    const auto collect = [&order](const std::vector<Ref<ListItem>>& list) {
        for (const Ref<ListItem>& item : list) {
            if (item == nullptr || !item->isVisible() || !item->isEnabled() ||
                !item->isFocusable()) {
                continue;
            }
            order.push_back(item.get());
        }
    };
    collect(items_);
    collect(footerItems_);
    const auto found = std::find(order.begin(), order.end(), focused);
    if (found == order.end()) {
        return;
    }
    const std::size_t index = static_cast<std::size_t>(found - order.begin());
    std::size_t target = index;
    switch (args.code) {
    case KeyCode::Up:
        if (index == 0) {
            return;
        }
        target = index - 1;
        break;
    case KeyCode::Down:
        if (index + 1 >= order.size()) {
            return;
        }
        target = index + 1;
        break;
    case KeyCode::Home:
        target = 0;
        break;
    case KeyCode::End:
        target = order.size() - 1;
        break;
    default:
        return;
    }
    if (target == index) {
        return;
    }
    focusItem(*order[target]);
    args.handled = true;
}

void NavigationView::onEnabledChanged(bool enabled) {
    if (!enabled) {
        if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr) {
            Widget* focused = router->focus().focused();
            for (Widget* node = focused; node != nullptr; node = node->parent()) {
                if (node == this) {
                    (void)router->focus().clear();
                    break;
                }
            }
        }
    }
    syncVisualState();
    invalidatePaint();
}

void NavigationView::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, PaneDisplayModeKey, displayMode_);
    addProperty(properties, IsPaneOpenKey, paneOpen_);
    addProperty(properties, OpenPaneLengthKey, openPaneLength_);
    addProperty(properties, CompactPaneLengthKey, compactPaneLength_);
    addProperty(properties, PaneToggleVisibleKey, paneToggleVisible_);
    addProperty(properties, PaneHeaderKey, paneHeader_);
    addProperty(properties, PaneFooterKey, paneFooter_);
    addProperty(properties, HeaderKey, header_);
    if (contentView_ != nullptr) {
        addProperty(properties, ContentViewKey, contentView_);
    } else {
        addProperty(properties, ContentKey, content_);
    }
    addProperty(properties, SearchVisibleKey, searchVisible_);
    addProperty(properties, SearchPlaceholderKey, searchPlaceholder_);
    addProperty(properties, SearchTextKey, searchText_);
    // 条目必须先于选中下标应用，否则下标会先被当成越界而清成 -1。
    addProperty(properties, ItemsKey, items_);
    addProperty(properties, FooterItemsKey, footerItems_);
    addProperty(properties, SelectedIndexKey, selectedIndex_);
}

void NavigationView::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    onItemInvoked([command](int) { command(); });
}

std::shared_ptr<const detail::ElementPayload> NavigationView::snapshotPayload() const {
    auto payload = std::make_shared<detail::NavigationViewPayload>();
    payload->onSelectionChanged = selectionChanged_;
    payload->onItemInvoked = itemInvoked_;
    payload->onPaneOpenChanged = paneOpenChanged_;
    payload->onSearchTextChanged = searchTextChanged_;
    payload->onSearchSubmitted = searchSubmitted_;
    return payload;
}

void NavigationView::applyElement(const detail::ElementPayload& payload) {
    if (const auto* value = dynamic_cast<const detail::NavigationViewPayload*>(&payload);
        value != nullptr) {
        selectionChanged_ = value->onSelectionChanged;
        itemInvoked_ = value->onItemInvoked;
        paneOpenChanged_ = value->onPaneOpenChanged;
        searchTextChanged_ = value->onSearchTextChanged;
        searchSubmitted_ = value->onSearchSubmitted;
    }
}

} // namespace jewel
