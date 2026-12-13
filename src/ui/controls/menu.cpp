#include <jewel/ui/controls/menu.hpp>

#include <jewel/ui/window.hpp>

#include <utility>

namespace jewel {

Menu::Menu() = default;

Menu::Menu(Dispatcher& dispatcher) : Control(dispatcher) {}

Menu& Menu::items(std::vector<MenuEntry> value) {
    items_ = std::move(value);
    // 行换了，旧下标可能已经指到别人身上：高亮与滚动都归零，等焦点或指针重新给。
    highlighted_ = kNoEntry;
    scrollOffset_ = 0.0f;
    typed_.clear();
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
        .scrollOffset = scrollOffset_,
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
    // 高亮只是画法变化，不影响尺寸；但高亮行可能在滚动外，要把它带进视野。
    ensureVisible(index);
    invalidatePaint();
}

void Menu::ensureVisible(std::size_t index) {
    if (index == kNoEntry || items_.empty()) {
        return;
    }
    const style::MenuView snapshot = view();
    const Rect card = visualInset().deflate(localBounds());
    const Rect row = visual_->entryBounds(snapshot, index);
    if (row.height <= 0.0f || card.height <= 0.0f) {
        return;
    }
    float offset = scrollOffset_;
    if (index == 0) {
        // 第一行：滚回顶端，把容器上方的内边距也一起露出来。
        offset = 0.0f;
    } else if (index + 1 >= items_.size()) {
        // 最后一行：滚到底，同样留出下方的内边距。
        offset = (std::max)(visual_->contentHeight(snapshot) - card.height, 0.0f);
    } else if (row.y < card.y) {
        offset -= card.y - row.y;
    } else if (row.y + row.height > card.y + card.height) {
        offset += row.y + row.height - (card.y + card.height);
    }
    // 两头都不许滚过头：滚到顶时第一行贴住容器，滚到底时最后一行贴住容器。
    const float overflow = (std::max)(visual_->contentHeight(snapshot) - card.height, 0.0f);
    offset = (std::clamp)(offset, 0.0f, overflow);
    if (offset != scrollOffset_) {
        scrollOffset_ = offset;
        invalidatePaint();
    }
}

bool Menu::jumpToPrefix() {
    if (typed_.empty() || items_.empty()) {
        return false;
    }
    const auto lower = [](char value) {
        return static_cast<char>(value >= 'A' && value <= 'Z' ? value - 'A' + 'a' : value);
    };
    const auto matches = [this, &lower](const MenuEntry& entry) {
        if (entry.separator || !entry.enabled || entry.label.size() < typed_.size()) {
            return false;
        }
        for (std::size_t index = 0; index < typed_.size(); ++index) {
            if (lower(entry.label[index]) != lower(typed_[index])) {
                return false;
            }
        }
        return true;
    };
    // 从高亮行的下一行找起、绕回开头：连续敲同一个字母就在同首字母的行之间跳。
    const std::size_t count = items_.size();
    const std::size_t start = highlighted_ == kNoEntry ? 0 : (highlighted_ + 1) % count;
    for (std::size_t step = 0; step < count; ++step) {
        const std::size_t index = (start + step) % count;
        if (matches(items_[index])) {
            setHighlighted(index);
            return true;
        }
    }
    return false;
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
    closeOverlay();
}

void Menu::closeOverlay() {
    // 菜单住在浮层里（下拉菜单）时，选完就该连窗口一起消失；同一份菜单挂在普通窗口里
    // 当常驻菜单时不能这么做，所以先问窗口自己是不是浮层。
    Window* window = rootWindow();
    if (window != nullptr && window->isOverlay()) {
        window->hide();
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
        closeOverlay();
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

void Menu::onTextInput(TextInputEventArgs& args) {
    if (args.handled || args.text.empty()) {
        return;
    }
    typed_.append(args.text.data(), args.text.size());
    if (!jumpToPrefix()) {
        // 连着敲的字拼不出任何一行：把它当成新的开头，再不行就整个放弃。
        typed_.assign(args.text.data(), args.text.size());
        if (!jumpToPrefix()) {
            typed_.clear();
            return;
        }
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
