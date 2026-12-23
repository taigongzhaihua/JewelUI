#include <jewel/ui/controls/tree_view.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/ui/control_paint.hpp>
#include <jewel/ui/input.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

#include "ui/element_payloads.hpp"
#include "ui/input_internal.hpp"
#include "ui/widget_internal.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {
namespace {

constexpr float kUnbounded = std::numeric_limits<float>::infinity();

// `candidate` 是不是 `ancestor` 的后代（含自身）。
bool isDescendantOf(const Widget& ancestor, const Widget* candidate) noexcept {
    for (const Widget* node = candidate; node != nullptr; node = node->parent()) {
        if (node == &ancestor) {
            return true;
        }
    }
    return false;
}

// 焦点落在 `root` 子树里就清掉；根控件没有路由器时什么都不做。
void clearFocusIn(Widget& root) {
    InputRouter* router = detail::InputAccess::router(root);
    if (router == nullptr) {
        return;
    }
    Widget* focused = router->focus().focused();
    if (focused != nullptr && isDescendantOf(root, focused)) {
        (void)router->focus().clear();
    }
}

// 树的行宿主：竖排条目、只负责布局，不接住空白区域的命中。
class TreeItemsHost final : public Control {
public:
    TreeItemsHost() { init(); }
    explicit TreeItemsHost(Dispatcher& dispatcher) : Control(dispatcher) { init(); }

    static TypeId typeTag() noexcept { return typeIdOf<TreeItemsHost>(); }
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(TreeItemsHost)

    void setItems(const std::vector<Ref<TreeViewItem>>& items, bool quiet) {
        std::vector<Ref<Widget>> next;
        next.reserve(items.size());
        for (const Ref<TreeViewItem>& item : items) {
            if (item != nullptr) {
                next.emplace_back(item);
            }
        }
        if (quiet) {
            detail::WidgetAccess::setChildrenQuiet(*this, std::move(next));
        } else {
            setChildren(std::move(next));
        }
    }

protected:
    Size measure(Size availableSize) override {
        const Size inner = contentConstraint(availableSize);
        float widest = 0.0f;
        float total = 0.0f;
        for (const Ref<Widget>& child : children()) {
            if (child == nullptr || !child->participatesInLayout()) {
                continue;
            }
            const Size desired = detail::measureWidget(*child, Size{inner.width, kUnbounded});
            const Size outer = child->margin().grow(desired);
            widest = (std::max)(widest, outer.width);
            total += outer.height;
        }
        return Size{widest, total};
    }

    void arrange(Rect finalRect) override {
        (void)finalRect;
        const Rect content = contentSlot();
        float y = content.y;
        for (const Ref<Widget>& child : children()) {
            if (child == nullptr || !child->participatesInLayout()) {
                continue;
            }
            const Size desired = child->desiredSize();
            const Thickness margin = child->margin();
            const Size outer = margin.grow(desired);
            const float childWidth =
                (std::max)(content.width - margin.left - margin.right, 0.0f);
            detail::arrangeWidget(*child, Rect{content.x + margin.left, y + margin.top,
                                               childWidth, desired.height});
            y += outer.height;
        }
    }

    bool hitTestCore(Point localPoint, const HitTestOptions& options,
                     HitTestResult& result) const override {
        (void)localPoint;
        (void)options;
        (void)result;
        return false;
    }

private:
    void init() { focusable(false); }
};

} // namespace

TreeViewItem::TreeViewItem() { init(); }

TreeViewItem::TreeViewItem(std::string header) : header_(std::move(header)) { init(); }

TreeViewItem::TreeViewItem(std::string header, std::vector<Ref<TreeViewItem>> items)
    : header_(std::move(header)), items_(std::move(items)) {
    init();
}

TreeViewItem::TreeViewItem(Dispatcher& dispatcher) : Control(dispatcher) { init(); }

TreeViewItem::~TreeViewItem() = default;

