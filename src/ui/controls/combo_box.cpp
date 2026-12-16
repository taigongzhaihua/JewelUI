#include <jewel/ui/controls/combo_box.hpp>

#include <algorithm>
#include <utility>

#include "ui/element_payloads.hpp"

namespace jewel {

namespace {

const char* nameOf(ComboBox::CommonState state) noexcept {
    switch (state) {
    case ComboBox::CommonState::Normal:
        return "Normal";
    case ComboBox::CommonState::PointerOver:
        return "PointerOver";
    case ComboBox::CommonState::Pressed:
        return "Pressed";
    }
    return "Normal";
}

const char* nameOf(ComboBox::FocusState state) noexcept {
    return state == ComboBox::FocusState::Focused ? "Focused" : "Unfocused";
}

} // namespace

// 与文本框同属输入型控件：指针按下就拿到焦点，选完一项之后键盘还在它身上（上下键换项、
// 回车再展开都用得着）。其余控件把焦点留给键盘与程序化请求（设计 05 §9.2）。
ComboBox::ComboBox() noexcept { focusOnPress(true); }

ComboBox::ComboBox(std::vector<std::string> items) : items_(std::move(items)) { focusOnPress(true); }

ComboBox::ComboBox(Dispatcher& dispatcher) : Control(dispatcher) { focusOnPress(true); }

VisualStateManager ComboBox::buildStates() {
    // 两组互不干扰：悬停/按下与焦点可以同时成立。状态名保留下来供模板分支与诊断，
    // "这个状态该长什么样"则交给外观实现。
    return VisualStateManager::builder("ComboBox")
        .group(StateGroupDecl<CommonState>("CommonStates", CommonState::Normal)
                   .names([](CommonState state) { return std::string(nameOf(state)); }))
        .group(StateGroupDecl<FocusState>("FocusStates", FocusState::Unfocused)
                   .names([](FocusState state) { return std::string(nameOf(state)); }))
        .onChange([this] {
            invalidatePaint();
            // 状态变了才通知实现：它自己按快照差异决定起哪些过渡。
            visual_->stateChanged(view());
        })
        .build();
}

style::ComboBoxView ComboBox::view() const {
    const bool hasSelection =
        selectedIndex_ >= 0 && selectedIndex_ < static_cast<int>(items_.size());
    const std::string_view text =
        hasSelection ? std::string_view(items_[static_cast<std::size_t>(selectedIndex_)])
                     : std::string_view(placeholder_);
    const CommonState state = states_.currentState<CommonState>();
    return style::ComboBoxView{
        .theme = theme(),
        .text = text,
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .variant = variant_,
        .enabled = isEnabled(),
        .hovered = state != CommonState::Normal,
        .pressed = state == CommonState::Pressed,
        .focused = isFocused(),
        .placeholder = !hasSelection,
        .open = open_,
    };
}

ComboBox& ComboBox::items(std::vector<std::string> value) {
    setProperty(ItemsKey, std::move(value));
    return *this;
}

void ComboBox::writeItems(std::vector<std::string> value) {
    if (items_ == value) {
        return;
    }
    items_ = std::move(value);
    // 选项变了，选中下标必须继续指向存在的项：没有选项是 -1，否则只把越过上限的夹回来
    // （"没有选中"是一个合法状态，显示占位文本）。这是程序化写入的一部分，因此不回调。
    const int count = static_cast<int>(items_.size());
    selectedIndex_ = count == 0 ? -1 : (std::min)(selectedIndex_, count - 1);
    invalidateMeasure();
    // 显示文字变了，录制的显示列表跟着失效：尺寸不变时只有重绘通道能让画面对上。
    invalidatePaint();
}

ComboBox& ComboBox::selectedIndex(int index) {
    setProperty(SelectedIndexKey, index);
    return *this;
}

void ComboBox::writeSelectedIndex(int index) {
    const int count = static_cast<int>(items_.size());
    const int next = count == 0 ? -1 : std::clamp(index, -1, count - 1);
    if (next == selectedIndex_) {
        return;
    }
    selectedIndex_ = next;
    // 显示文字换了一项：期望宽度可能跟着变（重新测量），字形也一定变了（重新录显示列表，
    // 字段宽度被拉满时尺寸不变，光靠测量通道画面会停在旧文字上）。
    invalidateMeasure();
    invalidatePaint();
}

std::string ComboBox::selectedText() const {
    if (selectedIndex_ >= 0 && selectedIndex_ < static_cast<int>(items_.size())) {
        return items_[static_cast<std::size_t>(selectedIndex_)];
    }
    return placeholder_;
}

ComboBox& ComboBox::placeholder(std::string value) {
    setProperty(PlaceholderKey, std::move(value));
    return *this;
}

void ComboBox::writePlaceholder(std::string value) {
    if (placeholder_ == value) {
        return;
    }
    placeholder_ = std::move(value);
    // 没有选中项时显示的是占位文本，它参与期望宽度，也是要重录的字形。
    invalidateMeasure();
    invalidatePaint();
}

ComboBox& ComboBox::variant(std::string value) {
    setProperty(VariantKey, std::move(value));
    return *this;
}

void ComboBox::writeVariant(std::string value) {
    if (variant_ == value) {
        return;
    }
    variant_ = std::move(value);
    // 样式名只改绘制（填充式与描边式同为 40 DIP 高），不改尺寸。
    invalidatePaint();
}

ComboBox& ComboBox::onSelectionChanged(SelectionHandler handler) {
    selection_ = std::move(handler);
    return *this;
}

void ComboBox::selectFromUser(int index) {
    if (index < 0 || index >= static_cast<int>(items_.size())) {
        return;
    }
    if (index == selectedIndex_) {
        // 已经是这一项：再选一次什么也不发生。
        return;
    }
    // 经属性键写入：观察者（`TwoWay` 绑定）先拿到新下标，选中回调随后读到的是同一个值。
    setProperty(SelectedIndexKey, index);
    // 回调可能重建整棵树，之后不能再碰 `this`。
    if (selection_) {
        selection_(selectedIndex_);
    }
}

void ComboBox::selectStep(int step) {
    const int count = static_cast<int>(items_.size());
    if (count == 0) {
        return;
    }
    // 没有选中时：向下从第一项开始、向上从最后一项开始（与 WPF 组合框一致）。
    const int cursor = selectedIndex_ < 0 ? (step > 0 ? -1 : count) : selectedIndex_;
    selectFromUser((std::clamp)(cursor + step, 0, count - 1));
}

Size ComboBox::measure(Size availableSize) {
    return visual_->measure(view(), contentConstraint(availableSize));
}

void ComboBox::paint(PaintContext& context) { visual_->paint(context, view()); }

void ComboBox::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
    if (args.action == PointerAction::Enter) {
        states_.goToState(isPressed() ? CommonState::Pressed : CommonState::PointerOver);
        return;
    }
    if (args.action == PointerAction::Leave) {
        states_.goToState(CommonState::Normal);
        return;
    }
    if (args.action == PointerAction::Cancel) {
        // 按下被取消了（捕获被收走、Esc、窗口失活）：抬起不会再来，按下态收回去也不算点击。
        states_.goToState(isPointerOver() ? CommonState::PointerOver : CommonState::Normal);
        args.handled = true;
        return;
    }
    if (args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        args.handled = true;
        states_.goToState(CommonState::Pressed);
        return;
    }
    if (args.action == PointerAction::Up) {
        const bool inside = localBounds().contains(args.position);
        states_.goToState(inside ? CommonState::PointerOver : CommonState::Normal);
        if (inside) {
            // 与按钮同一条路：激活就是"展开或收起"，窗口在同一个宿主上再开一次是收起。
            onActivated();
        }
        args.handled = true;
    }
}

