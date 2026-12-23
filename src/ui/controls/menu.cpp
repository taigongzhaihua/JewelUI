#include <jewel/ui/controls/menu.hpp>

#include <jewel/ui/window.hpp>

#include <algorithm>
#include <limits>
#include <utility>

#include "ui/input_internal.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {
namespace {

constexpr float kUnbounded = std::numeric_limits<float>::infinity();

bool selectableItem(const Ref<MenuItem>& item) {
    return item != nullptr && item->isSelectable();
}

} // namespace

// 菜单项视口：菜单项是真正参与绘制与命中测试的子控件，但滚动时只有落在卡片矩形里
// 的部分应当可见、可点。视口自己不做外观，只负责把子项按「内边距 + 滚动偏移」排好并
// 用 clipToBounds 裁掉卡片之外的部分；卡片与阴影仍由 Menu 画。
class Menu::Impl {
public:
    class Viewport final : public Control {
    public:
        Viewport() { init(); }
        explicit Viewport(Dispatcher& dispatcher) : Control(dispatcher) { init(); }

        static TypeId typeTag() noexcept { return typeIdOf<Viewport>(); }
        TypeId typeId() const noexcept override { return typeTag(); }

        void setItems(std::vector<Ref<MenuItem>> items) {
            std::vector<Ref<Widget>> children;
            children.reserve(items.size());
            for (const Ref<MenuItem>& item : items) {
                if (item != nullptr) {
                    children.emplace_back(item);
                }
            }
            setChildren(std::move(children));
        }

        void configure(Thickness padding, float scrollOffset) {
            padding_ = padding;
            scrollOffset_ = scrollOffset;
        }

        void setScrollOffset(float value) {
            if (scrollOffset_ == value) {
                return;
            }
            scrollOffset_ = value;
            invalidateArrange();
        }

    protected:
        Size measure(Size availableSize) override {
            (void)availableSize;
            Size content;
            for (const Ref<Widget>& child : children()) {
                if (!child || !child->participatesInLayout()) {
                    continue;
                }
                const Size desired = detail::measureWidget(*child, Size{kUnbounded, kUnbounded});
                const Size outer = child->margin().grow(desired);
                content.width = (std::max)(content.width, outer.width);
                content.height += outer.height;
            }
            return content;
        }

        void arrange(Rect finalRect) override {
            (void)finalRect;
            const Rect local{0.0f, 0.0f, localBounds().width, localBounds().height};
            float y = padding_.top - scrollOffset_;
            for (const Ref<Widget>& child : children()) {
                if (!child || !child->participatesInLayout()) {
                    continue;
                }
                const Size outer = child->margin().grow(child->desiredSize());
                const auto* item = dynamic_cast<const MenuItem*>(child.get());
                const bool fullWidth =
                    item != nullptr && (item->kind() == MenuItemKind::Separator ||
                                        item->kind() == MenuItemKind::Gap);
                const float x = fullWidth ? local.x : local.x + padding_.left;
                const float width =
                    fullWidth ? local.width
                              : (std::max)(local.width - padding_.left - padding_.right, 0.0f);
                detail::arrangeWidget(*child, Rect{x, y, width, outer.height});
                y += outer.height;
            }
        }

    private:
        void init() {
            focusable(false);
            clipToBounds(true);
        }

        Thickness padding_;
        float scrollOffset_ = 0.0f;
    };

    std::vector<Ref<MenuItem>> items;
    Viewport* viewport = nullptr;
    std::size_t highlighted = Menu::kNoEntry;
    std::size_t initialHighlight = Menu::kNoEntry;
    std::size_t expandedRow = Menu::kNoEntry;
    float scrollOffset = 0.0f;
    std::string typed;
    Menu::ActivateHandler activate;
    Menu::DismissHandler dismiss;
    Size contentSize;
    std::vector<Rect> groups;
};

Menu::Menu() { initialize(nullptr); }

Menu::Menu(Dispatcher& dispatcher) : Control(dispatcher) { initialize(&dispatcher); }

