#include <jewel/ui/controls/navigation_view.hpp>
#include <jewel/core/result.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/control_paint.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/icon_button.hpp>
#include <jewel/ui/controls/menu.hpp>
#include <jewel/ui/controls/menu_item.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/panel.hpp>
#include <jewel/ui/templates/control_template.hpp>
#include <jewel/ui/templates/template_part.hpp>
#include <jewel/ui/tooltip_service.hpp>
#include <jewel/ui/window.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "ui/element_payloads.hpp"
#include "ui/input_internal.hpp"
#include "ui/page_host.hpp"
#include "ui/templates/template_instantiation.hpp"
#include "ui/widget_internal.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {
namespace {

constexpr std::string_view kContentHostPart = "PART_ContentHost";
constexpr std::string_view kHeaderHostPart = "PART_HeaderHost";
constexpr std::string_view kScrimPart = "PART_Scrim";
constexpr std::string_view kPaneBackdropPart = "PART_PaneBackdrop";
constexpr std::string_view kPanePart = "PART_Pane";
constexpr std::string_view kPaneTogglePart = "PART_PaneToggle";
constexpr std::string_view kPaneHeaderHostPart = "PART_PaneHeaderHost";
constexpr std::string_view kSearchBoxPart = "PART_SearchBox";
constexpr std::string_view kItemsHostPart = "PART_ItemsHost";
constexpr std::string_view kFooterItemsHostPart = "PART_FooterItemsHost";
constexpr std::string_view kSettingsHostPart = "PART_SettingsHost";
constexpr std::string_view kTopHostPart = "PART_TopHost";
constexpr std::string_view kPaneFooterHostPart = "PART_PaneFooterHost";
constexpr std::string_view kBackButtonPart = "PART_BackButton";
constexpr std::string_view kOverflowButtonPart = "PART_OverflowButton";

constexpr float kUnbounded = std::numeric_limits<float>::infinity();
constexpr float kPaneHeaderHeight = 56.0f;
constexpr float kToggleSize = 40.0f;
constexpr float kContentHeaderMinHeight = 48.0f;
constexpr float kCompactThreshold = 640.0f;
constexpr float kLeftThreshold = 1000.0f;
constexpr float kWheelStep = 48.0f;
constexpr float kPaneSearchMargin = 12.0f;
constexpr float kPaneHeaderInset = 8.0f;
constexpr float kTopBarMinHeight = 48.0f;
constexpr float kTopBarPadding = 4.0f;
constexpr float kTopItemGap = 4.0f;
constexpr float kOverflowButtonSize = 40.0f;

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

// 导航条目宿主：竖排一组 `NavigationItem`，支持滚轮滚动与把聚焦项滚进可视区。
class NavigationItemHost final : public Control {
public:
    NavigationItemHost() { init(); }
    explicit NavigationItemHost(Dispatcher& dispatcher) : Control(dispatcher) { init(); }

    static TypeId typeTag() noexcept { return typeIdOf<NavigationItemHost>(); }
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(NavigationItemHost)