void ComboBox::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    switch (args.code) {
    case KeyCode::Enter:
    case KeyCode::Space:
    case KeyCode::F4:
        // 展开或收起，与点击同一条路（`F4` 是 Windows 组合框的老手势）。
        onActivated();
        args.handled = true;
        break;
    case KeyCode::Down:
        if (hasModifier(args.modifiers, Modifier::Alt)) {
            // `Alt+↓` 展开下拉，也是 Windows / WPF 的老手势。
            onActivated();
        } else {
            // 没展开时方向键直接换选中项，与 WPF / Win32 组合框一致。
            selectStep(1);
        }
        args.handled = true;
        break;
    case KeyCode::Up:
        selectStep(-1);
        args.handled = true;
        break;
    case KeyCode::Home:
        selectFromUser(0);
        args.handled = true;
        break;
    case KeyCode::End:
        selectFromUser(static_cast<int>(items_.size()) - 1);
        args.handled = true;
        break;
    default:
        break;
    }
}

void ComboBox::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    // 祖先也会收到这个事件，因此读自己的焦点标志而不是事件里的方向。
    states_.goToState(isFocused() ? FocusState::Focused : FocusState::Unfocused);
}

Ref<Widget> ComboBox::flyoutForOpening() {
    if (!isEnabled() || items_.empty()) {
        // 禁用的、没有选项的选择框：没有可展开的东西，激活不产生任何效果。
        return {};
    }
    return buildMenu();
}