Menu::~Menu() = default;

void Menu::initialize(Dispatcher* dispatcher) {
    detail::WidgetAccess::ownChildTree(*this);
    impl_ = std::make_unique<Impl>();
    focusable(true);
    Ref<Impl::Viewport> viewport =
        dispatcher != nullptr ? Ref<Impl::Viewport>(new Impl::Viewport(*dispatcher))
                              : Ref<Impl::Viewport>(new Impl::Viewport());
    impl_->viewport = viewport.get();
    setChildren({Ref<Widget>(viewport)});
}

Menu& Menu::items(std::vector<Ref<MenuItem>> value) {
    impl_->items = std::move(value);
    impl_->highlighted = kNoEntry;
    impl_->initialHighlight = kNoEntry;
    impl_->expandedRow = kNoEntry;
    impl_->scrollOffset = 0.0f;
    impl_->typed.clear();
    impl_->contentSize = Size{};
    if (impl_->viewport != nullptr) {
        impl_->viewport->setItems(impl_->items);
        impl_->viewport->setScrollOffset(0.0f);
    }
    for (const Ref<MenuItem>& item : impl_->items) {
        if (item == nullptr) {
            continue;
        }
        item->setActive(false);
        item->setFocusVisible(false);
        if (item->isFocusable()) {
            item->focusable(false);
        }
    }
    updatePresentation();
    visual_->stateChanged(view());
    detail::invalidateMeasureAndPaint(*this);
    return *this;
}

const std::vector<Ref<MenuItem>>& Menu::items() const noexcept { return impl_->items; }

std::size_t Menu::itemCount() const noexcept { return impl_->items.size(); }

MenuItem* Menu::itemAt(std::size_t index) const noexcept {
    return index < impl_->items.size() ? impl_->items[index].get() : nullptr;
}

std::shared_ptr<const detail::ElementPayload> Menu::snapshotPayload() const {
    return std::make_shared<detail::EventPayload>(nullptr, TypeId{},
        [activate = impl_->activate, dismiss = impl_->dismiss](Widget& widget) {
            dynamic_cast<Menu&>(widget).onActivate(activate).onDismiss(dismiss);
        });
}

Menu& Menu::onActivate(ActivateHandler handler) {
    impl_->activate = std::move(handler);
    return *this;
}

Menu& Menu::onDismiss(DismissHandler handler) {
    impl_->dismiss = std::move(handler);
    return *this;
}

Menu& Menu::initialHighlight(std::size_t index) {
    impl_->initialHighlight = index < impl_->items.size() ? index : kNoEntry;
    return *this;
}

std::size_t Menu::initialHighlight() const noexcept { return impl_->initialHighlight; }

std::size_t Menu::highlighted() const noexcept { return impl_->highlighted; }

float Menu::scrollOffset() const noexcept { return impl_->scrollOffset; }

Thickness Menu::visualInset() const { return Thickness::all(visual_->shadowBleed()); }

style::MenuView Menu::view() {
    updateGroupBounds();
    return style::MenuView{
        .theme = theme(),
        .bounds = localBounds(),
        .contentSize = impl_->contentSize,
        .groups = impl_->groups,
        .active = impl_->expandedRow == kNoEntry,
        .dpiScale = dpiScale(),
    };
}