void TreeViewItem::init() {
    detail::WidgetAccess::ownChildTree(*this);
    focusable(true);
    focusOnPress(false);
    reveal_.onChanged([this] { onRevealChanged(); });
    reveal_.set(expanded_ ? 1.0f : 0.0f);
}

TreeViewItem& TreeViewItem::header(std::string value) {
    return static_cast<TreeViewItem&>(setProperty(HeaderProperty, std::move(value)));
}

void TreeViewItem::writeHeader(std::string value) {
    if (header_ == value) {
        return;
    }
    header_ = std::move(value);
    invalidateMeasure();
    refreshVisual();
}

TreeViewItem& TreeViewItem::supportingText(std::string value) {
    return static_cast<TreeViewItem&>(setProperty(SupportingTextProperty, std::move(value)));
}

void TreeViewItem::writeSupportingText(std::string value) {
    if (supporting_ == value) {
        return;
    }
    supporting_ = std::move(value);
    invalidateMeasure();
    refreshVisual();
}

TreeViewItem& TreeViewItem::trailingText(std::string value) {
    return static_cast<TreeViewItem&>(setProperty(TrailingTextProperty, std::move(value)));
}

void TreeViewItem::writeTrailingText(std::string value) {
    if (trailing_ == value) {
        return;
    }
    trailing_ = std::move(value);
    invalidateMeasure();
    refreshVisual();
}

TreeViewItem& TreeViewItem::icon(SvgDocument value) {
    return static_cast<TreeViewItem&>(setProperty(IconProperty, std::move(value)));
}

void TreeViewItem::writeIcon(SvgDocument value) {
    if (icon_ == value) {
        return;
    }
    icon_ = std::move(value);
    invalidateMeasure();
    refreshVisual();
}

TreeViewItem& TreeViewItem::items(std::vector<Ref<TreeViewItem>> value) {
    return static_cast<TreeViewItem&>(setProperty(ItemsProperty, std::move(value)));
}

void TreeViewItem::writeItems(std::vector<Ref<TreeViewItem>> value) {
    if (items_ == value) {
        return;
    }
    TreeView* tree = ownerTree();
    bool focusWasInside = false;
    if (host_ != nullptr) {
        if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr) {
            Widget* focused = router->focus().focused();
            focusWasInside = focused != nullptr && isDescendantOf(*this, focused);
        }
    }
    items_ = std::move(value);
    if (host_ != nullptr) {
        syncHostItems(false);
    }
    if (focusWasInside) {
        if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr) {
            Widget* focused = router->focus().focused();
            if (focused != nullptr && !isDescendantOf(*this, focused)) {
                (void)router->focus().clear();
            }
        }
    }
    if (tree != nullptr) {
        tree->pruneSelection();
    }
    syncHostActivation();
    invalidateMeasure();
    refreshVisual();
}

TreeViewItem& TreeViewItem::isExpanded(bool value) {
    return static_cast<TreeViewItem&>(setProperty(IsExpandedProperty, value));
}

void TreeViewItem::writeExpanded(bool value) {
    if (expanded_ == value) {
        return;
    }
    expanded_ = value;
    animateReveal();
    syncHostActivation();
    refreshVisual();
    invalidateMeasure();
}

void TreeViewItem::toggle() {
    isExpanded(!expanded_);
    ExpandedHandler handler = expandedChanged_;
    if (handler) {
        handler(expanded_);
    }
}

TreeViewItem& TreeViewItem::onExpandedChanged(ExpandedHandler handler) {
    expandedChanged_ = std::move(handler);
    return *this;
}

TreeViewItem& TreeViewItem::selected(bool value) {
    return static_cast<TreeViewItem&>(setProperty(SelectedProperty, value));
}

void TreeViewItem::writeSelected(bool value) {
    if (selected_ == value) {
        return;
    }
    selected_ = value;
    refreshVisual();
}