void ComboBox::onFlyoutChanged(bool open) {
    if (open_ == open) {
        return;
    }
    open_ = open;
    invalidatePaint();
    // 展开态交给外观实现：MD3 的尾部箭头在这里翻上去。
    visual_->stateChanged(view());
}

Ref<Widget> ComboBox::buildMenu() {
    if (menu_ == nullptr) {
        // 第一次要展开时才建：选择框是廉价对象，没有菜单就不该为它分配一棵控件树。
        menu_ = isAttached() ? Ref<Menu>(new Menu(dispatcher())) : Ref<Menu>(new Menu());
    }
    std::vector<Ref<MenuItem>> entries;
    entries.reserve(items_.size());
    for (std::size_t index = 0; index < items_.size(); ++index) {
        Ref<MenuItem> item = isAttached() ? Ref<MenuItem>(new MenuItem(dispatcher()))
                                          : Ref<MenuItem>(new MenuItem());
        item->label(items_[index]);
        if (static_cast<int>(index) == selectedIndex_) {
            item->mark(MenuMark::Radio);
        }
        item->command(selectCommand(static_cast<int>(index)));
        entries.push_back(std::move(item));
    }
    menu_->items(std::move(entries));
    // 当前选中项就是"打开时的那一行"：一展开就停在它上面，与系统组合框一致。
    if (selectedIndex_ >= 0) {
        menu_->initialHighlight(static_cast<std::size_t>(selectedIndex_));
    }
    // 菜单至少与字段一样宽：卡片（不含阴影留白）的左右边缘与字段对齐。
    const Thickness inset = menu_->visualInset();
    menu_->minWidth(localBounds().width + inset.left + inset.right);
    return menu_;
}

Command ComboBox::selectCommand(int index) {
    const WeakRef<Widget> guard = weakSelf();
    return Command([guard, index] {
        // 菜单可能比选择框活得久（浮层持有菜单的引用）：控件已经不在时什么也不做。
        if (const Ref<Widget> alive = guard.lock(); alive != nullptr) {
            if (auto* combo = dynamic_cast<ComboBox*>(alive.get()); combo != nullptr) {
                combo->selectFromUser(index);
            }
        }
    });
}

void ComboBox::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    // 声明式命令就是"用户换了一项"：参数是新的下标，命令不关心它。
    onSelectionChanged([command](int) { command(); });
}

void ComboBox::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, ItemsKey, items_);
    addProperty(properties, SelectedIndexKey, selectedIndex_);
    addProperty(properties, PlaceholderKey, placeholder_);
    addProperty(properties, VariantKey, variant_);
}

std::shared_ptr<const detail::ElementPayload> ComboBox::snapshotPayload() const {
    // Handlers are behaviour, not data: a key cannot compare `std::function`, so the
    // callback travels in the payload while every observable value lives in a key.
    auto payload = std::make_shared<detail::ComboBoxPayload>();
    payload->onSelectionChanged = selection_;
    return payload;
}

void ComboBox::applyElement(const detail::ElementPayload& payload) {
    if (const auto* combo = dynamic_cast<const detail::ComboBoxPayload*>(&payload)) {
        onSelectionChanged(combo->onSelectionChanged);
    }
}

} // namespace jewel