void Menu::updateGroupBounds() {
    impl_->groups.clear();
    const Rect card = visualInset().deflate(localBounds());
    if (!(card.width > 0.0f) || !(card.height > 0.0f) || impl_->items.empty()) {
        return;
    }
    const Thickness padding = visual_->contentPadding();
    const auto appendGroup = [this, &card, &padding](float firstSlotTop, float lastSlotBottom) {
        const float top = firstSlotTop - padding.top;
        impl_->groups.push_back(Rect{card.x, top, card.width,
                                     lastSlotBottom + padding.bottom - top});
    };
    float y = card.y + padding.top - impl_->scrollOffset;
    bool hasContent = false;
    float groupTop = 0.0f;
    float groupBottom = 0.0f;
    for (std::size_t index = 0; index < impl_->items.size(); ++index) {
        const MenuItem* item = impl_->items[index].get();
        if (item == nullptr || !item->participatesInLayout()) {
            continue;
        }
        const float extent = itemExtent(index);
        if (item->kind() == MenuItemKind::Gap) {
            if (hasContent) {
                appendGroup(groupTop, groupBottom);
                hasContent = false;
            }
            y += extent;
            continue;
        }
        if (!hasContent) {
            groupTop = y;
            hasContent = true;
        }
        groupBottom = y + extent;
        y += extent;
    }
    if (hasContent) {
        appendGroup(groupTop, groupBottom);
    }
    // 单组菜单（含只有首尾 Gap 的边缘情况）沿用一张固定卡片：滚动只挪里面行。
    if (impl_->groups.size() <= 1) {
        impl_->groups.clear();
    }
}

void Menu::updatePresentation() {
    bool icons = false;
    bool marks = false;
    bool submenus = false;
    bool trailingIcons = false;
    for (const Ref<MenuItem>& item : impl_->items) {
        if (item == nullptr || item->kind() != MenuItemKind::Item) {
            continue;
        }
        if (!item->icon().isEmpty()) {
            icons = true;
        }
        if (item->mark() != MenuMark::None) {
            marks = true;
        }
        if (item->submenu() != nullptr) {
            submenus = true;
        }
        if (!item->trailingIcon().isEmpty()) {
            trailingIcons = true;
        }
    }
    // 只有整列首尾行才贴菜单外圆角；标题、分隔线与 Gap 同样是行，只是形式不同，
    // 因此它们占据首尾位置时，里面的可交互项不会误拿大圆角。Gap 两侧属于内部边界。
    std::size_t firstItem = kNoEntry;
    std::size_t lastItem = kNoEntry;
    for (std::size_t index = 0; index < impl_->items.size(); ++index) {
        if (impl_->items[index] == nullptr) {
            continue;
        }
        if (firstItem == kNoEntry) {
            firstItem = index;
        }
        lastItem = index;
    }
    for (const Ref<MenuItem>& item : impl_->items) {
        if (item != nullptr) {
            item->setMenuPresentation(icons, marks, submenus, trailingIcons);
            item->setMenuEdges(false, false);
        }
    }
    if (firstItem != kNoEntry) {
        const bool single = firstItem == lastItem;
        if (MenuItem* item = impl_->items[firstItem].get(); item != nullptr) {
            item->setMenuEdges(true, single);
        }
        if (!single) {
            if (MenuItem* item = impl_->items[lastItem].get(); item != nullptr) {
                item->setMenuEdges(false, true);
            }
        }
    }
}

std::size_t Menu::indexOf(const MenuItem* item) const noexcept {
    if (item == nullptr) {
        return kNoEntry;
    }
    for (std::size_t index = 0; index < impl_->items.size(); ++index) {
        if (impl_->items[index].get() == item) {
            return index;
        }
    }
    return kNoEntry;
}

bool Menu::menuHasFocus() const {
    const InputRouter* router = detail::InputAccess::router(*this);
    if (router == nullptr) {
        return false;
    }
    for (Widget* node = router->focus().focused(); node != nullptr; node = node->parent()) {
        if (node == this) {
            return true;
        }
    }
    return false;
}

void Menu::applyRovingFocus(bool focusVisible) {
    const bool hasActive = impl_->highlighted < impl_->items.size() &&
                           selectableItem(impl_->items[impl_->highlighted]);
    for (std::size_t index = 0; index < impl_->items.size(); ++index) {
        MenuItem* item = impl_->items[index].get();
        if (item == nullptr) {
            continue;
        }
        const bool active = hasActive && index == impl_->highlighted;
        item->setActive(active);
        item->setFocusVisible(active && focusVisible);
        if (item->isFocusable() != active) {
            item->focusable(active);
        }
    }
}