    void setItems(const std::vector<Ref<NavigationItem>>& items, bool resetScroll = false) {
        std::vector<Ref<Widget>> children;
        children.reserve(items.size());
        for (const Ref<NavigationItem>& item : items) {
            if (item != nullptr) {
                children.emplace_back(item);
            }
        }
        setChildrenQuiet(std::move(children));
        if (resetScroll) {
            scrollOffset_ = 0.0f;
        }
        contentHeight_ = 0.0f;
        detail::invalidateMeasureAndPaint(*this);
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

// 顶部导航条宿主：横排一组顶层条目；宽度不足时把尾部条目留给溢出菜单。
class NavigationTopBarHost final : public Control {
public:
    NavigationTopBarHost() { init(); }
    explicit NavigationTopBarHost(Dispatcher& dispatcher) : Control(dispatcher) { init(); }

    static TypeId typeTag() noexcept { return typeIdOf<NavigationTopBarHost>(); }
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(NavigationTopBarHost)

    void setItems(const std::vector<Ref<NavigationItem>>& items) {
        items_.clear();
        widths_.clear();
        std::vector<Ref<Widget>> children;
        children.reserve(items.size());
        for (const Ref<NavigationItem>& item : items) {
            if (item != nullptr) {
                items_.push_back(item);
                children.emplace_back(item);
            }
        }
        overflowStart_ = items_.size();
        setChildrenQuiet(std::move(children));
        detail::invalidateMeasureAndPaint(*this);
    }

    const std::vector<Ref<NavigationItem>>& items() const noexcept { return items_; }
    std::size_t overflowStart() const noexcept { return overflowStart_; }

    bool isOverflowed(const NavigationItem* item) const noexcept {
        if (item == nullptr || overflowStart_ >= items_.size()) {
            return false;
        }
        for (std::size_t i = overflowStart_; i < items_.size(); ++i) {
            if (items_[i].get() == item) {
                return true;
            }
        }
        return false;
    }

    std::vector<NavigationItem*> overflowedItems() const {
        std::vector<NavigationItem*> result;
        for (std::size_t i = overflowStart_; i < items_.size(); ++i) {
            if (items_[i] != nullptr) {
                result.push_back(items_[i].get());
            }
        }
        return result;
    }

protected:
    Size measure(Size availableSize) override {
        widths_.clear();
        widths_.reserve(items_.size());
        float naturalWidth = 0.0f;
        float height = kTopBarMinHeight;
        for (const Ref<NavigationItem>& item : items_) {
            if (item == nullptr) {
                widths_.push_back(0.0f);
                continue;
            }
            const Size desired = detail::measureWidget(*item, Size{kUnbounded, kUnbounded});
            const Thickness margin = item->margin();
            const float width = desired.width + margin.left + margin.right;
            widths_.push_back(width);
            height = (std::max)(height, desired.height + margin.top + margin.bottom);
            naturalWidth += width;
        }
        if (items_.size() > 1) {
            naturalWidth += static_cast<float>(items_.size() - 1) * kTopItemGap;
        }

        const float bounded = std::isfinite(availableSize.width)
                                  ? (std::max)(availableSize.width, 0.0f)
                                  : -1.0f;
        if (bounded < 0.0f || naturalWidth + 2.0f * kTopBarPadding <= bounded) {
            overflowStart_ = items_.size();
        } else {
            const float limit =
                (std::max)(bounded - 2.0f * kTopBarPadding - kOverflowButtonSize - kTopItemGap,
                           0.0f);
            float used = 0.0f;
            std::size_t count = 0;
            for (std::size_t i = 0; i < widths_.size(); ++i) {
                const float next = used + (count > 0 ? kTopItemGap : 0.0f) + widths_[i];
                if (next <= limit + 0.01f) {
                    used = next;
                    ++count;
                } else {
                    break;
                }
            }
            overflowStart_ = count;
        }
        const float contentWidth = naturalWidth + 2.0f * kTopBarPadding;
        return Size{bounded >= 0.0f ? (std::min)(contentWidth, bounded) : contentWidth, height};
    }

    void arrange(Rect finalRect) override {
        (void)finalRect;
        const float width = (std::max)(localBounds().width, 0.0f);
        const float height = (std::max)(localBounds().height, 0.0f);
        float x = kTopBarPadding;
        for (std::size_t i = 0; i < items_.size(); ++i) {
            NavigationItem* item = items_[i].get();
            if (item == nullptr) {
                continue;
            }
            const float itemWidth = i < widths_.size() ? widths_[i] : item->desiredSize().width;
            const Thickness margin = item->margin();
            const float itemHeight = (std::min)(
                (std::max)(item->desiredSize().height + margin.top + margin.bottom, 0.0f), height);
            const float y = (height - itemHeight) * 0.5f + margin.top;
            if (i < overflowStart_) {
                detail::arrangeWidget(*item,
                                      Rect{x + margin.left, y, itemWidth - margin.left -
                                                                 margin.right,
                                           (std::max)(itemHeight - margin.top - margin.bottom,
                                                      0.0f)});
                x += itemWidth + kTopItemGap;
            } else {
                detail::arrangeWidget(*item,
                                      Rect{width + 1000.0f + static_cast<float>(i) * 16.0f, y,
                                           (std::max)(itemWidth - margin.left - margin.right, 0.0f),
                                           (std::max)(itemHeight - margin.top - margin.bottom,
                                                      0.0f)});
            }
        }
    }

private:
    void init() {
        focusable(false);
        clipToBounds(true);
    }

    std::vector<Ref<NavigationItem>> items_;
    std::vector<float> widths_;
    std::size_t overflowStart_ = 0;
};

// 面板骨架：开合按钮、面板标题、搜索框、主条目、页脚条目、顶部导航条与面板底栏。
class NavigationPaneHost final : public Panel {
public:
    NavigationPaneHost() noexcept = default;
    explicit NavigationPaneHost(Dispatcher& dispatcher) : Panel(dispatcher) {}

    static TypeId typeTag() noexcept { return typeIdOf<NavigationPaneHost>(); }
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(NavigationPaneHost)

    void bindParts(PageHost* header,
                   SearchBox* search,
                   NavigationItemHost* items,
                   NavigationItemHost* footerItems,
                   NavigationItemHost* settings,
                   NavigationTopBarHost* top,
                   PageHost* paneFooter) {
        headerHost_ = header;
        searchBox_ = search;
        itemsHost_ = items;
        footerItemsHost_ = footerItems;
        settingsHost_ = settings;
        topHost_ = top;
        paneFooterHost_ = paneFooter;
        invalidateMeasure();
    }

    void setPresentation(bool compact, bool searchVisible, bool top = false) {
        if (compact_ == compact && searchVisible_ == searchVisible && top_ == top) {
            return;
        }
        compact_ = compact;
        searchVisible_ = searchVisible;
        top_ = top;
        invalidateMeasure();
    }

protected:
    Size measure(Size availableSize) override {
        const float width = std::isfinite(availableSize.width)
                                ? (std::max)(availableSize.width, 0.0f)
                                : 0.0f;
        if (top_) {
            if (headerHost_ != nullptr) {
                headerHost_->visibility(Visibility::Collapsed);
            }
            if (searchBox_ != nullptr) {
                searchBox_->visibility(Visibility::Collapsed);
            }
            if (itemsHost_ != nullptr) {
                itemsHost_->visibility(Visibility::Collapsed);
            }
            if (footerItemsHost_ != nullptr) {
                footerItemsHost_->visibility(Visibility::Collapsed);
            }
            if (settingsHost_ != nullptr) {
                settingsHost_->visibility(Visibility::Collapsed);
            }
            if (paneFooterHost_ != nullptr) {
                paneFooterHost_->visibility(Visibility::Collapsed);
            }
            if (topHost_ != nullptr) {
                topHost_->visibility(Visibility::Visible);
                return detail::measureWidget(*topHost_,
                                             Size{availableSize.width, kUnbounded});
            }
            return Size{0.0f, 0.0f};
        }
        if (topHost_ != nullptr) {
            topHost_->visibility(Visibility::Collapsed);
        }
        if (itemsHost_ != nullptr) {
            itemsHost_->visibility(Visibility::Visible);
        }
        if (footerItemsHost_ != nullptr) {
            footerItemsHost_->visibility(Visibility::Visible);
        }
        if (settingsHost_ != nullptr) {
            settingsHost_->visibility(Visibility::Visible);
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

        settingsHeight_ = 0.0f;
        if (settingsHost_ != nullptr) {
            const Size settingsDesired =
                detail::measureWidget(*settingsHost_, Size{width, kUnbounded});
            settingsHeight_ = settingsDesired.height;
        }

        const float top =
            headerHeight_ + (showSearch ? searchHeight_ + 8.0f : 0.0f);
        const float bottom = footerHeight_ + settingsHeight_ + footerItemsHeight_;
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
        if (top_) {
            if (topHost_ != nullptr && topHost_->isVisible()) {
                detail::arrangeWidget(*topHost_, Rect{0.0f, 0.0f, width, height});
            }
            return;
        }
        if (compact_) {
            const float top = headerHeight_;
            float bottom = height;
            const float settingsH =
                (std::min)(settingsHeight_, (std::max)(bottom - top, 0.0f));
            bottom -= settingsH;
            if (settingsHost_ != nullptr) {
                detail::arrangeWidget(*settingsHost_,
                                      Rect{0.0f, bottom, width, settingsH});
            }
            const float footerH =
                (std::min)(footerItemsHeight_, (std::max)(bottom - top, 0.0f));
            bottom -= footerH;
            if (footerItemsHost_ != nullptr) {
                detail::arrangeWidget(*footerItemsHost_,
                                      Rect{0.0f, bottom, width, footerH});
            }
            if (itemsHost_ != nullptr) {
                detail::arrangeWidget(
                    *itemsHost_, Rect{0.0f, top, width, (std::max)(bottom - top, 0.0f)});
            }
            return;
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
        if (settingsHost_ != nullptr && settingsHeight_ > 0.0f) {
            const float h = (std::min)(settingsHeight_, (std::max)(bottom - y, 0.0f));
            bottom -= h;
            detail::arrangeWidget(*settingsHost_, Rect{0.0f, bottom, width, h});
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
    PageHost* headerHost_ = nullptr;
    SearchBox* searchBox_ = nullptr;
    NavigationItemHost* itemsHost_ = nullptr;
    NavigationItemHost* footerItemsHost_ = nullptr;
    NavigationItemHost* settingsHost_ = nullptr;
    NavigationTopBarHost* topHost_ = nullptr;
    PageHost* paneFooterHost_ = nullptr;
    bool compact_ = false;
    bool searchVisible_ = false;
    bool top_ = false;
    float headerHeight_ = kPaneHeaderHeight;
    float searchHeight_ = 0.0f;
    float footerHeight_ = 0.0f;
    float footerItemsHeight_ = 0.0f;
    float settingsHeight_ = 0.0f;
};

Ref<NavigationItem> makeDefaultSettingsItem() {
    auto item = Ref<NavigationItem>(new NavigationItem("设置"));
    const SvgDocument document = style::standardIcon<style::StandardIcon::Settings>();
    item->content(Ref<Widget>(new VectorImage(document)));
    return item;
}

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
    IconButton* backButton = nullptr;
    IconButton* overflowButton = nullptr;
    PageHost* paneHeaderHost = nullptr;
    PageHost* paneFooterHost = nullptr;
    SearchBox* searchBox = nullptr;
    NavigationItemHost* itemsHost = nullptr;
    NavigationItemHost* footerItemsHost = nullptr;
    NavigationItemHost* settingsHost = nullptr;
    NavigationTopBarHost* topHost = nullptr;
    PageHost* headerHost = nullptr;
    PageHost* contentHost = nullptr;

    std::size_t paneHeaderSlot = PageHost::kNoSlot;
    std::size_t paneFooterSlot = PageHost::kNoSlot;
    std::size_t headerSlot = PageHost::kNoSlot;
    std::size_t contentSlot = PageHost::kNoSlot;

    float contentHeaderHeight = 0.0f;
    float topBarHeight = 0.0f;

    // 稳定先序表（主树、页脚树、设置项）与当前可见行。
    std::vector<NavigationItem*> allItems;
    std::vector<NavigationItem*> visibleItems;
    std::unordered_map<NavigationItem*, int> indexOf;
    std::unordered_map<NavigationItem*, NavigationItem*> parentOf;
    std::unordered_map<NavigationItem*, int> levelOf;
    std::vector<Ref<NavigationItem>> mainRows;
    std::vector<Ref<NavigationItem>> footerRows;
    std::vector<Ref<NavigationItem>> settingsRows;
    std::vector<Ref<NavigationItem>> topRows;
    bool syncingItems = false;
    bool topPresentation = false;
    bool overflowVisible = false;
    Ref<Menu> overflowMenu;
    std::vector<NavigationItem*> overflowItems;
    std::unordered_set<NavigationItem*> managedFlyoutItems;
    std::unordered_set<NavigationItem*> managedTooltipItems;
    NavigationItem* compactFlyoutHost = nullptr;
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

bool NavigationView::isTopMode() const noexcept {
    return resolvedMode_ == NavigationViewPaneDisplayMode::Top;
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
        .top = isTopMode(),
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
    detail::invalidateMeasureAndPaint(*this);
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
    const bool topMode = isTopMode();
    const bool topChanged = impl_->topPresentation != topMode;
    impl_->topPresentation = topMode;
    const float progress = std::clamp(paneProgress_.get(), 0.0f, 1.0f);
    const float paneWidth = currentPaneWidth();
    const bool paneVisible = topMode || paneWidth > 0.0f;
    impl_->paneHost->visibility(paneVisible ? Visibility::Visible : Visibility::Collapsed);
    if (impl_->paneBackdrop != nullptr) {
        impl_->paneBackdrop->visibility(paneVisible ? Visibility::Visible
                                                    : Visibility::Collapsed);
        impl_->paneBackdrop->invalidatePaint();
    }
    const bool compact = !topMode && isCompactMode() && progress < 0.5f;
    const bool compactChanged = compactPresentation_ != compact;
    if (compactChanged && !compact && impl_->compactFlyoutHost != nullptr) {
        if (Window* window = rootWindow(); window != nullptr) {
            window->hideFlyout();
        }
        impl_->compactFlyoutHost = nullptr;
    }
    compactPresentation_ = compact;
    impl_->paneHost->setPresentation(compactPresentation_, searchVisible_, topMode);
    if (topChanged || compactChanged) {
        syncItems(false);
    }
    if (impl_->paneToggle != nullptr) {
        impl_->paneToggle->visibility(paneToggleVisible_ && !topMode ? Visibility::Visible
                                                                     : Visibility::Collapsed);
    }
    if (impl_->backButton != nullptr) {
        impl_->backButton->visibility(backButtonVisible_ ? Visibility::Visible
                                                         : Visibility::Collapsed);
        impl_->backButton->enabled(backButtonEnabled_ && isEnabled());
    }
    if (impl_->scrim != nullptr) {
        const bool scrimVisible = isOverlayMode() && progress > 0.0f && paneVisible;
        impl_->scrim->visibility(scrimVisible ? Visibility::Visible : Visibility::Collapsed);
        impl_->scrim->hitTestVisible(scrimVisible && paneOpen_ && isEnabled());
        impl_->scrim->invalidatePaint();
    }
    updateOverflowButtonState();
    if (!topMode && !paneOpen_ && !isCompactMode()) {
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
    detail::invalidateMeasureAndPaint(*this);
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

void NavigationView::syncItems(bool resetScroll) {
    if (impl_ == nullptr || impl_->syncingItems) {
        return;
    }
    impl_->syncingItems = true;
    struct SyncGuard {
        bool& flag;
        ~SyncGuard() { flag = false; }
    } syncGuard{impl_->syncingItems};

    impl_->ensureParts(*this);

    // 重建之前找出仍在本视图里的焦点项，用于折叠后把焦点收回到最近的可见祖先。
    NavigationItem* focusedItem = nullptr;
    if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr) {
        for (Widget* node = router->focus().focused(); node != nullptr; node = node->parent()) {
            if (auto* item = dynamic_cast<NavigationItem*>(node); item != nullptr) {
                if (std::find(impl_->allItems.begin(), impl_->allItems.end(), item) !=
                    impl_->allItems.end()) {
                    focusedItem = item;
                }
                break;
            }
        }
    }

    const int previous = selectedIndex_;

    std::vector<NavigationItem*> all;
    std::unordered_map<NavigationItem*, int> indices;
    std::unordered_map<NavigationItem*, NavigationItem*> parents;
    std::unordered_map<NavigationItem*, int> levels;
    std::unordered_set<NavigationItem*> seen;
    std::function<void(const std::vector<Ref<NavigationItem>>&, NavigationItem*, int)> collect;
    collect = [&](const std::vector<Ref<NavigationItem>>& list, NavigationItem* parent, int level) {
        for (const Ref<NavigationItem>& ref : list) {
            NavigationItem* item = ref.get();
            if (item == nullptr || !seen.insert(item).second) {
                continue;
            }
            const int index = static_cast<int>(all.size());
            all.push_back(item);
            indices.emplace(item, index);
            levels.emplace(item, level);
            if (parent != nullptr) {
                parents.emplace(item, parent);
            }
            if (item->kind() == NavigationItemKind::Item) {
                collect(item->items(), item, level + 1);
            }
        }
    };
    collect(items_, nullptr, 0);
    collect(footerItems_, nullptr, 0);
    if (settingsVisible_ && settingsItem_ != nullptr && seen.insert(settingsItem_.get()).second) {
        const int index = static_cast<int>(all.size());
        all.push_back(settingsItem_.get());
        indices.emplace(settingsItem_.get(), index);
        levels.emplace(settingsItem_.get(), 0);
    }

    if (selectedIndex_ >= 0) {
        if (static_cast<std::size_t>(selectedIndex_) >= all.size() ||
            all[static_cast<std::size_t>(selectedIndex_)]->kind() != NavigationItemKind::Item) {
            selectedIndex_ = -1;
        }
    }

    impl_->allItems = std::move(all);
    impl_->indexOf = std::move(indices);
    impl_->parentOf = std::move(parents);
    impl_->levelOf = std::move(levels);
    impl_->mainRows.clear();
    impl_->footerRows.clear();
    impl_->settingsRows.clear();
    impl_->topRows.clear();
    impl_->visibleItems.clear();

    const bool topMode = isTopMode();
    const bool compact = compactPresentation_;
    std::unordered_set<NavigationItem*> visibleSeen;
    if (topMode) {
        const auto appendTop = [this, &visibleSeen](const std::vector<Ref<NavigationItem>>& list) {
            for (const Ref<NavigationItem>& ref : list) {
                NavigationItem* item = ref.get();
                if (item == nullptr || item->kind() != NavigationItemKind::Item ||
                    impl_->indexOf.find(item) == impl_->indexOf.end() ||
                    !visibleSeen.insert(item).second) {
                    continue;
                }
                impl_->topRows.push_back(ref);
                impl_->visibleItems.push_back(item);
            }
        };
        appendTop(items_);
        appendTop(footerItems_);
        if (settingsVisible_ && settingsItem_ != nullptr &&
            settingsItem_->kind() == NavigationItemKind::Item &&
            impl_->indexOf.find(settingsItem_.get()) != impl_->indexOf.end() &&
            visibleSeen.insert(settingsItem_.get()).second) {
            impl_->topRows.push_back(settingsItem_);
            impl_->visibleItems.push_back(settingsItem_.get());
        }
    } else {
        std::function<void(const std::vector<Ref<NavigationItem>>&,
                           std::vector<Ref<NavigationItem>>&)>
            appendVisible;
        appendVisible = [&](const std::vector<Ref<NavigationItem>>& list,
                            std::vector<Ref<NavigationItem>>& rows) {
            for (const Ref<NavigationItem>& ref : list) {
                NavigationItem* item = ref.get();
                if (item == nullptr || impl_->indexOf.find(item) == impl_->indexOf.end() ||
                    !visibleSeen.insert(item).second) {
                    continue;
                }
                const bool isItem = item->kind() == NavigationItemKind::Item;
                bool rowVisible = true;
                if (compact) {
                    const auto level = impl_->levelOf.find(item);
                    rowVisible = isItem && level != impl_->levelOf.end() && level->second == 0;
                }
                if (rowVisible) {
                    rows.push_back(ref);
                    impl_->visibleItems.push_back(item);
                }
                if (!compact && isItem && item->isExpanded()) {
                    appendVisible(item->items(), rows);
                }
            }
        };
        appendVisible(items_, impl_->mainRows);
        appendVisible(footerItems_, impl_->footerRows);
        if (settingsVisible_ && settingsItem_ != nullptr &&
            impl_->indexOf.find(settingsItem_.get()) != impl_->indexOf.end() &&
            visibleSeen.insert(settingsItem_.get()).second) {
            impl_->settingsRows.push_back(settingsItem_);
            impl_->visibleItems.push_back(settingsItem_.get());
        }
    }

    if (impl_->topHost != nullptr) {
        impl_->topHost->setItems(topMode ? impl_->topRows
                                         : std::vector<Ref<NavigationItem>>{});
    }
    if (impl_->itemsHost != nullptr) {
        impl_->itemsHost->setItems(topMode ? std::vector<Ref<NavigationItem>>{}
                                           : impl_->mainRows,
                                   resetScroll);
    }
    if (impl_->footerItemsHost != nullptr) {
        impl_->footerItemsHost->setItems(topMode ? std::vector<Ref<NavigationItem>>{}
                                                 : impl_->footerRows,
                                         resetScroll);
    }
    if (impl_->settingsHost != nullptr) {
        impl_->settingsHost->setItems(topMode ? std::vector<Ref<NavigationItem>>{}
                                              : impl_->settingsRows,
                                      resetScroll);
    }

    const WeakRef<Widget> viewGuard = weakSelf();
    for (NavigationItem* item : impl_->allItems) {
        const WeakRef<Widget> itemGuard = item->weakSelf();
        item->onClick([viewGuard, itemGuard](const RoutedEventArgs&) {
            const Ref<Widget> aliveView = viewGuard.lock();
            const Ref<Widget> aliveItem = itemGuard.lock();
            if (aliveView == nullptr || aliveItem == nullptr) {
                return;
            }
            auto* view = dynamic_cast<NavigationView*>(aliveView.get());
            auto* clicked = dynamic_cast<NavigationItem*>(aliveItem.get());
            if (view != nullptr && clicked != nullptr) {
                view->activateItem(clicked);
            }
        });
        item->setLayoutHook([viewGuard]() {
            const Ref<Widget> aliveView = viewGuard.lock();
            if (aliveView == nullptr) {
                return;
            }
            if (auto* view = dynamic_cast<NavigationView*>(aliveView.get()); view != nullptr) {
                view->onItemTreeChanged();
            }
        });
        item->setFlyoutHook([viewGuard, itemGuard](bool open) {
            const Ref<Widget> aliveView = viewGuard.lock();
            const Ref<Widget> aliveItem = itemGuard.lock();
            if (aliveView == nullptr || aliveItem == nullptr) {
                return;
            }
            auto* view = dynamic_cast<NavigationView*>(aliveView.get());
            auto* clicked = dynamic_cast<NavigationItem*>(aliveItem.get());
            if (view != nullptr && clicked != nullptr) {
                view->onItemFlyoutChanged(clicked, open);
            }
        });
    }

    applyItemPresentation();

    impl_->topPresentation = isTopMode();
    if (focusedItem != nullptr && isEnabled()) {
        NavigationItem* target = focusedItem;
        const auto visible = [this](NavigationItem* candidate) {
            if (candidate == nullptr ||
                std::find(impl_->visibleItems.begin(), impl_->visibleItems.end(), candidate) ==
                    impl_->visibleItems.end()) {
                return false;
            }
            return impl_->topHost == nullptr || !impl_->topHost->isOverflowed(candidate);
        };
        while (target != nullptr && !visible(target)) {
            const auto parent = impl_->parentOf.find(target);
            target = parent != impl_->parentOf.end() ? parent->second : nullptr;
        }
        if (target != nullptr && target->kind() == NavigationItemKind::Item &&
            target->isEnabled() && target->isFocusable()) {
            if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr &&
                router->focus().focused() != target) {
                (void)router->focus().focus(*target);
            }
        }
    }

    if (selectedIndex_ != previous) {
        notifyPropertyChanged(SelectedIndexKey);
    }
    detail::invalidateMeasureAndPaint(*this);
}

void NavigationView::applyItemPresentation() {
    NavigationItem* selectedTop = nullptr;
    const bool highlightAncestor = isTopMode() || compactPresentation_;
    if (highlightAncestor && selectedIndex_ >= 0) {
        selectedTop = selectedItem();
        while (selectedTop != nullptr) {
            const auto parent = impl_->parentOf.find(selectedTop);
            if (parent == impl_->parentOf.end()) {
                break;
            }
            selectedTop = parent->second;
        }
    }
    for (std::size_t i = 0; i < impl_->allItems.size(); ++i) {
        NavigationItem* item = impl_->allItems[i];
        const auto level = impl_->levelOf.find(item);
        const bool interactive = item->kind() == NavigationItemKind::Item;
        item->setNavigationLevel(level != impl_->levelOf.end() ? level->second : 0);
        item->compact(compactPresentation_);
        item->showDivider(false);
        item->focusable(interactive);
        item->hitTestVisible(interactive);
        item->selected((static_cast<int>(i) == selectedIndex_ ||
                        (highlightAncestor && item == selectedTop)) &&
                       interactive);
    }
    syncCompactFlyouts();
    syncCompactTooltips();
}

void NavigationView::applySelection() {
    NavigationItem* selectedTop = nullptr;
    const bool highlightAncestor = isTopMode() || compactPresentation_;
    if (highlightAncestor && selectedIndex_ >= 0) {
        selectedTop = selectedItem();
        while (selectedTop != nullptr) {
            const auto parent = impl_->parentOf.find(selectedTop);
            if (parent == impl_->parentOf.end()) {
                break;
            }
            selectedTop = parent->second;
        }
    }
    for (std::size_t i = 0; i < impl_->allItems.size(); ++i) {
        NavigationItem* item = impl_->allItems[i];
        item->selected((static_cast<int>(i) == selectedIndex_ ||
                        (highlightAncestor && item == selectedTop)) &&
                       item->kind() == NavigationItemKind::Item);
    }
    syncCompactFlyoutSelection();
}

void NavigationView::syncOverflowPresentation() {
    if (impl_ == nullptr) {
        return;
    }
    std::vector<NavigationItem*> current;
    if (isTopMode() && impl_->topHost != nullptr) {
        current = impl_->topHost->overflowedItems();
    }
    const bool changed = current != impl_->overflowItems;
    impl_->overflowItems = std::move(current);
    const bool show = isTopMode() && !impl_->overflowItems.empty();
    impl_->overflowVisible = show;

    if (impl_->topHost != nullptr) {
        const std::size_t start = impl_->topHost->overflowStart();
        const std::vector<Ref<NavigationItem>>& rows = impl_->topHost->items();
        for (std::size_t i = 0; i < rows.size(); ++i) {
            NavigationItem* item = rows[i].get();
            if (item == nullptr) {
                continue;
            }
            const bool itemVisible = !isTopMode() || i < start;
            const bool interactive = item->kind() == NavigationItemKind::Item;
            item->focusable(interactive && itemVisible);
            item->hitTestVisible(interactive && itemVisible);
        }
    }

    if (changed && show) {
        rebuildOverflowMenu();
    } else if (!show && impl_->overflowButton != nullptr &&
               impl_->overflowButton->flyout() != nullptr) {
        impl_->overflowButton->flyout(Ref<Widget>{});
    }
    updateOverflowButtonState();

    if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr) {
        Widget* focused = router->focus().focused();
        if (focused != nullptr) {
            for (NavigationItem* item : impl_->overflowItems) {
                if (focused == item) {
                    if (show && impl_->overflowButton != nullptr &&
                        impl_->overflowButton->isFocusable()) {
                        (void)router->focus().focus(*impl_->overflowButton);
                    } else {
                        (void)router->focus().clear();
                    }
                    break;
                }
            }
            if (impl_->overflowButton != nullptr && focused == impl_->overflowButton && !show) {
                (void)router->focus().clear();
            }
        }
    }
}

void NavigationView::rebuildOverflowMenu() {
    if (impl_ == nullptr) {
        return;
    }
    if (impl_->overflowMenu == nullptr) {
        impl_->overflowMenu =
            isAttached() ? Ref<Menu>(new Menu(dispatcher())) : Ref<Menu>(new Menu());
    }
    std::vector<Ref<MenuItem>> entries;
    entries.reserve(impl_->overflowItems.size());
    const WeakRef<Widget> viewGuard = weakSelf();
    for (NavigationItem* navItem : impl_->overflowItems) {
        if (navItem == nullptr) {
            continue;
        }
        Ref<MenuItem> entry =
            isAttached() ? Ref<MenuItem>(new MenuItem(dispatcher())) : Ref<MenuItem>(new MenuItem());
        entry->label(navItem->text());
        entry->enabled(navItem->isEnabled());
        if (!navItem->children().empty()) {
            if (auto* image = dynamic_cast<VectorImage*>(navItem->children().front().get());
                image != nullptr) {
                entry->icon(image->document());
            }
        }
        const WeakRef<Widget> itemGuard = navItem->weakSelf();
        entry->command(Command([viewGuard, itemGuard] {
            const Ref<Widget> aliveView = viewGuard.lock();
            const Ref<Widget> aliveItem = itemGuard.lock();
            if (aliveView == nullptr || aliveItem == nullptr) {
                return;
            }
            auto* view = dynamic_cast<NavigationView*>(aliveView.get());
            auto* item = dynamic_cast<NavigationItem*>(aliveItem.get());
            if (view != nullptr && item != nullptr) {
                view->activateItem(item);
            }
        }));
        entries.push_back(std::move(entry));
    }
    impl_->overflowMenu->items(std::move(entries));
    if (impl_->overflowButton != nullptr) {
        impl_->overflowButton->flyout(impl_->overflowMenu);
    }
}

void NavigationView::updateOverflowButtonState() {
    if (impl_ == nullptr || impl_->overflowButton == nullptr) {
        return;
    }
    const bool show = isTopMode() && impl_->overflowVisible;
    impl_->overflowButton->visibility(show ? Visibility::Visible : Visibility::Collapsed);
    impl_->overflowButton->hitTestVisible(show);
    impl_->overflowButton->focusable(show);
    impl_->overflowButton->enabled(show && isEnabled());
}

Ref<Widget> NavigationView::buildCompactFlyoutMenu(
    const std::vector<Ref<NavigationItem>>& children) {
    Ref<Menu> menu = isAttached() ? Ref<Menu>(new Menu(dispatcher())) : Ref<Menu>(new Menu());
    std::vector<Ref<MenuItem>> entries;
    entries.reserve(children.size());
    std::size_t initial = Menu::kNoEntry;
    const WeakRef<Widget> viewGuard = weakSelf();
    for (const Ref<NavigationItem>& ref : children) {
        NavigationItem* child = ref.get();
        if (child == nullptr) {
            continue;
        }
        Ref<MenuItem> entry =
            isAttached() ? Ref<MenuItem>(new MenuItem(dispatcher())) : Ref<MenuItem>(new MenuItem());
        switch (child->kind()) {
        case NavigationItemKind::Header:
            entry->kind(MenuItemKind::Heading);
            entry->label(child->text());
            break;
        case NavigationItemKind::Separator:
            entry->kind(MenuItemKind::Separator);
            break;
        case NavigationItemKind::Item:
            entry->label(child->text());
            entry->enabled(child->isEnabled());
            if (!child->children().empty()) {
                if (auto* image = dynamic_cast<VectorImage*>(child->children().front().get());
                    image != nullptr) {
                    entry->icon(image->document());
                }
            }
            entry->selected(child->isSelected());
            if (child->hasItems()) {
                entry->submenu(buildCompactFlyoutMenu(child->items()));
            } else {
                const WeakRef<Widget> itemGuard = child->weakSelf();
                entry->command(Command([viewGuard, itemGuard] {
                    const Ref<Widget> aliveView = viewGuard.lock();
                    const Ref<Widget> aliveItem = itemGuard.lock();
                    if (aliveView == nullptr || aliveItem == nullptr) {
                        return;
                    }
                    auto* view = dynamic_cast<NavigationView*>(aliveView.get());
                    auto* item = dynamic_cast<NavigationItem*>(aliveItem.get());
                    if (view != nullptr && item != nullptr) {
                        view->activateItem(item);
                    }
                }));
            }
            if (initial == Menu::kNoEntry && child->isSelected()) {
                initial = entries.size();
            }
            break;
        }
        entries.push_back(std::move(entry));
    }
    menu->items(std::move(entries));
    if (initial != Menu::kNoEntry) {
        menu->initialHighlight(initial);
    }
    return menu;
}

void NavigationView::syncCompactFlyouts() {
    if (impl_ == nullptr) {
        return;
    }
    if (impl_->compactFlyoutHost != nullptr) {
        if (Window* window = rootWindow(); window != nullptr) {
            window->hideFlyout();
        }
        impl_->compactFlyoutHost = nullptr;
    }
    const bool compact = compactPresentation_ && !isTopMode();
    std::unordered_set<NavigationItem*> keep;
    for (NavigationItem* item : impl_->allItems) {
        if (item == nullptr || item->kind() != NavigationItemKind::Item) {
            continue;
        }
        const auto level = impl_->levelOf.find(item);
        if (level == impl_->levelOf.end() || level->second != 0) {
            continue;
        }
        if (compact && item->hasItems()) {
            item->flyout(buildCompactFlyoutMenu(item->items()));
            item->flyoutPlacement(PopupPlacement::Right);
            impl_->managedFlyoutItems.insert(item);
            keep.insert(item);
        }
    }
    for (auto it = impl_->managedFlyoutItems.begin(); it != impl_->managedFlyoutItems.end();) {
        NavigationItem* item = *it;
        if (keep.find(item) != keep.end()) {
            ++it;
            continue;
        }
        if (item != nullptr) {
            item->flyout(Ref<Widget>{});
        }
        it = impl_->managedFlyoutItems.erase(it);
    }
}

void NavigationView::syncCompactFlyoutSelection() {
    if (impl_ == nullptr) {
        return;
    }
    std::function<void(Menu&, const std::vector<Ref<NavigationItem>>&)> apply;
    apply = [&apply](Menu& menu, const std::vector<Ref<NavigationItem>>& children) {
        const std::vector<Ref<MenuItem>>& entries = menu.items();
        std::size_t entryIndex = 0;
        std::size_t initial = Menu::kNoEntry;
        for (const Ref<NavigationItem>& ref : children) {
            NavigationItem* child = ref.get();
            if (child == nullptr) {
                continue;
            }
            if (entryIndex >= entries.size()) {
                break;
            }
            MenuItem* entry = entries[entryIndex].get();
            if (entry != nullptr) {
                const bool selectable = child->kind() == NavigationItemKind::Item;
                entry->selected(selectable && child->isSelected());
                if (selectable && child->isSelected() && initial == Menu::kNoEntry) {
                    initial = entryIndex;
                }
                if (entry->submenu() != nullptr) {
                    if (auto* submenu = dynamic_cast<Menu*>(entry->submenu().get());
                        submenu != nullptr) {
                        apply(*submenu, child->items());
                    }
                }
            }
            ++entryIndex;
        }
        menu.initialHighlight(initial);
    };
    for (NavigationItem* item : impl_->managedFlyoutItems) {
        if (item == nullptr) {
            continue;
        }
        if (auto* menu = dynamic_cast<Menu*>(item->flyout().get()); menu != nullptr) {
            apply(*menu, item->items());
        }
    }
}

void NavigationView::syncCompactTooltips() {
    if (impl_ == nullptr) {
        return;
    }
    const bool compact = compactPresentation_ && !isTopMode();
    std::unordered_set<NavigationItem*> keep;
    if (compact) {
        for (NavigationItem* item : impl_->allItems) {
            if (item == nullptr || item->kind() != NavigationItemKind::Item ||
                item->text().empty()) {
                continue;
            }
            const auto level = impl_->levelOf.find(item);
            if (level == impl_->levelOf.end() || level->second != 0) {
                continue;
            }
            PopupPlacement placement = PopupPlacement::Right;
            if (const Window* window = rootWindow(); window != nullptr && window->width() > 0.0f) {
                const Rect bounds = item->boundsInRoot();
                if (bounds.x + bounds.width * 0.5f > window->width() * 0.5f) {
                    placement = PopupPlacement::Left;
                }
            }
            TooltipOptions options;
            options.text = item->text();
            options.placement = placement;
            options.trigger = TooltipTrigger::Hover;
            options.gap = 8.0f;
            options.constrainToOwner = true;
            const TooltipOptions current = TooltipService::optionsOf(*item);
            const bool fresh = impl_->managedTooltipItems.find(item) ==
                               impl_->managedTooltipItems.end();
            if (fresh || current.text != options.text || current.placement != options.placement ||
                current.trigger != options.trigger || current.gap != options.gap ||
                !current.constrainToOwner) {
                TooltipService::attach(*item, options);
                impl_->managedTooltipItems.insert(item);
            }
            keep.insert(item);
        }
    }
    for (auto it = impl_->managedTooltipItems.begin();
         it != impl_->managedTooltipItems.end();) {
        NavigationItem* item = *it;
        if (keep.find(item) != keep.end()) {
            ++it;
            continue;
        }
        if (item != nullptr) {
            item->clearAttached(TooltipService::textProperty());
            item->clearAttached(TooltipService::placementProperty());
            item->clearAttached(TooltipService::triggerProperty());
            item->clearAttached(TooltipService::showDelayProperty());
            item->clearAttached(TooltipService::durationProperty());
            item->clearAttached(TooltipService::gapProperty());
            item->clearAttached(TooltipService::constrainToOwnerProperty());
        }
        it = impl_->managedTooltipItems.erase(it);
    }
}

void NavigationView::clearManagedItemState() {
    if (impl_ == nullptr) {
        return;
    }
    if (impl_->compactFlyoutHost != nullptr) {
        if (Window* window = rootWindow(); window != nullptr) {
            window->hideFlyout();
        }
        impl_->compactFlyoutHost = nullptr;
    }
    for (NavigationItem* item : impl_->managedFlyoutItems) {
        if (item != nullptr) {
            item->flyout(Ref<Widget>{});
        }
    }
    impl_->managedFlyoutItems.clear();
    for (NavigationItem* item : impl_->managedTooltipItems) {
        if (item == nullptr) {
            continue;
        }
        item->clearAttached(TooltipService::textProperty());
        item->clearAttached(TooltipService::placementProperty());
        item->clearAttached(TooltipService::triggerProperty());
        item->clearAttached(TooltipService::showDelayProperty());
        item->clearAttached(TooltipService::durationProperty());
        item->clearAttached(TooltipService::gapProperty());
        item->clearAttached(TooltipService::constrainToOwnerProperty());
    }
    impl_->managedTooltipItems.clear();
}

void NavigationView::onItemFlyoutChanged(NavigationItem* item, bool open) {
    if (impl_ == nullptr) {
        return;
    }
    if (open) {
        if (item != nullptr && impl_->managedFlyoutItems.find(item) !=
                                  impl_->managedFlyoutItems.end()) {
            impl_->compactFlyoutHost = item;
        }
        return;
    }
    if (impl_->compactFlyoutHost == item) {
        impl_->compactFlyoutHost = nullptr;
    }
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

void NavigationView::activateItem(NavigationItem* item) {
    if (!isEnabled() || item == nullptr) {
        return;
    }
    const auto found = impl_->indexOf.find(item);
    if (found == impl_->indexOf.end() || item->kind() != NavigationItemKind::Item ||
        !item->isEnabled()) {
        return;
    }
    const int index = found->second;
    const WeakRef<Widget> guard = weakSelf();
    // 窄栏里可展开项不改变选中也不打开整块面板：`ListItem::performClick()` 随后调用
    // `onActivated()`，由挂在条目上的右侧弹出列表展示二级项。
    if (item->hasItems() && compactPresentation_ && isCompactMode() && !isTopMode()) {
        return;
    }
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
    const bool expandable = item->hasItems();
    if (expandable) {
        const bool next = !item->isExpanded();
        item->isExpanded(next);
        if (guard.lock() == nullptr) {
            return;
        }
    }
    if (!expandable && isOverlayMode() && paneOpen_) {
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

void NavigationView::focusItem(NavigationItem& item) {
    if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr) {
        (void)router->focus().focus(item);
    }
    ensureItemVisible(item);
}

void NavigationView::ensureItemVisible(NavigationItem& item) {
    Widget* parent = item.parent();
    if (auto* host = dynamic_cast<NavigationItemHost*>(parent); host != nullptr) {
        host->ensureVisible(item);
    }
}

void NavigationView::requestBackFromUser() {
    if (!isEnabled() || !backButtonVisible_ || !backButtonEnabled_) {
        return;
    }
    const BackHandler handler = backRequested_;
    if (handler) {
        handler();
    }
}

void NavigationView::onItemTreeChanged() {
    if (impl_ == nullptr || impl_->syncingItems) {
        return;
    }
    syncItems(false);
}

void NavigationView::revealItem(NavigationItem& item) {
    std::vector<NavigationItem*> chain;
    std::unordered_set<NavigationItem*> visited;
    auto parent = impl_->parentOf.find(&item);
    while (parent != impl_->parentOf.end() && visited.insert(parent->second).second) {
        chain.push_back(parent->second);
        parent = impl_->parentOf.find(parent->second);
    }
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        NavigationItem* ancestor = *it;
        if (ancestor->kind() == NavigationItemKind::Item && ancestor->hasItems() &&
            !ancestor->isExpanded()) {
            ancestor->isExpanded(true);
        }
    }
}

NavigationItem* NavigationView::itemAt(std::size_t index) const noexcept {
    if (impl_ == nullptr || index >= impl_->allItems.size()) {
        return nullptr;
    }
    return impl_->allItems[index];
}

std::size_t NavigationView::itemCount() const noexcept {
    return impl_ != nullptr ? impl_->allItems.size() : 0;
}

NavigationItem* NavigationView::selectedItem() const noexcept {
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
    detail::invalidateMeasureAndPaint(*this);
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
    detail::invalidateMeasureAndPaint(*this);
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
    detail::invalidateMeasureAndPaint(*this);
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
    detail::invalidateMeasureAndPaint(*this);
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
    detail::invalidateMeasureAndPaint(*this);
}

NavigationView& NavigationView::items(std::vector<Ref<NavigationItem>> value) {
    return static_cast<NavigationView&>(setProperty(ItemsKey, std::move(value)));
}

void NavigationView::writeItems(std::vector<Ref<NavigationItem>> value) {
    if (items_ == value) {
        return;
    }
    clearManagedItemState();
    items_ = std::move(value);
    syncItems(true);
}

NavigationView& NavigationView::footerItems(std::vector<Ref<NavigationItem>> value) {
    return static_cast<NavigationView&>(setProperty(FooterItemsKey, std::move(value)));
}

void NavigationView::writeFooterItems(std::vector<Ref<NavigationItem>> value) {
    if (footerItems_ == value) {
        return;
    }
    clearManagedItemState();
    footerItems_ = std::move(value);
    syncItems(true);
}

NavigationView& NavigationView::settingsVisible(bool value) {
    return static_cast<NavigationView&>(setProperty(SettingsVisibleKey, value));
}

void NavigationView::writeSettingsVisible(bool value) {
    if (settingsVisible_ == value) {
        return;
    }
    settingsVisible_ = value;
    if (settingsVisible_ && settingsItem_ == nullptr) {
        settingsItem_ = makeDefaultSettingsItem();
        notifyPropertyChanged(SettingsItemKey);
    }
    syncItems(false);
}

NavigationView& NavigationView::settingsItem(Ref<NavigationItem> value) {
    return static_cast<NavigationView&>(setProperty(SettingsItemKey, std::move(value)));
}

void NavigationView::writeSettingsItem(Ref<NavigationItem> value) {
    if (value == nullptr && settingsVisible_) {
        value = makeDefaultSettingsItem();
    }
    if (settingsItem_ == value) {
        return;
    }
    clearManagedItemState();
    settingsItem_ = std::move(value);
    syncItems(false);
}

NavigationView& NavigationView::backButtonVisible(bool value) {
    return static_cast<NavigationView&>(setProperty(BackButtonVisibleKey, value));
}

void NavigationView::writeBackButtonVisible(bool value) {
    if (backButtonVisible_ == value) {
        return;
    }
    backButtonVisible_ = value;
    invalidatePresentation();
}

NavigationView& NavigationView::backButtonEnabled(bool value) {
    return static_cast<NavigationView&>(setProperty(BackButtonEnabledKey, value));
}

void NavigationView::writeBackButtonEnabled(bool value) {
    if (backButtonEnabled_ == value) {
        return;
    }
    backButtonEnabled_ = value;
    invalidatePresentation();
}

NavigationView& NavigationView::onBackRequested(BackHandler handler) {
    backRequested_ = std::move(handler);
    return *this;
}

NavigationView& NavigationView::selectedIndex(int value) {
    return static_cast<NavigationView&>(setProperty(SelectedIndexKey, value));
}

void NavigationView::writeSelectedIndex(int value) {
    if (value < 0 || static_cast<std::size_t>(value) >= itemCount() ||
        itemAt(static_cast<std::size_t>(value)) == nullptr ||
        itemAt(static_cast<std::size_t>(value))->kind() != NavigationItemKind::Item) {
        value = -1;
    }
    if (selectedIndex_ == value) {
        if (value >= 0) {
            revealItem(*itemAt(static_cast<std::size_t>(value)));
        }
        return;
    }
    selectedIndex_ = value;
    if (value >= 0) {
        revealItem(*itemAt(static_cast<std::size_t>(value)));
    }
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
        impl_->paneHost->setPresentation(compactPresentation_, searchVisible_, isTopMode());
    }
    detail::invalidateMeasureAndPaint(*this);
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
        const SvgDocument document = style::standardIcon<style::StandardIcon::Menu>();
        VectorImage image(document);
        Element icon{std::move(image)};
        return Element(IconButton(std::move(icon)));
    };
    const auto backIcon = [] {
        const SvgDocument document = style::standardIcon<style::StandardIcon::ArrowLeft>();
        VectorImage image(document);
        Element icon{std::move(image)};
        return Element(IconButton(std::move(icon)));
    };
    const auto overflowIcon = [] {
        const SvgDocument document = style::standardIcon<style::StandardIcon::MoreHorizontal>();
        VectorImage image(document);
        Element icon{std::move(image)};
        return Element(IconButton(std::move(icon)));
    };
    NavigationPaneHost pane;
    pane.children({
        Element(PageHost()).withPart(std::string(kPaneHeaderHostPart)),
        Element(SearchBox()).withPart(std::string(kSearchBoxPart)),
        Element(NavigationItemHost()).withPart(std::string(kItemsHostPart)),
        Element(NavigationItemHost()).withPart(std::string(kFooterItemsHostPart)),
        Element(NavigationItemHost()).withPart(std::string(kSettingsHostPart)),
        Element(NavigationTopBarHost()).withPart(std::string(kTopHostPart)),
        Element(PageHost()).withPart(std::string(kPaneFooterHostPart)),
    });
    NavigationViewStage stage;
    stage.children({
        Element(PageHost()).withPart(std::string(kContentHostPart)),
        Element(PageHost()).withPart(std::string(kHeaderHostPart)),
        backIcon().withPart(std::string(kBackButtonPart)),
        Element(NavigationPaneScrim()).withPart(std::string(kScrimPart)),
        Element(NavigationPaneBackdrop()).withPart(std::string(kPaneBackdropPart)),
        Element(std::move(pane)).withPart(std::string(kPanePart)),
        // 展开与收起共用同一枚开合按钮：放在最上层，位置随面板形态调整。
        toggleIcon().withPart(std::string(kPaneTogglePart)),
        overflowIcon().withPart(std::string(kOverflowButtonPart)),
    });

    ControlTemplate tmpl{Element(std::move(stage))};
    tmpl.part(std::string(kContentHostPart), PageHost::typeTag());
    tmpl.part(std::string(kHeaderHostPart), PageHost::typeTag(), /*required=*/false);
    tmpl.part(std::string(kBackButtonPart), IconButton::typeTag(), /*required=*/false);
    tmpl.part(std::string(kScrimPart), NavigationPaneScrim::typeTag());
    tmpl.part(std::string(kPaneBackdropPart), NavigationPaneBackdrop::typeTag());
    tmpl.part(std::string(kPanePart), NavigationPaneHost::typeTag());
    tmpl.part(std::string(kPaneTogglePart), IconButton::typeTag(), /*required=*/false);
    tmpl.part(std::string(kPaneHeaderHostPart), PageHost::typeTag(), /*required=*/false);
    tmpl.part(std::string(kSearchBoxPart), SearchBox::typeTag(), /*required=*/false);
    tmpl.part(std::string(kItemsHostPart), NavigationItemHost::typeTag());
    tmpl.part(std::string(kFooterItemsHostPart), NavigationItemHost::typeTag());
    tmpl.part(std::string(kSettingsHostPart), NavigationItemHost::typeTag(), /*required=*/false);
    tmpl.part(std::string(kTopHostPart), NavigationTopBarHost::typeTag(), /*required=*/false);
    tmpl.part(std::string(kPaneFooterHostPart), PageHost::typeTag(), /*required=*/false);
    tmpl.part(std::string(kOverflowButtonPart), IconButton::typeTag(), /*required=*/false);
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
    impl_->scrim = part<NavigationPaneScrim>(kScrimPart);
    impl_->paneBackdrop = part<NavigationPaneBackdrop>(kPaneBackdropPart);
    impl_->paneHost = part<NavigationPaneHost>(kPanePart);
    impl_->paneToggle = part<IconButton>(kPaneTogglePart);
    impl_->backButton = part<IconButton>(kBackButtonPart);
    impl_->overflowButton = part<IconButton>(kOverflowButtonPart);
    impl_->paneHeaderHost = part<PageHost>(kPaneHeaderHostPart);
    impl_->searchBox = part<SearchBox>(kSearchBoxPart);
    impl_->itemsHost = part<NavigationItemHost>(kItemsHostPart);
    impl_->footerItemsHost = part<NavigationItemHost>(kFooterItemsHostPart);
    impl_->settingsHost = part<NavigationItemHost>(kSettingsHostPart);
    impl_->topHost = part<NavigationTopBarHost>(kTopHostPart);
    impl_->paneFooterHost = part<PageHost>(kPaneFooterHostPart);

    impl_->paneHeaderSlot = PageHost::kNoSlot;
    impl_->paneFooterSlot = PageHost::kNoSlot;
    impl_->headerSlot = PageHost::kNoSlot;
    impl_->contentSlot = PageHost::kNoSlot;
    impl_->overflowVisible = false;
    impl_->overflowItems.clear();
    if (impl_->overflowButton != nullptr) {
        impl_->overflowButton->tooltip("更多");
        impl_->overflowButton->name("更多");
        impl_->overflowButton->visibility(Visibility::Collapsed);
    }

    if (impl_->paneHost != nullptr) {
        impl_->paneHost->bindParts(impl_->paneHeaderHost, impl_->searchBox, impl_->itemsHost,
                                   impl_->footerItemsHost, impl_->settingsHost,
                                   impl_->topHost, impl_->paneFooterHost);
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
    if (impl_->backButton != nullptr) {
        impl_->backButton->onClick([guard](const RoutedEventArgs&) {
            const Ref<Widget> alive = guard.lock();
            if (alive == nullptr) {
                return;
            }
            if (auto* view = dynamic_cast<NavigationView*>(alive.get()); view != nullptr) {
                view->requestBackFromUser();
            }
        });
    }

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
    syncItems(true);
    syncPartState();
    syncVisualState();
    invalidateMeasure();
}

Size NavigationView::measure(Size availableSize) {
    impl_->ensureParts(*this);
    const Size inner = contentConstraint(availableSize);
    updateAdaptiveMode(inner.width);
    syncVisualState();

    const bool topMode = isTopMode();
    const float paneWidth = topMode ? inner.width : currentPaneWidth();
    const bool sidePaneVisible = !topMode && paneWidth > 0.0f && impl_->paneHost != nullptr;
    Size paneDesired;
    float topBarHeight = 0.0f;
    if (topMode) {
        if (impl_->paneHost != nullptr) {
            paneDesired = detail::measureWidget(*impl_->paneHost, Size{inner.width, kUnbounded});
            topBarHeight = paneDesired.height;
            if (impl_->paneBackdrop != nullptr) {
                detail::measureWidget(*impl_->paneBackdrop, Size{inner.width, topBarHeight});
            }
        }
    } else if (sidePaneVisible) {
        if (impl_->paneBackdrop != nullptr) {
            detail::measureWidget(*impl_->paneBackdrop, Size{paneWidth, inner.height});
        }
        paneDesired = detail::measureWidget(*impl_->paneHost, Size{paneWidth, inner.height});
    }
    impl_->topBarHeight = topBarHeight;

    const bool overlay = isOverlayMode();
    float contentWidth = inner.width;
    if (!topMode && !overlay && sidePaneVisible && std::isfinite(contentWidth)) {
        contentWidth = (std::max)(contentWidth - paneWidth, 0.0f);
    }

    const bool hasHeader = header_.isValid() && impl_->headerHost != nullptr;
    const bool showContentToggle =
        !topMode && paneToggleVisible_ && currentPaneWidth() <= 0.5f &&
        impl_->paneToggle != nullptr;
    const bool showBackButton = backButtonVisible_ && impl_->backButton != nullptr;
    const float backButtonX = showContentToggle ? 8.0f + kToggleSize + 8.0f : 8.0f;
    const float headerLeft =
        showBackButton ? backButtonX + kToggleSize + 4.0f
                       : (showContentToggle ? 8.0f + kToggleSize + 8.0f : 16.0f);
    impl_->contentHeaderHeight = 0.0f;
    if (hasHeader || showContentToggle || showBackButton) {
        float height = kContentHeaderMinHeight;
        if (hasHeader) {
            const float headerWidth =
                std::isfinite(contentWidth)
                    ? (std::max)(contentWidth - headerLeft - 16.0f, 0.0f)
                    : kUnbounded;
            const Size headerDesired =
                detail::measureWidget(*impl_->headerHost, Size{headerWidth, inner.height});
            height = (std::max)(kContentHeaderMinHeight, headerDesired.height + 8.0f);
        }
        impl_->contentHeaderHeight = height;
    }
    if (impl_->paneToggle != nullptr) {
        detail::measureWidget(*impl_->paneToggle, Size{kToggleSize, kToggleSize});
    }
    if (impl_->backButton != nullptr) {
        detail::measureWidget(*impl_->backButton, Size{kToggleSize, kToggleSize});
    }
    if (impl_->overflowButton != nullptr) {
        detail::measureWidget(*impl_->overflowButton,
                              Size{kOverflowButtonSize, kOverflowButtonSize});
    }

    const float topReserve = topMode ? topBarHeight : 0.0f;
    const float bodyHeight =
        std::isfinite(inner.height)
            ? (std::max)(inner.height - impl_->contentHeaderHeight - topReserve, 0.0f)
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
    desired.height += impl_->contentHeaderHeight + topReserve;
    if (topMode) {
        desired.width = (std::max)(desired.width, paneDesired.width);
    } else if (!overlay && sidePaneVisible) {
        desired.width += paneWidth;
        desired.height = (std::max)(desired.height, paneDesired.height);
    } else if (sidePaneVisible) {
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
    const bool topMode = isTopMode();
    const bool overlay = isOverlayMode();
    const float paneWidth =
        (std::min)((std::max)(currentPaneWidth(), 0.0f), width);
    const bool paneVisible = topMode || (paneWidth > 0.0f && impl_->paneHost != nullptr);
    Rect contentRect{0.0f, 0.0f, width, height};
    Rect paneRect{};
    if (topMode) {
        const float topBarHeight =
            (std::min)((std::max)(impl_->topBarHeight, 0.0f), height);
        paneRect = Rect{0.0f, 0.0f, width, topBarHeight};
        contentRect = Rect{0.0f, topBarHeight, width, (std::max)(height - topBarHeight, 0.0f)};
    } else if (paneVisible) {
        paneRect = Rect{0.0f, 0.0f, paneWidth, height};
        if (!overlay) {
            contentRect = Rect{paneWidth, 0.0f, (std::max)(width - paneWidth, 0.0f), height};
        }
    }

    const bool hasHeader = header_.isValid() && impl_->headerHost != nullptr;
    const bool showContentToggle =
        !topMode && paneToggleVisible_ && currentPaneWidth() <= 0.5f &&
        impl_->paneToggle != nullptr;
    const bool showBackButton = backButtonVisible_ && impl_->backButton != nullptr;
    const float backButtonX = showContentToggle ? 8.0f + kToggleSize + 8.0f : 8.0f;
    const float headerLeft =
        showBackButton ? backButtonX + kToggleSize + 4.0f
                       : (showContentToggle ? 8.0f + kToggleSize + 8.0f : 16.0f);
    const float headerHeight = impl_->contentHeaderHeight;

    if (impl_->paneToggle != nullptr) {
        const bool showToggle = paneToggleVisible_ && !topMode;
        impl_->paneToggle->visibility(showToggle ? Visibility::Visible : Visibility::Collapsed);
        if (showToggle) {
            Rect toggleRect;
            if (!topMode && paneVisible) {
                const float x = compactPresentation_
                                    ? (paneWidth - kToggleSize) * 0.5f
                                    : 8.0f;
                toggleRect = Rect{paneRect.x + x, paneRect.y + 8.0f, kToggleSize, kToggleSize};
            } else {
                toggleRect = Rect{contentRect.x + 8.0f,
                                  contentRect.y + (headerHeight - kToggleSize) * 0.5f,
                                  kToggleSize, kToggleSize};
            }
            detail::arrangeWidget(*impl_->paneToggle, toggleRect);
        }
    }
    if (impl_->backButton != nullptr) {
        impl_->backButton->visibility(backButtonVisible_ ? Visibility::Visible
                                                         : Visibility::Collapsed);
        if (showBackButton) {
            detail::arrangeWidget(
                *impl_->backButton,
                Rect{contentRect.x + backButtonX,
                     contentRect.y + (headerHeight - kToggleSize) * 0.5f,
                     kToggleSize, kToggleSize});
        }
    }
    if (impl_->headerHost != nullptr) {
        impl_->headerHost->visibility(hasHeader ? Visibility::Visible
                                                : Visibility::Collapsed);
        if (hasHeader) {
            detail::arrangeWidget(
                *impl_->headerHost,
                Rect{contentRect.x + headerLeft, contentRect.y + 4.0f,
                     (std::max)(contentRect.width - headerLeft - 16.0f, 0.0f),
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
    syncOverflowPresentation();
    syncCompactTooltips();
    if (topMode && impl_->overflowButton != nullptr && impl_->overflowVisible) {
        const float buttonSize = (std::min)(kOverflowButtonSize, paneRect.height);
        detail::arrangeWidget(
            *impl_->overflowButton,
            Rect{paneRect.x + width - kTopBarPadding - buttonSize,
                 paneRect.y + (paneRect.height - buttonSize) * 0.5f, buttonSize, buttonSize});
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
    if (args.code == KeyCode::Left && hasModifier(args.modifiers, Modifier::Alt)) {
        if (backButtonVisible_ && backButtonEnabled_ && backRequested_) {
            requestBackFromUser();
            args.handled = true;
        }
        return;
    }
    if (args.code == KeyCode::Escape) {
        if (isOverlayMode() && paneOpen_) {
            dismissPaneFromUser();
            args.handled = true;
        }
        return;
    }
    if (args.code != KeyCode::Up && args.code != KeyCode::Down &&
        args.code != KeyCode::Home && args.code != KeyCode::End &&
        args.code != KeyCode::Left && args.code != KeyCode::Right) {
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
    const bool topMode = isTopMode();
    std::vector<NavigationItem*> order;
    for (NavigationItem* item : impl_->visibleItems) {
        if (item == nullptr || item->kind() != NavigationItemKind::Item ||
            !item->isVisible() || !item->isEnabled() || !item->isFocusable()) {
            continue;
        }
        if (topMode && impl_->topHost != nullptr && impl_->topHost->isOverflowed(item)) {
            continue;
        }
        order.push_back(item);
    }
    if (topMode && impl_->overflowVisible && impl_->overflowButton != nullptr &&
        focused == impl_->overflowButton) {
        if (order.empty()) {
            return;
        }
        if (args.code == KeyCode::Left || args.code == KeyCode::Up ||
            args.code == KeyCode::End) {
            focusItem(*order.back());
            args.handled = true;
        } else if (args.code == KeyCode::Home) {
            focusItem(*order.front());
            args.handled = true;
        }
        return;
    }
    NavigationItem* focusedItem = nullptr;
    for (Widget* node = focused; node != nullptr; node = node->parent()) {
        if (auto* item = dynamic_cast<NavigationItem*>(node); item != nullptr) {
            if (std::find(order.begin(), order.end(), item) != order.end()) {
                focusedItem = item;
            }
            break;
        }
    }
    if (focusedItem == nullptr) {
        return;
    }
    const auto found = std::find(order.begin(), order.end(), focusedItem);
    const std::size_t index = static_cast<std::size_t>(found - order.begin());
    if (topMode) {
        if (order.empty()) {
            return;
        }
        std::size_t target = index;
        switch (args.code) {
        case KeyCode::Up:
        case KeyCode::Left:
            if (index == 0) {
                return;
            }
            target = index - 1;
            break;
        case KeyCode::Down:
        case KeyCode::Right:
            if (index + 1 >= order.size()) {
                if (impl_->overflowVisible && impl_->overflowButton != nullptr &&
                    impl_->overflowButton->isFocusable()) {
                    (void)router->focus().focus(*impl_->overflowButton);
                    args.handled = true;
                }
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
        return;
    }
    if (compactPresentation_ && isCompactMode() &&
        (args.code == KeyCode::Left || args.code == KeyCode::Right)) {
        if (args.code == KeyCode::Right && focusedItem->hasItems()) {
            focusedItem->showFlyout();
            args.handled = true;
        }
        return;
    }
    if (args.code == KeyCode::Left) {
        if (focusedItem->hasItems() && focusedItem->isExpanded()) {
            focusedItem->isExpanded(false);
            args.handled = true;
            return;
        }
        const auto parent = impl_->parentOf.find(focusedItem);
        if (parent != impl_->parentOf.end() && parent->second != nullptr &&
            std::find(order.begin(), order.end(), parent->second) != order.end()) {
            focusItem(*parent->second);
            args.handled = true;
        }
        return;
    }
    if (args.code == KeyCode::Right) {
        if (focusedItem->hasItems()) {
            if (!focusedItem->isExpanded()) {
                focusedItem->isExpanded(true);
                args.handled = true;
                return;
            }
            for (std::size_t i = index + 1; i < order.size(); ++i) {
                const auto parent = impl_->parentOf.find(order[i]);
                if (parent != impl_->parentOf.end() && parent->second == focusedItem) {
                    focusItem(*order[i]);
                    args.handled = true;
                    return;
                }
            }
        }
        return;
    }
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
    detail::snapshotProperties(*this, properties, PaneDisplayModeKey, IsPaneOpenKey,
                               OpenPaneLengthKey, CompactPaneLengthKey, PaneToggleVisibleKey);
    addProperty(properties, PaneHeaderKey, paneHeader_);
    addProperty(properties, PaneFooterKey, paneFooter_);
    addProperty(properties, HeaderKey, header_);
    if (contentView_ != nullptr) {
        addProperty(properties, ContentViewKey, contentView_);
    } else {
        addProperty(properties, ContentKey, content_);
    }
    detail::snapshotProperties(*this, properties, SearchVisibleKey, SearchPlaceholderKey,
                               SearchTextKey);
    // 条目必须先于选中下标应用，否则下标会先被当成越界而清成 -1。
    addProperty(properties, ItemsKey, items_);
    addProperty(properties, FooterItemsKey, footerItems_);
    addProperty(properties, SettingsVisibleKey, settingsVisible_);
    addProperty(properties, SettingsItemKey, settingsItem_);
    detail::snapshotProperties(*this, properties, BackButtonVisibleKey,
                               BackButtonEnabledKey, SelectedIndexKey);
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
    payload->onBackRequested = backRequested_;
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
        backRequested_ = value->onBackRequested;
    }
}

} // namespace jewel
