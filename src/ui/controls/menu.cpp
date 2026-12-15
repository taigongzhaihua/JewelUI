#include <jewel/ui/controls/menu.hpp>

#include <jewel/ui/window.hpp>

#include <utility>

namespace jewel {
namespace {

// 能成为"当前行"的一行：能点，而且不是分隔线或分组标题。
bool selectable(const MenuEntry& entry) {
    return !entry.separator && !entry.heading && entry.enabled;
}

} // namespace

Menu::Menu() = default;

Menu::Menu(Dispatcher& dispatcher) : Control(dispatcher) {}

Menu& Menu::items(std::vector<MenuEntry> value) {
    items_ = std::move(value);
    // 行换了，旧下标可能已经指到别人身上：高亮、展开与滚动都归零，等焦点或指针重新给。
    highlighted_ = kNoEntry;
    initialHighlight_ = kNoEntry;
    expandedRow_ = kNoEntry;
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

Menu& Menu::initialHighlight(std::size_t index) {
    initialHighlight_ = index < items_.size() ? index : kNoEntry;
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
        if (!selectable(entry) || entry.label.size() < typed_.size()) {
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
        return index < items_.size() && selectable(items_[index]);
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
        if (selectable(items_[index])) {
            setHighlighted(index);
            return;
        }
    }
}

void Menu::highlightLast() {
    for (std::size_t index = items_.size(); index > 0; --index) {
        if (selectable(items_[index - 1])) {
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
    if (!selectable(entry)) {
        return;
    }
    if (entry.submenu != nullptr) {
        // 有下一级的行不是"叶子"：激活它只会展开，菜单的选择落在叶子行上。
        expand(index);
        return;
    }
    // 行自己的动作先跑，再上报下标：`onActivate` 因此可以只做与行无关的事情（记日志、
    // 统一收尾），按下标分派留在各行自己的声明里。命令可能改写菜单项（勾选态跟着状态
    // 走），所以先把命令取出来，之后不再碰 `entry`——它指向的 `items_` 可能已经换了。
    const Command action = entry.command;
    if (action) {
        action();
    }
    if (activate_) {
        activate_(index);
    }
    closeChain();
}

void Menu::expand(std::size_t index) {
    if (index >= items_.size()) {
        return;
    }
    const MenuEntry& entry = items_[index];
    if (!selectable(entry) || entry.submenu == nullptr) {
        return;
    }
    Window* window = rootWindow();
    if (window == nullptr) {
        return;
    }
    // 行的矩形是本控件的本地坐标（绘制用的就是它），窗口要的是客户区坐标：加上自己在
    // 窗口里的位置即可，父子链已经由 `boundsInRoot()` 加好了。锚点由设计包给：它才知道
    // 下一级该贴着卡片边还是贴着行。
    const Rect row = visual_->submenuAnchor(view(), index);
    const Rect box = boundsInRoot();
    window->showSubmenu(*this, entry.submenu,
                        Rect{box.x + row.x, box.y + row.y, row.width, row.height});
    expandedRow_ = index;
}

void Menu::collapseSubmenu() {
    if (Window* window = rootWindow(); window != nullptr) {
        window->hideSubmenu();
    }
    expandedRow_ = kNoEntry;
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
    // 选完一项要把**整条链**收起来：子菜单的上级菜单还留在屏幕上是菜单最常见的错误观感。
    // 顶层浮层一收，它的子菜单由窗口自己带着收（`Window::Impl::hide()`）。
    Window* top = rootWindow();
    if (top == nullptr || !top->isOverlay()) {
        return;
    }
    // 沿归属链走到最外层：那才是根菜单的窗口。
    while (const Window* owner = top->options().owner) {
        if (!owner->isOverlay()) {
            break;
        }
        top = const_cast<Window*>(owner);
    }
    top->hide();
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
    case KeyCode::Right:
        // 右方向键 = "进下一级"，与鼠标点在带箭头的行上等价。
        if (highlighted_ != kNoEntry) {
            expand(highlighted_);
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
    case PointerAction::Move: {
        const std::size_t index = visual_->entryAt(view(), args.position);
        const bool changed = index != highlighted_;
        setHighlighted(index);
        // 悬停到带箭头的行就展开、移到没有箭头的行就收起：与系统菜单同一个手感。只在
        // "高亮换了行"或"展开的行还没真正展开"时动手，否则每一次移动都会把子菜单重摆一遍。
        const bool wantsSubmenu =
            index != kNoEntry && items_[index].submenu != nullptr && items_[index].enabled;
        if (wantsSubmenu) {
            // 展开记号只能说明"上一次是我把它拉开的"：下一级被 `Esc` 关掉时这一级还在，
            // 记号却已经过期了，所以还要问窗口一句。
            Window* window = rootWindow();
            if (changed || expandedRow_ != index ||
                (window != nullptr && !window->isSubmenuOpen())) {
                expand(index);
            }
        } else if (changed && expandedRow_ != kNoEntry) {
            collapseSubmenu();
        }
        break;
    }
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
    // 每次打开都从头起步：焦点是窗口在浮层显示时交给内容根的，因此这里就是"菜单刚刚
    // 打开"——上一轮的高亮与展开记号都不该带进新的一次。
    expandedRow_ = kNoEntry;
    highlighted_ = kNoEntry;
    typed_.clear();
    // 指定过"打开时落在哪一行"（下拉框落在当前选中项上）且那一行可选就听它的；否则键盘
    // 一进来就该有一行是"当前行"，否则第一下方向键没有参照。
    if (initialHighlight_ < items_.size() && selectable(items_[initialHighlight_])) {
        setHighlighted(initialHighlight_);
        return;
    }
    highlightFirst();
}

} // namespace jewel