void Menu::applyActiveHighlight() {
    const bool hasActive = impl_->highlighted < impl_->items.size() &&
                           selectableItem(impl_->items[impl_->highlighted]);
    for (std::size_t index = 0; index < impl_->items.size(); ++index) {
        MenuItem* item = impl_->items[index].get();
        if (item == nullptr) {
            continue;
        }
        item->setActive(hasActive && index == impl_->highlighted);
        item->setFocusVisible(false);
    }
}

void Menu::highlightFromPointer(std::size_t index) {
    if (index >= impl_->items.size() || !selectableItem(impl_->items[index])) {
        index = kNoEntry;
    }
    const bool changed = impl_->highlighted != index;
    impl_->highlighted = index;
    applyActiveHighlight();
    if (changed) {
        ensureVisible(index);
        invalidatePaint();
    }
}

void Menu::focusActiveItem() {
    if (!menuHasFocus() || impl_->highlighted >= impl_->items.size()) {
        return;
    }
    MenuItem* item = impl_->items[impl_->highlighted].get();
    if (item == nullptr || !item->isSelectable()) {
        return;
    }
    InputRouter* router = detail::InputAccess::router(*this);
    if (router == nullptr || router->focus().focused() == item) {
        return;
    }
    (void)router->focus().focus(*item);
}

void Menu::setHighlighted(std::size_t index, bool moveFocus, bool focusVisible) {
    if (index >= impl_->items.size() || !selectableItem(impl_->items[index])) {
        index = kNoEntry;
    }
    if (impl_->highlighted == index) {
        if (moveFocus) {
            applyRovingFocus(focusVisible);
            focusActiveItem();
        } else {
            applyActiveHighlight();
        }
        invalidatePaint();
        return;
    }
    impl_->highlighted = index;
    if (moveFocus) {
        applyRovingFocus(focusVisible);
    } else {
        applyActiveHighlight();
    }
    ensureVisible(index);
    if (moveFocus) {
        focusActiveItem();
    }
    invalidatePaint();
}

float Menu::itemExtent(std::size_t index) const {
    if (index >= impl_->items.size() || impl_->items[index] == nullptr ||
        !impl_->items[index]->participatesInLayout()) {
        return 0.0f;
    }
    const MenuItem& item = *impl_->items[index];
    const Thickness margin = item.margin();
    return margin.top + item.desiredSize().height + margin.bottom;
}

float Menu::totalItemHeight() const {
    float height = 0.0f;
    for (std::size_t index = 0; index < impl_->items.size(); ++index) {
        height += itemExtent(index);
    }
    return height;
}

Rect Menu::itemRectInMenu(std::size_t index) const {
    if (index >= impl_->items.size() || impl_->items[index] == nullptr) {
        return {};
    }
    const Rect card = visualInset().deflate(localBounds());
    const Thickness padding = visual_->contentPadding();
    float y = card.y + padding.top - impl_->scrollOffset;
    for (std::size_t cursor = 0; cursor < index; ++cursor) {
        y += itemExtent(cursor);
    }
    const MenuItem& item = *impl_->items[index];
    const bool fullWidth =
        item.kind() == MenuItemKind::Separator || item.kind() == MenuItemKind::Gap;
    const float x = fullWidth ? card.x : card.x + padding.left;
    const float width =
        fullWidth ? card.width : (std::max)(card.width - padding.left - padding.right, 0.0f);
    return Rect{x, y, width, itemExtent(index)};
}

