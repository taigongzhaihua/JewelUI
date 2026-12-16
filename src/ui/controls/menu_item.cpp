#include <jewel/ui/controls/menu_item.hpp>

#include <jewel/ui/controls/menu.hpp>

#include <utility>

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
    setProperty(LabelKey, std::move(value));
    return *this;
}

MenuItem& MenuItem::shortcut(std::string value) {
    setProperty(ShortcutKey, std::move(value));
    return *this;
}

MenuItem& MenuItem::supportingText(std::string value) {
    setProperty(SupportingTextKey, std::move(value));
    return *this;
}

MenuItem& MenuItem::badge(std::string value) {
    setProperty(BadgeKey, std::move(value));
    return *this;
}

MenuItem& MenuItem::trailingIcon(SvgDocument value) {
    setProperty(TrailingIconKey, std::move(value));
    return *this;
}

MenuItem& MenuItem::mark(MenuMark value) {
    setProperty(MarkKey, value);
    return *this;
}

MenuItem& MenuItem::icon(SvgDocument value) {
    setProperty(IconKey, std::move(value));
    return *this;
}

MenuItem& MenuItem::kind(MenuItemKind value) {
    setProperty(KindKey, value);
    return *this;
}

MenuItem& MenuItem::submenu(Ref<Widget> value) {
    setProperty(SubmenuKey, std::move(value));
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

void MenuItem::writeLabel(std::string value) {
    if (label_ == value) {
        return;
    }
    label_ = std::move(value);
    invalidateMeasure();
    invalidatePaint();
}

void MenuItem::writeShortcut(std::string value) {
    if (shortcut_ == value) {
        return;
    }
    shortcut_ = std::move(value);
    invalidateMeasure();
    invalidatePaint();
}

void MenuItem::writeSupportingText(std::string value) {
    if (supportingText_ == value) {
        return;
    }
    supportingText_ = std::move(value);
    invalidateMeasure();
    invalidatePaint();
}

void MenuItem::writeBadge(std::string value) {
    if (badge_ == value) {
        return;
    }
    badge_ = std::move(value);
    invalidateMeasure();
    invalidatePaint();
}

void MenuItem::writeTrailingIcon(SvgDocument value) {
    if (trailingIcon_ == value) {
        return;
    }
    trailingIcon_ = std::move(value);
    invalidateMeasure();
    invalidatePaint();
}

void MenuItem::writeMark(MenuMark value) {
    if (mark_ == value) {
        return;
    }
    mark_ = value;
    invalidateMeasure();
    invalidatePaint();
}

void MenuItem::writeIcon(SvgDocument value) {
    if (icon_ == value) {
        return;
    }
    icon_ = std::move(value);
    invalidateMeasure();
    invalidatePaint();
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
    invalidateMeasure();
    invalidatePaint();
}

void MenuItem::writeSubmenu(Ref<Widget> value) {
    if (submenu_ == value) {
        return;
    }
    submenu_ = std::move(value);
    invalidateMeasure();
    invalidatePaint();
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
    invalidateMeasure();
    invalidatePaint();
}

void MenuItem::setGroupPlacement(bool first, bool last) {
    if (firstInGroup_ == first && lastInGroup_ == last) {
        return;
    }
    firstInGroup_ = first;
    lastInGroup_ = last;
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
        .mark = mark_,
        .icon = icon_,
        .submenu = submenu_ != nullptr,
        .active = active_,
        .focused = isFocused(),
        .focusVisible = focusVisible_,
        .firstInGroup = firstInGroup_,
        .lastInGroup = lastInGroup_,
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
    invalidateMeasure();
    invalidatePaint();
}

void MenuItem::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, LabelKey, label_);
    addProperty(properties, ShortcutKey, shortcut_);
    addProperty(properties, SupportingTextKey, supportingText_);
    addProperty(properties, BadgeKey, badge_);
    addProperty(properties, TrailingIconKey, trailingIcon_);
    addProperty(properties, MarkKey, mark_);
    addProperty(properties, IconKey, icon_);
    addProperty(properties, KindKey, kind_);
    addProperty(properties, SubmenuKey, submenu_);
}

void MenuItem::applyCommand(const Command& command) { command_ = command; }

} // namespace jewel