TreeViewItem* TreeViewItem::itemAt(std::size_t index) const noexcept {
    return index < items_.size() ? items_[index].get() : nullptr;
}

TreeViewItem* TreeViewItem::parentItem() const noexcept {
    for (Widget* node = parent(); node != nullptr; node = node->parent()) {
        if (auto* item = dynamic_cast<TreeViewItem*>(node); item != nullptr) {
            return item;
        }
    }
    return nullptr;
}

int TreeViewItem::depth() const noexcept {
    int count = 0;
    for (Widget* node = parent(); node != nullptr; node = node->parent()) {
        if (dynamic_cast<TreeViewItem*>(node) != nullptr) {
            ++count;
        }
    }
    return count;
}

TreeView* TreeViewItem::ownerTree() const noexcept {
    for (Widget* node = parent(); node != nullptr; node = node->parent()) {
        if (auto* tree = dynamic_cast<TreeView*>(node); tree != nullptr) {
            return tree;
        }
    }
    return nullptr;
}

void TreeViewItem::performActivate() {
    if (!isEnabled()) {
        return;
    }
    if (TreeView* tree = ownerTree(); tree != nullptr) {
        tree->activateItem(*this);
    }
}

void TreeViewItem::ensureHost() {
    if (host_ != nullptr || !hasItems()) {
        return;
    }
    auto* host = new TreeItemsHost();
    host->clipToBounds(true);
    host->visibility(Visibility::Collapsed);
    host_ = Ref<Widget>(host);
    detail::WidgetAccess::setChildrenQuiet(*this, {host_});
    syncHostItems(true);
    syncHostActivation();
}

void TreeViewItem::syncHostItems(bool quiet) {
    if (host_ == nullptr) {
        return;
    }
    auto* host = static_cast<TreeItemsHost*>(host_.get());
    host->setItems(items_, quiet);
}

void TreeViewItem::syncHostActivation() {
    if (host_ == nullptr) {
        return;
    }
    const bool active = hasItems() && reveal_.get() > 0.0f;
    const Visibility next = active ? Visibility::Visible : Visibility::Collapsed;
    if (host_->visibility() != next) {
        host_->visibility(next);
    }
    if (!active) {
        clearFocusIn(*host_);
    }
}

void TreeViewItem::animateReveal() {
    const float target = expanded_ ? 1.0f : 0.0f;
    if (revealAnimation_.isValid()) {
        revealAnimation_.cancel();
    }
    if (reveal_.get() == target) {
        return;
    }
    const detail::AnimMotion motion = detail::motionOf(
        theme(), expanded_ ? style::MotionToken::StandardDecelerate
                           : style::MotionToken::StandardAccelerate);
    if (!(motion.duration > anim::Duration::zero())) {
        reveal_.set(target);
        return;
    }
    revealAnimation_ = animate(anim::tween(reveal_, target, motion.duration, motion.easing));
}

void TreeViewItem::onRevealChanged() {
    syncHostActivation();
    refreshVisual();
    invalidateMeasure();
}

void TreeViewItem::refreshVisual() {
    visual_->stateChanged(view());
    invalidatePaint();
}

style::TreeViewItemView TreeViewItem::view() const {
    return style::TreeViewItemView{
        .theme = theme(),
        .bounds = rowRect_,
        .dpiScale = dpiScale(),
        .header = header_,
        .supportingText = supporting_,
        .trailingText = trailing_,
        .icon = icon_,
        .depth = depth(),
        .enabled = isEnabled(),
        .hovered = hovered_,
        .pressed = pressed_,
        .focused = isFocused(),
        .selected = selected_,
        .expandable = hasItems(),
        .expanded = expanded_,
        .reveal = std::clamp(reveal_.get(), 0.0f, 1.0f),
    };
}