void Menu::ensureVisible(std::size_t index) {
    if (index == kNoEntry || index >= impl_->items.size() || impl_->items[index] == nullptr) {
        return;
    }
    const Rect card = visualInset().deflate(localBounds());
    if (!(card.height > 0.0f)) {
        return;
    }
    const Rect row = itemRectInMenu(index);
    if (!(row.height > 0.0f)) {
        return;
    }
    const Thickness padding = visual_->contentPadding();
    const float contentHeight = padding.top + padding.bottom + totalItemHeight();
    float offset = impl_->scrollOffset;
    if (index == 0) {
        // 第一行：滚回顶端，把容器上方的内边距也一起露出来。
        offset = 0.0f;
    } else if (index + 1 >= impl_->items.size()) {
        // 最后一行：滚到底，同样留出下方的内边距。
        offset = (std::max)(contentHeight - card.height, 0.0f);
    } else if (row.y < card.y) {
        offset -= card.y - row.y;
    } else if (row.y + row.height > card.y + card.height) {
        offset += row.y + row.height - (card.y + card.height);
    }
    // 两头都不许滚过头：滚到顶时第一行贴住容器，滚到底时最后一行贴住容器。
    const float overflow = (std::max)(contentHeight - card.height, 0.0f);
    offset = (std::clamp)(offset, 0.0f, overflow);
    if (offset != impl_->scrollOffset) {
        impl_->scrollOffset = offset;
        if (impl_->viewport != nullptr) {
            impl_->viewport->setScrollOffset(offset);
        }
        invalidatePaint();
    }
}

bool Menu::jumpToPrefix() {
    if (impl_->typed.empty() || impl_->items.empty()) {
        return false;
    }
    const auto lower = [](char value) {
        return static_cast<char>(value >= 'A' && value <= 'Z' ? value - 'A' + 'a' : value);
    };
    const auto matches = [this, &lower](const MenuItem& item) {
        if (!item.isSelectable()) {
            return false;
        }
        const std::string& label = item.label();
        if (label.size() < impl_->typed.size()) {
            return false;
        }
        for (std::size_t index = 0; index < impl_->typed.size(); ++index) {
            if (lower(label[index]) != lower(impl_->typed[index])) {
                return false;
            }
        }
        return true;
    };
    // 从当前行的下一行找起、绕回开头：连续敲同一个字母就在同首字母的行之间跳。
    const std::size_t count = impl_->items.size();
    const std::size_t start =
        impl_->highlighted == kNoEntry ? 0 : (impl_->highlighted + 1) % count;
    for (std::size_t step = 0; step < count; ++step) {
        const std::size_t index = (start + step) % count;
        if (impl_->items[index] != nullptr && matches(*impl_->items[index])) {
            setHighlighted(index, true, true);
            return true;
        }
    }
    return false;
}

void Menu::handleTextInput(TextInputEventArgs& args) {
    if (args.handled || args.text.empty()) {
        return;
    }
    impl_->typed.append(args.text.data(), args.text.size());
    if (!jumpToPrefix()) {
        // 连着敲的字拼不出任何一行：把它当成新的开头，再不行就整个放弃。
        impl_->typed.assign(args.text.data(), args.text.size());
        if (!jumpToPrefix()) {
            impl_->typed.clear();
            return;
        }
    }
    args.handled = true;
}

void Menu::moveHighlight(int step) {
    const std::size_t count = impl_->items.size();
    if (count == 0) {
        return;
    }
    const int total = static_cast<int>(count);
    int cursor = impl_->highlighted == kNoEntry
                     ? (step > 0 ? -1 : total)
                     : static_cast<int>(impl_->highlighted);
    // 走到头就回绕：菜单不会因为按到底而“没反应”。
    for (int guard = 0; guard < total; ++guard) {
        cursor = (cursor + step + total) % total;
        if (selectableItem(impl_->items[static_cast<std::size_t>(cursor)])) {
            setHighlighted(static_cast<std::size_t>(cursor), true, true);
            return;
        }
    }
}

void Menu::highlightFirst() {
    for (std::size_t index = 0; index < impl_->items.size(); ++index) {
        if (selectableItem(impl_->items[index])) {
            setHighlighted(index, true, true);
            return;
        }
    }
}

void Menu::highlightLast() {
    for (std::size_t index = impl_->items.size(); index > 0; --index) {
        if (selectableItem(impl_->items[index - 1])) {
            setHighlighted(index - 1, true, true);
            return;
        }
    }
}

