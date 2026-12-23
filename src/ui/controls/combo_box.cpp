#include <jewel/ui/controls/combo_box.hpp>

#include <algorithm>
#include <utility>

#include "ui/behaviors/activation.hpp"
#include "ui/element_payloads.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {

// 与文本框同属输入型控件：指针按下就拿到焦点，选完一项之后键盘还在它身上（上下键换项、
// 回车再展开都用得着）。其余控件把焦点留给键盘与程序化请求（设计 05 §9.2）。
ComboBox::ComboBox() noexcept { focusOnPress(true); }

ComboBox::ComboBox(std::vector<std::string> items) : items_(std::move(items)) { focusOnPress(true); }

ComboBox::ComboBox(Dispatcher& dispatcher) : Control(dispatcher) { focusOnPress(true); }

void ComboBox::setCommonState(CommonState value) {
    if (commonState_ != value) {
        commonState_ = value;
        invalidatePaint();
        visual_->stateChanged(view());
    }
}

style::ComboBoxView ComboBox::view() const {
    const bool hasSelection =
        selectedIndex_ >= 0 && selectedIndex_ < static_cast<int>(items_.size());
    const std::string_view text =
        hasSelection ? std::string_view(items_[static_cast<std::size_t>(selectedIndex_)])
                     : std::string_view(placeholder_);
    const CommonState state = commonState_;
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
    setProperty(ItemsProperty, std::move(value));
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
    setProperty(SelectedIndexProperty, index);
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
    detail::invalidateMeasureAndPaint(*this);
}

std::string ComboBox::selectedText() const {
    if (selectedIndex_ >= 0 && selectedIndex_ < static_cast<int>(items_.size())) {
        return items_[static_cast<std::size_t>(selectedIndex_)];
    }
    return placeholder_;
}

ComboBox& ComboBox::placeholder(std::string value) {
    setProperty(PlaceholderProperty, std::move(value));
    return *this;
}

void ComboBox::writePlaceholder(std::string value) {
    if (placeholder_ == value) {
        return;
    }
    placeholder_ = std::move(value);
    // 没有选中项时显示的是占位文本，它参与期望宽度，也是要重录的字形。
    detail::invalidateMeasureAndPaint(*this);
}

ComboBox& ComboBox::variant(std::string value) {
    setProperty(VariantProperty, std::move(value));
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
    setProperty(SelectedIndexProperty, index);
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
    detail::handlePress<&ComboBox::setCommonState>(*this, args, [this] { onActivated(); });
}

void ComboBox::onKeyEvent(KeyEventArgs& args) {
    if (!detail::targetKeyDown(*this, args)) {
        return;
    }
    if (detail::activationKey(args.code) || args.code == KeyCode::F4) {
        onActivated();
        args.handled = true;
        return;
    }
    switch (args.code) {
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
    if (detail::updateFocusState(*this, focusState_)) {
        visual_->stateChanged(view());
    }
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
        item->selected(static_cast<int>(index) == selectedIndex_);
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
    addProperty(properties, ItemsProperty, items_);
    detail::snapshotProperties(*this, properties, SelectedIndexProperty, PlaceholderProperty, VariantProperty);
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