Size TreeViewItem::measure(Size availableSize) {
    ensureHost();
    syncHostActivation();
    const Size inner = contentConstraint(availableSize);
    style::TreeViewItemView snapshot = view();
    snapshot.bounds = Rect{0.0f, 0.0f, std::isfinite(inner.width) ? inner.width : 0.0f,
                           rowHeight_};
    const Size rowSize = visual_->measure(snapshot, inner);
    rowHeight_ = (std::max)(rowSize.height, 0.0f);

    float childrenHeight = 0.0f;
    float childrenWidth = 0.0f;
    if (host_ != nullptr && hasItems() && reveal_.get() > 0.0f) {
        const Size hostSize = detail::measureWidget(*host_, Size{inner.width, kUnbounded});
        childrenHeight = (std::max)(hostSize.height, 0.0f);
        childrenWidth = (std::max)(hostSize.width, 0.0f);
    }
    childrenHeight_ = childrenHeight;

    const float reveal = std::clamp(reveal_.get(), 0.0f, 1.0f);
    float width = (std::max)(rowSize.width, childrenWidth);
    if (std::isfinite(inner.width)) {
        width = (std::min)(width, (std::max)(inner.width, 0.0f));
    }
    return Size{(std::max)(width, 0.0f), rowHeight_ + reveal * childrenHeight_};
}

void TreeViewItem::arrange(Rect finalRect) {
    (void)finalRect;
    ensureHost();
    const Rect slot = contentSlot();
    const float width = (std::max)(slot.width, 0.0f);
    rowRect_ = Rect{slot.x, slot.y, width, rowHeight_};
    if (host_ != nullptr && hasItems() && reveal_.get() > 0.0f) {
        const float reveal = std::clamp(reveal_.get(), 0.0f, 1.0f);
        detail::arrangeWidget(*host_, Rect{slot.x, slot.y + rowHeight_, width,
                                           reveal * childrenHeight_});
    }
}

Shape TreeViewItem::rowSurface() const {
    if (!(rowRect_.width > 0.0f) || !(rowRect_.height > 0.0f)) {
        return Shape{};
    }
    return rectShape(rowRect_);
}

Shape TreeViewItem::surfaceGeometry() const { return rowSurface(); }

void TreeViewItem::paint(PaintContext& context) {
    const style::TreeViewItemView snapshot = view();
    if (snapshot.bounds.width > 0.0f && snapshot.bounds.height > 0.0f) {
        visual_->paint(context, snapshot);
    }
}

void TreeViewItem::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
    const bool inRow = rowRect_.contains(args.position);
    if (args.action == PointerAction::Enter || args.action == PointerAction::Move) {
        if (!pressed_ && hovered_ != inRow) {
            hovered_ = inRow;
            refreshVisual();
        }
        return;
    }
    if (args.action == PointerAction::Leave) {
        if (hovered_) {
            hovered_ = false;
            refreshVisual();
        }
        return;
    }
    if (args.action == PointerAction::Cancel) {
        if (pressed_ || hovered_) {
            pressed_ = false;
            pressedOnChevron_ = false;
            hovered_ = false;
            visual_->released(view());
            refreshVisual();
        }
        args.handled = true;
        return;
    }
    if (args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        if (!inRow) {
            return;
        }
        const Rect chevron = hasItems() ? visual_->chevronBounds(view()) : Rect{};
        pressed_ = true;
        pressedOnChevron_ = hasItems() && chevron.contains(args.position);
        hovered_ = true;
        visual_->pressed(view(), args.position);
        refreshVisual();
        args.handled = true;
        return;
    }
    if (args.action == PointerAction::Up) {
        if (!pressed_) {
            return;
        }
        const bool inside = inRow;
        const Rect chevron = hasItems() ? visual_->chevronBounds(view()) : Rect{};
        const bool onChevron = hasItems() && chevron.contains(args.position);
        const bool wasChevron = pressedOnChevron_;
        pressed_ = false;
        pressedOnChevron_ = false;
        hovered_ = inside;
        visual_->released(view());
        refreshVisual();
        args.handled = true;
        if (!inside || wasChevron != onChevron) {
            return;
        }
        if (wasChevron) {
            toggle();
        } else {
            performActivate();
        }
    }
}

