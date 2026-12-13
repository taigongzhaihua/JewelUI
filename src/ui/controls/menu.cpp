#include <jewel/ui/controls/menu.hpp>

#include <utility>

namespace jewel {

Menu::Menu() = default;

Menu::Menu(Dispatcher& dispatcher) : Control(dispatcher) {}

Menu& Menu::items(std::vector<MenuEntry> value) {
    items_ = std::move(value);
    // 行换了，旧下标可能已经指到别人身上：高亮归零，等焦点或指针重新给。
    highlighted_ = kNoEntry;
    invalidateMeasure();
    invalidatePaint();
    return *this;
}

Menu& Menu::onActivate(ActivateHandler handler) {
    activate_ = std::move(handler);
    return *this;
}

Menu& Menu::onDismiss(DismissHandler handler) {
    dismiss_ = std::move(handler);
    return *this;
}

Thickness Menu::visualInset() const { return Thickness::all(visual_->shadowBleed()); }

style::MenuView Menu::view() const {
    return style::MenuView{
        .theme = theme(),
        .bounds = localBounds(),
        .entries = items_,
        .highlighted = highlighted_,
        .dpiScale = dpiScale(),
    };
}

Size Menu::measure(Size availableSize) { return visual_->measure(view(), availableSize); }

void Menu::paint(PaintContext& context) { visual_->paint(context, view()); }

void Menu::setHighlighted(std::size_t index) {
    if (highlighted_ == index) {
        return;
    }
    highlighted_ = index;
    // 高亮只是画法变化，不影响尺寸。
    invalidatePaint();
}

void Menu::moveHighlight(int step) {
    if (items_.empty()) {
        return;
    }
    const auto usable = [this](std::size_t index) {
        return index < items_.size() && !items_[index].separator && items_[index].enabled;
    };
    const int count = static_cast<int>(items_.size());
    int cursor = highlighted_ == kNoEntry ? (step > 0 ? -1 : count) : static_cast<int>(highlighted_);
    // 走到头就回绕：菜单不会因为按到底而"没反应"。
    for (int guard = 0; guard < count; ++guard) {
        cursor = (cursor + step + count) % count;
        if (usable(static_cast<std::size_t>(cursor))) {
            setHighlighted(static_cast<std::size_t>(cursor));
            return;
        }
    }
}

void Menu::highlightFirst() {
    for (std::size_t index = 0; index < items_.size(); ++index) {
        if (!items_[index].separator && items_[index].enabled) {
            setHighlighted(index);
            return;
        }
    }
}

void Menu::highlightLast() {
    for (std::size_t index = items_.size(); index > 0; --index) {
        const MenuEntry& entry = items_[index - 1];
        if (!entry.separator && entry.enabled) {
            setHighlighted(index - 1);
            return;
        }
    }
}

void Menu::activate(std::size_t index) {
    if (index >= items_.size()) {
        return;
    }
    const MenuEntry& entry = items_[index];
    if (entry.separator || !entry.enabled) {
        return;
    }
    if (activate_) {
        activate_(index);
    }
}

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
    case KeyCode::Enter:
    case KeyCode::Space:
        if (highlighted_ != kNoEntry) {
            activate(highlighted_);
        }
        break;
    case KeyCode::Escape:
        if (dismiss_) {
            dismiss_();
        }
        break;
    default:
        return;
    }
    // 菜单吃掉了这一下：父容器不该再拿它去滚动或移焦点。
    args.handled = true;
}

void Menu::onPointerEvent(PointerEventArgs& args) {
    if (args.handled || (args.button != PointerButton::None && args.button != PointerButton::Left)) {
        return;
    }
    switch (args.action) {
    case PointerAction::Move:
        setHighlighted(visual_->entryAt(view(), args.position));
        break;
    case PointerAction::Down:
        if (const std::size_t index = visual_->entryAt(view(), args.position);
            index != kNoEntry) {
            setHighlighted(index);
            activate(index);
        }
        break;
    case PointerAction::Leave:
        // 指针离开菜单：留着最后一行高亮，跟系统菜单一样。
        break;
    default:
        return;
    }
    args.handled = true;
}

void Menu::onFocusChanged(FocusEventArgs& args) {
    if (!args.focused) {
        return;
    }
    // 键盘一进来就该有一行是"当前行"，否则第一下方向键没有参照。
    if (highlighted_ == kNoEntry) {
        highlightFirst();
    }
}

} // namespace jewel
