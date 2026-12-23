#include <jewel/ui/controls/menu_item.hpp>

#include <jewel/ui/controls/menu.hpp>

#include <utility>

#include "ui/element_payloads.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {

MenuItem::MenuItem() noexcept {
    focusable(false);
    focusOnPress(false);
}

MenuItem::MenuItem(Dispatcher& dispatcher) : Control(dispatcher) {
    focusable(false);
    focusOnPress(false);
}

MenuItem::MenuItem(std::string label) : label_(std::move(label)) {
    focusable(false);
    focusOnPress(false);
}

MenuItem::~MenuItem() = default;

MenuItem& MenuItem::label(std::string value) {
    setProperty(LabelProperty, std::move(value));
    return *this;
}

MenuItem& MenuItem::shortcut(std::string value) {
    setProperty(ShortcutProperty, std::move(value));
    return *this;
}

MenuItem& MenuItem::supportingText(std::string value) {
    setProperty(SupportingTextProperty, std::move(value));
    return *this;
}

MenuItem& MenuItem::badge(std::string value) {
    setProperty(BadgeProperty, std::move(value));
    return *this;
}

MenuItem& MenuItem::trailingIcon(SvgDocument value) {
    setProperty(TrailingIconProperty, std::move(value));
    return *this;
}

MenuItem& MenuItem::mark(MenuMark value) {
    setProperty(MarkProperty, value);
    return *this;
}

MenuItem& MenuItem::selected(bool value) {
    setProperty(SelectedProperty, value);
    return *this;
}

void MenuItem::writeSelected(bool value) {
    if (selected_ == value) {
        return;
    }
    selected_ = value;
    invalidatePaint();
}

MenuItem& MenuItem::icon(SvgDocument value) {
    setProperty(IconProperty, std::move(value));
    return *this;
}

MenuItem& MenuItem::kind(MenuItemKind value) {
    setProperty(KindProperty, value);
    return *this;
}

MenuItem& MenuItem::submenu(Ref<Widget> value) {
    setProperty(SubmenuProperty, std::move(value));
    return *this;
}

MenuItem& MenuItem::command(Command value) {
    command_ = std::move(value);
    return *this;
}

bool MenuItem::isSelectable() const noexcept {
    return kind_ == MenuItemKind::Item && isEnabled();
}

void MenuItem::performClick() {
    if (!isSelectable() || submenu_ != nullptr) {
        return;
    }
    const Command action = command_;
    if (action) {
        action();
    }
}

void MenuItem::writeKind(MenuItemKind value) {
    if (kind_ == value) {
        return;
    }
    kind_ = value;
    if (kind_ != MenuItemKind::Item) {
        active_ = false;
        focusVisible_ = false;
        focusable(false);
    }
    hitTestVisible(kind_ == MenuItemKind::Item);
    detail::invalidateMeasureAndPaint(*this);
}

void MenuItem::setMenuPresentation(bool icons, bool marks, bool submenus, bool trailingIcons) {
    if (iconsPresent_ == icons && marksPresent_ == marks && submenusPresent_ == submenus &&
        trailingIconsPresent_ == trailingIcons) {
        return;
    }
    iconsPresent_ = icons;
    marksPresent_ = marks;
    submenusPresent_ = submenus;
    trailingIconsPresent_ = trailingIcons;
    detail::invalidateMeasureAndPaint(*this);
}

void MenuItem::setMenuEdges(bool first, bool last) {
    if (firstInMenu_ == first && lastInMenu_ == last) {
        return;
    }
    firstInMenu_ = first;
    lastInMenu_ = last;
    invalidatePaint();
}

void MenuItem::setActive(bool value) {
    if (active_ == value) {
        return;
    }
    active_ = value;
    invalidatePaint();
}

void MenuItem::setFocusVisible(bool value) {
    if (focusVisible_ == value) {
        return;
    }
    focusVisible_ = value;
    invalidatePaint();
}

style::MenuItemView MenuItem::view() const {
    return style::MenuItemView{
        .theme = theme(),
        .bounds = localBounds(),
        .kind = kind_,
        .label = label_,
        .shortcut = shortcut_,
        .supportingText = supportingText_,
        .badge = badge_,
        .trailingIcon = trailingIcon_,
        .enabled = isEnabled(),
        .selected = selected_,
        .mark = mark_,
        .icon = icon_,
        .submenu = submenu_ != nullptr,
        .active = active_,
        .focused = isFocused(),
        .focusVisible = focusVisible_,
        .firstInMenu = firstInMenu_,
        .lastInMenu = lastInMenu_,
        .iconsPresent = iconsPresent_,
        .marksPresent = marksPresent_,
        .submenusPresent = submenusPresent_,
        .trailingIconsPresent = trailingIconsPresent_,
        .dpiScale = dpiScale(),
    };
}

Size MenuItem::measure(Size availableSize) {
    return visual_->measure(view(), contentConstraint(availableSize));
}

void MenuItem::paint(PaintContext& context) { visual_->paint(context, view()); }

void MenuItem::onTextInput(TextInputEventArgs& args) {
    for (Widget* node = parent(); node != nullptr; node = node->parent()) {
        if (auto* menu = dynamic_cast<Menu*>(node); menu != nullptr) {
            menu->handleTextInput(args);
            return;
        }
    }
}

void MenuItem::onEnabledChanged(bool enabled) {
    Control::onEnabledChanged(enabled);
    if (!enabled) {
        active_ = false;
    }
    // 可用性会改变整列的槽与菜单的 roving focus，让父菜单重新测量。
    detail::invalidateMeasureAndPaint(*this);
}

void MenuItem::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    detail::snapshotProperties(*this, properties, LabelProperty, ShortcutProperty, SupportingTextProperty,
                               BadgeProperty);
    addProperty(properties, TrailingIconProperty, trailingIcon_);
    addProperty(properties, MarkProperty, mark_);
    addProperty(properties, SelectedProperty, selected_);
    addProperty(properties, IconProperty, icon_);
    addProperty(properties, KindProperty, kind_);
    addProperty(properties, SubmenuProperty, submenu_);
}

std::shared_ptr<const detail::ElementPayload> MenuItem::snapshotPayload() const {
    auto payload = std::make_shared<detail::MenuItemPayload>();
    payload->command = command_;
    return payload;
}

void MenuItem::applyElement(const detail::ElementPayload& payload) {
    if (const auto* item = dynamic_cast<const detail::MenuItemPayload*>(&payload)) {
        command_ = item->command;
    }
}

void MenuItem::applyCommand(const Command& command) { command_ = command; }

} // namespace jewel