void Menu::activate(std::size_t index) {
    if (index >= impl_->items.size() || !selectableItem(impl_->items[index])) {
        return;
    }
    MenuItem* item = impl_->items[index].get();
    if (item->submenu() != nullptr) {
        // 有下一级的行不是“叶子”：激活它只会展开，菜单的选择落在叶子行上。
        expand(index);
        return;
    }
    // 行自己的动作先跑，再上报下标：命令可能改写菜单项（勾选态跟着状态走），所以
    // 调用之后不再碰 `item`——它可能已经随着 `items()` 被换掉了。
    item->performClick();
    if (impl_->activate) {
        impl_->activate(index);
    }
    closeChain();
}

void Menu::expand(std::size_t index) {
    if (index >= impl_->items.size() || !selectableItem(impl_->items[index])) {
        return;
    }
    MenuItem* item = impl_->items[index].get();
    if (item->submenu() == nullptr) {
        return;
    }
    Window* window = rootWindow();
    if (window == nullptr) {
        return;
    }
    const Rect row = itemRectInMenu(index);
    const Rect localAnchor = visual_->submenuAnchor(view(), row);
    const Rect box = boundsInRoot();
    window->showSubmenu(*this, item->submenu(),
                        Rect{box.x + localAnchor.x, box.y + localAnchor.y,
                             localAnchor.width, localAnchor.height});
    impl_->expandedRow = index;
    visual_->stateChanged(view());
    invalidatePaint();
}

void Menu::collapseSubmenu() {
    if (Window* window = rootWindow(); window != nullptr) {
        window->hideSubmenu();
    }
    impl_->expandedRow = kNoEntry;
    visual_->stateChanged(view());
    invalidatePaint();
}

void Menu::closeOverlay() {
    // 菜单住在浮层里（下拉菜单）时，选完就该连窗口一起消失；同一份菜单挂在普通窗口里
    // 当常驻菜单时不能这么做，所以先问窗口自己是不是浮层。
    Window* window = rootWindow();
    if (window != nullptr && window->isOverlay()) {
        window->hide();
    }
}

void Menu::closeChain() {
    // 选完一项要把整条链收起来：子菜单的上级菜单还留在屏幕上是菜单最常见的错误观感。
    // 顶层浮层一收，它的子菜单由窗口自己带着收（`Window::Impl::hide()`）。
    Window* top = rootWindow();
    if (top == nullptr || !top->isOverlay()) {
        return;
    }
    while (const Window* owner = top->options().owner) {
        if (!owner->isOverlay()) {
            break;
        }
        top = const_cast<Window*>(owner);
    }
    top->hide();
}

Size Menu::measure(Size availableSize) {
    updatePresentation();
    if (impl_->viewport != nullptr) {
        impl_->contentSize = detail::measureWidget(*impl_->viewport, Size{kUnbounded, kUnbounded});
    } else {
        impl_->contentSize = Size{};
    }
    return visual_->measure(view(), availableSize);
}

void Menu::arrange(Rect finalRect) {
    (void)finalRect;
    if (impl_->viewport == nullptr) {
        return;
    }
    const Rect card = visualInset().deflate(localBounds());
    impl_->viewport->configure(visual_->contentPadding(), impl_->scrollOffset);
    detail::arrangeWidget(*impl_->viewport, card);
}

void Menu::paint(PaintContext& context) { visual_->paint(context, view()); }