void TreeViewItem::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    if (args.code == KeyCode::Space || args.code == KeyCode::Enter) {
        performActivate();
        args.handled = true;
    }
}

void TreeViewItem::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    refreshVisual();
}

void TreeViewItem::onEnabledChanged(bool enabled) {
    Control::onEnabledChanged(enabled);
    if (!enabled) {
        hovered_ = false;
        pressed_ = false;
        pressedOnChevron_ = false;
        clearFocusIn(*this);
    }
    refreshVisual();
}

void TreeViewItem::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    detail::snapshotProperties(*this, properties, HeaderProperty, SupportingTextProperty, TrailingTextProperty);
    addProperty(properties, IconProperty, icon_);
    addProperty(properties, ItemsProperty, items_);
    detail::snapshotProperties(*this, properties, IsExpandedProperty, SelectedProperty);
}

std::shared_ptr<const detail::ElementPayload> TreeViewItem::snapshotPayload() const {
    auto payload = std::make_shared<detail::TreeViewItemPayload>();
    payload->onExpandedChanged = expandedChanged_;
    return payload;
}

void TreeViewItem::applyElement(const detail::ElementPayload& payload) {
    if (const auto* value = dynamic_cast<const detail::TreeViewItemPayload*>(&payload);
        value != nullptr) {
        expandedChanged_ = value->onExpandedChanged;
    }
}

TreeView::TreeView() { init(); }

TreeView::TreeView(Dispatcher& dispatcher) : Control(dispatcher) { init(); }

TreeView::~TreeView() = default;

void TreeView::init() {
    detail::WidgetAccess::ownChildTree(*this);
    focusable(false);
    clipToBounds(true);
}

TreeView& TreeView::roots(std::vector<Ref<TreeViewItem>> value) {
    return static_cast<TreeView&>(setProperty(RootsProperty, std::move(value)));
}

void TreeView::writeRoots(std::vector<Ref<TreeViewItem>> value) {
    if (roots_ == value) {
        return;
    }
    bool focusWasInside = false;
    if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr) {
        Widget* focused = router->focus().focused();
        focusWasInside = focused != nullptr && isDescendantOf(*this, focused);
    }
    roots_ = std::move(value);
    if (host_ != nullptr) {
        syncHostItems(false);
    }
    if (focusWasInside) {
        if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr) {
            Widget* focused = router->focus().focused();
            if (focused != nullptr && !isDescendantOf(*this, focused)) {
                (void)router->focus().clear();
            }
        }
    }
    pruneSelection();
    detail::invalidateMeasureAndPaint(*this);
}

TreeView& TreeView::selectionMode(SelectionMode value) {
    return static_cast<TreeView&>(setProperty(SelectionModeProperty, value));
}

void TreeView::writeSelectionMode(SelectionMode value) {
    if (selectionMode_ == value) {
        return;
    }
    selectionMode_ = value;
    std::vector<Ref<TreeViewItem>> next = selectedItems_;
    normalizeSelection(next);
    if (next != selectedItems_) {
        selectedItems_ = std::move(next);
        applySelectionToItems();
        notifySelectionKeys();
    }
    invalidatePaint();
}

TreeView& TreeView::selectedItems(std::vector<Ref<TreeViewItem>> value) {
    return static_cast<TreeView&>(setProperty(SelectedItemsProperty, std::move(value)));
}

void TreeView::writeSelectedItems(std::vector<Ref<TreeViewItem>> value) {
    normalizeSelection(value);
    if (selectedItems_ == value) {
        return;
    }
    selectedItems_ = std::move(value);
    applySelectionToItems();
    // 本键由 setProperty 通知；单条目键从同一状态派生，这里补一次。
    notifyPropertyChanged(SelectedItemProperty);
    invalidatePaint();
}

TreeView& TreeView::selectedItem(TreeViewItem* value) {
    if (value == nullptr) {
        return selectedItems({});
    }
    if (Ref<TreeViewItem> found = findItemRef(*value); found != nullptr) {
        setProperty(SelectedItemProperty, std::move(found));
    }
    return *this;
}

void TreeView::writeSelectedItem(Ref<TreeViewItem> value) {
    // 多选模式下把已选中的条目写回单条目属性（通常是双向绑定回写首个选中项）时保持
    // 集合不变，避免一次回写把多选裁成单选。
    if (value != nullptr && selectionMode_ == SelectionMode::Multiple &&
        isSelected(*value)) {
        return;
    }
    std::vector<Ref<TreeViewItem>> next;
    if (value != nullptr && selectionMode_ != SelectionMode::None) {
        if (Ref<TreeViewItem> found = findItemRef(*value); found != nullptr) {
            next.push_back(std::move(found));
        }
    }
    normalizeSelection(next);
    if (selectedItems_ == next) {
        return;
    }
    selectedItems_ = std::move(next);
    applySelectionToItems();
    // 本键由 setProperty 通知；集合键从同一状态派生，这里补一次。
    notifyPropertyChanged(SelectedItemsProperty);
    invalidatePaint();
}

Ref<TreeViewItem> TreeView::selectedItemValue() const {
    if (!selectedItems_.empty()) {
        return selectedItems_.front();
    }
    return {};
}

TreeViewItem* TreeView::selectedItem() const noexcept {
    return selectedItems_.empty() ? nullptr : selectedItems_.front().get();
}

bool TreeView::isSelected(const TreeViewItem& item) const noexcept {
    for (const Ref<TreeViewItem>& entry : selectedItems_) {
        if (entry.get() == &item) {
            return true;
        }
    }
    return false;
}

TreeView& TreeView::onSelectionChanged(SelectionHandler handler) {
    selectionChanged_ = std::move(handler);
    return *this;
}

TreeView& TreeView::onItemInvoked(InvokeHandler handler) {
    itemInvoked_ = std::move(handler);
    return *this;
}

void TreeView::ensureHost() {
    if (host_ != nullptr) {
        return;
    }
    auto* host = new TreeItemsHost();
    host->clipToBounds(true);
    host_ = Ref<Widget>(host);
    detail::WidgetAccess::setChildrenQuiet(*this, {host_});
    syncHostItems(true);
}

void TreeView::syncHostItems(bool quiet) {
    if (host_ == nullptr) {
        return;
    }
    auto* host = static_cast<TreeItemsHost*>(host_.get());
    host->setItems(roots_, quiet);
}

void TreeView::normalizeSelection(std::vector<Ref<TreeViewItem>>& selection) const {
    if (selectionMode_ == SelectionMode::None) {
        selection.clear();
        return;
    }
    std::vector<Ref<TreeViewItem>> next;
    next.reserve(selection.size());
    for (const Ref<TreeViewItem>& item : selection) {
        if (item == nullptr || !containsItem(*item)) {
            continue;
        }
        if (std::find(next.begin(), next.end(), item) != next.end()) {
            continue;
        }
        next.push_back(item);
        if (selectionMode_ == SelectionMode::Single) {
            break;
        }
    }
    selection = std::move(next);
}

void TreeView::applySelectionToItems() const {
    const auto apply = [this](const std::vector<Ref<TreeViewItem>>& items, auto& self) -> void {
        for (const Ref<TreeViewItem>& item : items) {
            if (item == nullptr) {
                continue;
            }
            item->selected(isSelected(*item));
            self(item->items(), self);
        }
    };
    apply(roots_, apply);
}