void Menu::onKeyEvent(KeyEventArgs& args) {
    if (args.action != KeyAction::Down || args.handled) {
        return;
    }
    if (args.phase != RoutingPhase::Target && args.phase != RoutingPhase::Bubble) {
        return;
    }
    switch (args.code) {
    case KeyCode::Down:
        moveHighlight(1);
        break;
    case KeyCode::Up:
        moveHighlight(-1);
        break;
    case KeyCode::Home:
        highlightFirst();
        break;
    case KeyCode::End:
        highlightLast();
        break;
    case KeyCode::Right:
        // 右方向键 = “进下一级”，与鼠标点在带箭头的行上等价。
        if (impl_->highlighted != kNoEntry) {
            setHighlighted(impl_->highlighted, true, true);
            expand(impl_->highlighted);
        }
        break;
    case KeyCode::Left: {
        // 左方向键回到上级菜单；已经在根菜单上就没有上一级，什么也不做。
        Window* window = rootWindow();
        const Window* parent = window != nullptr ? window->options().owner : nullptr;
        if (parent != nullptr && parent->isOverlay()) {
            collapseSubmenu();
            closeOverlay();
        }
        break;
    }
    case KeyCode::Enter:
    case KeyCode::Space:
        if (impl_->highlighted != kNoEntry) {
            setHighlighted(impl_->highlighted, true, true);
            activate(impl_->highlighted);
        }
        break;
    case KeyCode::Escape:
        if (impl_->dismiss) {
            impl_->dismiss();
        }
        closeOverlay();
        break;
    case KeyCode::Tab:
        // 菜单只有一个 Tab 停靠点（当前行）：Tab 不把焦点带出菜单。
        break;
    default:
        return;
    }
    // 菜单吃掉了这一下：父容器不该再拿它去滚动或移焦点。
    args.handled = true;
}

void Menu::onPointerEvent(PointerEventArgs& args) {
    if (args.handled || args.phase != RoutingPhase::Bubble) {
        return;
    }
    if (args.button != PointerButton::None && args.button != PointerButton::Left) {
        return;
    }
    switch (args.action) {
    case PointerAction::Enter:
    case PointerAction::Move: {
        auto* source = dynamic_cast<MenuItem*>(args.source);
        std::size_t index = kNoEntry;
        if (source != nullptr && source->isSelectable()) {
            index = indexOf(source);
        }
        const bool changed = impl_->highlighted != index;
        highlightFromPointer(index);
        const bool wantsSubmenu =
            index != kNoEntry && impl_->items[index] != nullptr &&
            impl_->items[index]->submenu() != nullptr && impl_->items[index]->isEnabled();
        if (wantsSubmenu) {
            Window* window = rootWindow();
            if (changed || impl_->expandedRow != index ||
                (window != nullptr && !window->isSubmenuOpen())) {
                expand(index);
            }
        } else if (changed && impl_->expandedRow != kNoEntry) {
            collapseSubmenu();
        }
        break;
    }
    case PointerAction::Down: {
        auto* source = dynamic_cast<MenuItem*>(args.source);
        if (source != nullptr && source->isSelectable()) {
            const std::size_t index = indexOf(source);
            if (index != kNoEntry) {
                highlightFromPointer(index);
                activate(index);
            }
        }
        break;
    }
    case PointerAction::Leave:
        // 指针离开菜单：留着最后一行高亮，跟系统菜单一样。
        break;
    default:
        return;
    }
    args.handled = true;
}

void Menu::onTextInput(TextInputEventArgs& args) { handleTextInput(args); }

void Menu::onFocusChanged(FocusEventArgs& args) {
    (void)args;
    // 焦点事件会沿路径通知祖先；只有菜单自己真正拿到焦点时才重开一轮。
    if (!isFocused()) {
        return;
    }
    // 每次打开都从头起步：上一轮的高亮与展开记号都不该带进新的一次。
    impl_->expandedRow = kNoEntry;
    impl_->highlighted = kNoEntry;
    impl_->typed.clear();
    visual_->stateChanged(view());
    invalidatePaint();
    std::size_t target = kNoEntry;
    if (impl_->initialHighlight < impl_->items.size() &&
        selectableItem(impl_->items[impl_->initialHighlight])) {
        target = impl_->initialHighlight;
    } else {
        for (std::size_t index = 0; index < impl_->items.size(); ++index) {
            if (selectableItem(impl_->items[index])) {
                target = index;
                break;
            }
        }
    }
    for (const Ref<MenuItem>& item : impl_->items) {
        if (item != nullptr) {
            item->setFocusVisible(false);
        }
    }
    if (target != kNoEntry) {
        setHighlighted(target, true, false);
    } else {
        applyRovingFocus(false);
    }
}

} // namespace jewel