bool TreeView::applySelection(std::vector<Ref<TreeViewItem>> next) {
    normalizeSelection(next);
    if (selectedItems_ == next) {
        return false;
    }
    selectedItems_ = std::move(next);
    applySelectionToItems();
    notifySelectionKeys();
    invalidatePaint();
    return true;
}

void TreeView::notifySelectionKeys() {
    notifyPropertyChanged(SelectedItemProperty);
    notifyPropertyChanged(SelectedItemsProperty);
}

void TreeView::activateItem(TreeViewItem& item) {
    if (!isEnabled() || !item.isEnabled() || !containsItem(item)) {
        return;
    }
    const WeakRef<Widget> guard = weakSelf();
    const Ref<TreeViewItem> ref = findItemRef(item);
    bool changed = false;
    if (ref != nullptr && selectionMode_ != SelectionMode::None) {
        std::vector<Ref<TreeViewItem>> next = selectedItems_;
        if (selectionMode_ == SelectionMode::Single) {
            next = {ref};
        } else {
            const auto found = std::find(next.begin(), next.end(), ref);
            if (found != next.end()) {
                next.erase(found);
            } else {
                next.push_back(ref);
            }
        }
        changed = applySelection(std::move(next));
        if (guard.lock() == nullptr) {
            return;
        }
    }
    if (changed) {
        SelectionHandler handler = selectionChanged_;
        if (handler) {
            handler(&item);
            if (guard.lock() == nullptr) {
                return;
            }
        }
    }
    InvokeHandler handler = itemInvoked_;
    if (handler) {
        handler(&item);
    }
}

void TreeView::pruneSelection() {
    std::vector<Ref<TreeViewItem>> next = selectedItems_;
    normalizeSelection(next);
    if (next == selectedItems_) {
        applySelectionToItems();
        return;
    }
    selectedItems_ = std::move(next);
    applySelectionToItems();
    notifySelectionKeys();
    invalidatePaint();
}

bool TreeView::containsItem(const TreeViewItem& item) const {
    const auto contains = [&item](const std::vector<Ref<TreeViewItem>>& items, auto& self) -> bool {
        for (const Ref<TreeViewItem>& entry : items) {
            if (entry == nullptr) {
                continue;
            }
            if (entry.get() == &item) {
                return true;
            }
            if (self(entry->items(), self)) {
                return true;
            }
        }
        return false;
    };
    return contains(roots_, contains);
}

Ref<TreeViewItem> TreeView::findItemRef(const TreeViewItem& item) const {
    std::vector<Ref<TreeViewItem>> stack = roots_;
    while (!stack.empty()) {
        Ref<TreeViewItem> current = std::move(stack.back());
        stack.pop_back();
        if (current == nullptr) {
            continue;
        }
        if (current.get() == &item) {
            return current;
        }
        for (const Ref<TreeViewItem>& child : current->items()) {
            if (child != nullptr) {
                stack.push_back(child);
            }
        }
    }
    return {};
}

std::vector<TreeViewItem*> TreeView::visibleItems() const {
    std::vector<TreeViewItem*> order;
    const auto visit = [&order](const std::vector<Ref<TreeViewItem>>& items,
                                auto& self) -> void {
        for (const Ref<TreeViewItem>& entry : items) {
            if (entry == nullptr) {
                continue;
            }
            TreeViewItem* item = entry.get();
            if (!item->participatesInLayout() || !item->isVisible() || !item->isEnabled() ||
                !item->isFocusable()) {
                continue;
            }
            order.push_back(item);
            if (item->isExpanded() && item->hasItems()) {
                self(item->items(), self);
            }
        }
    };
    visit(roots_, visit);
    return order;
}

TreeViewItem* TreeView::focusedItem() const {
    InputRouter* router = detail::InputAccess::router(*this);
    if (router == nullptr) {
        return nullptr;
    }
    Widget* focused = router->focus().focused();
    for (Widget* node = focused; node != nullptr; node = node->parent()) {
        if (auto* item = dynamic_cast<TreeViewItem*>(node); item != nullptr) {
            return containsItem(*item) ? item : nullptr;
        }
    }
    return nullptr;
}

Size TreeView::measure(Size availableSize) {
    ensureHost();
    const Size inner = contentConstraint(availableSize);
    const Size hostSize = detail::measureWidget(*host_, inner);
    float width = hostSize.width;
    if (std::isfinite(inner.width)) {
        width = (std::min)(width, (std::max)(inner.width, 0.0f));
    }
    return Size{(std::max)(width, 0.0f), (std::max)(hostSize.height, 0.0f)};
}

void TreeView::arrange(Rect finalRect) {
    (void)finalRect;
    ensureHost();
    detail::arrangeWidget(*host_, contentSlot());
}

void TreeView::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.action != KeyAction::Down || args.handled) {
        return;
    }
    if (args.phase != RoutingPhase::Target && args.phase != RoutingPhase::Bubble) {
        return;
    }
    InputRouter* router = detail::InputAccess::router(*this);
    if (router == nullptr) {
        return;
    }
    TreeViewItem* current = focusedItem();
    if (current == nullptr) {
        return;
    }
    std::vector<TreeViewItem*> order = visibleItems();
    const auto found = std::find(order.begin(), order.end(), current);
    if (found == order.end()) {
        return;
    }
    const std::size_t index = static_cast<std::size_t>(found - order.begin());
    std::size_t target = index;
    FocusManager& focus = router->focus();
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
    case KeyCode::Right: {
        if (!current->hasItems()) {
            return;
        }
        if (!current->isExpanded()) {
            current->toggle();
            args.handled = true;
            return;
        }
        TreeViewItem* child = nullptr;
        for (const Ref<TreeViewItem>& candidate : current->items()) {
            if (candidate != nullptr && candidate->isVisible() && candidate->isEnabled() &&
                candidate->isFocusable()) {
                child = candidate.get();
                break;
            }
        }
        if (child == nullptr) {
            return;
        }
        args.handled = focus.focus(*child);
        return;
    }
    case KeyCode::Left: {
        if (current->hasItems() && current->isExpanded()) {
            current->toggle();
            args.handled = true;
            return;
        }
        TreeViewItem* parent = current->parentItem();
        if (parent == nullptr || !containsItem(*parent)) {
            return;
        }
        args.handled = focus.focus(*parent);
        return;
    }
    default:
        return;
    }
    if (target == index) {
        return;
    }
    args.handled = focus.focus(*order[target]);
}

void TreeView::onEnabledChanged(bool enabled) {
    Control::onEnabledChanged(enabled);
    if (!enabled) {
        clearFocusIn(*this);
    }
    invalidatePaint();
}

bool TreeView::hitTestCore(Point localPoint, const HitTestOptions& options,
                           HitTestResult& result) const {
    (void)localPoint;
    (void)options;
    (void)result;
    return false;
}

void TreeView::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, RootsProperty, roots_);
    addProperty(properties, SelectionModeProperty, selectionMode_);
    addProperty(properties, SelectedItemsProperty, selectedItems_);
    addProperty(properties, SelectedItemProperty, selectedItemValue());
}

void TreeView::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    onItemInvoked([command](TreeViewItem*) { command(); });
}

std::shared_ptr<const detail::ElementPayload> TreeView::snapshotPayload() const {
    auto payload = std::make_shared<detail::TreeViewPayload>();
    payload->onSelectionChanged = selectionChanged_;
    payload->onItemInvoked = itemInvoked_;
    return payload;
}

void TreeView::applyElement(const detail::ElementPayload& payload) {
    if (const auto* value = dynamic_cast<const detail::TreeViewPayload*>(&payload);
        value != nullptr) {
        selectionChanged_ = value->onSelectionChanged;
        itemInvoked_ = value->onItemInvoked;
    }
}

} // namespace jewel
