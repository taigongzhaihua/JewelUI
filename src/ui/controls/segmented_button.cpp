#include <jewel/ui/controls/segmented_button.hpp>

#include <algorithm>
#include <utility>

#include "ui/element_payloads.hpp"

namespace jewel {

SegmentedButton::SegmentedButton(std::vector<std::string> labels) : items_(std::move(labels)) {
    // 有段就有且只有一段选中：默认第一段，空列表没有选中可言。
    selectedIndex_ = items_.empty() ? -1 : 0;
}

SegmentedButton::SegmentedButton(Dispatcher& dispatcher) : Control(dispatcher) {}

style::SegmentedButtonView SegmentedButton::view() const {
    return style::SegmentedButtonView{
        .theme = theme(),
        .items = items_,
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .enabled = isEnabled(),
        .focused = isFocused(),
        .selectedIndex = selectedIndex_,
        .hoveredIndex = hoveredIndex_,
        .pressedIndex = pressedIndex_,
    };
}

SegmentedButton& SegmentedButton::items(std::vector<std::string> labels) {
    setProperty(ItemsProperty, std::move(labels));
    return *this;
}

void SegmentedButton::writeItems(std::vector<std::string> labels) {
    if (items_ == labels) {
        return;
    }
    items_ = std::move(labels);
    // 段数变了，"有段就恰好一段选中"必须继续成立：空列表是 -1，否则夹回合法范围。
    // 这是程序化写入的一部分，因此不回调。
    const int count = static_cast<int>(items_.size());
    const int before = selectedIndex_;
    selectedIndex_ = count == 0 ? -1 : std::clamp(selectedIndex_, 0, count - 1);
    // 段数与标签宽度都会改变期望尺寸。
    invalidateMeasure();
    if (selectedIndex_ != before && isAttached()) {
        visual_->stateChanged(view());
    }
}

SegmentedButton& SegmentedButton::selectedIndex(int index) {
    setProperty(IsSelectedIndexProperty, index);
    return *this;
}

void SegmentedButton::writeSelectedIndex(int index) {
    const int count = static_cast<int>(items_.size());
    const int next = count == 0 ? -1 : std::clamp(index, 0, count - 1);
    if (next == selectedIndex_) {
        return;
    }
    selectedIndex_ = next;
    // 对勾从一段挪到另一段，两段的宽度都跟着变，因此不是只重绘。
    invalidateMeasure();
    if (isAttached()) {
        visual_->stateChanged(view());
    }
}

SegmentedButton& SegmentedButton::onSelectionChanged(SelectionHandler handler) {
    selection_ = std::move(handler);
    return *this;
}

void SegmentedButton::selectFromUser(int index) {
    if (index < 0 || index >= static_cast<int>(items_.size())) {
        return;
    }
    if (index == selectedIndex_) {
        // 已经是这一段：用户再点一次什么也不发生，单选没有"取消选中"。
        return;
    }
    writeSelectedIndex(index);
    // 回调可能重建整棵树，之后不能再碰 `this`。
    if (selection_) {
        selection_(selectedIndex_);
    }
}

void SegmentedButton::setHoveredIndex(int index) {
    if (hoveredIndex_ == index) {
        return;
    }
    hoveredIndex_ = index;
    invalidatePaint();
    // 外观实现按快照差异决定起哪条过渡；重复通知必须幂等，这里每次变化只通知一次。
    visual_->stateChanged(view());
}

void SegmentedButton::setPressedIndex(int index) {
    if (pressedIndex_ == index) {
        return;
    }
    pressedIndex_ = index;
    invalidatePaint();
    visual_->stateChanged(view());
}

Size SegmentedButton::measure(Size availableSize) {
    // 段是包按标签画出来的，不是挂载的子控件：没有内容子元素可量，量的输入就是标签与
    // 选中下标（对勾占一段宽度）。控件自己的内边距仍然要先让出来。
    return visual_->measure(view(), contentConstraint(availableSize));
}

void SegmentedButton::paint(PaintContext& context) { visual_->paint(context, view()); }

void SegmentedButton::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
    // 悬停按段算：路由器只在控件之间发 Enter/Leave，同一控件里换段只有 Move 会告诉我们。
    if (args.action == PointerAction::Enter || args.action == PointerAction::Move) {
        setHoveredIndex(visual_->segmentAt(view(), args.position));
        return;
    }
    if (args.action == PointerAction::Leave) {
        setHoveredIndex(-1);
        return;
    }
    if (args.action == PointerAction::Cancel) {
        // 按下被取消了（捕获被收走、Esc、窗口失活）：抬起不会再来，按下段收回去也不算选中。
        setPressedIndex(-1);
        setHoveredIndex(-1);
        visual_->released(view());
        visual_->stateChanged(view());
        args.handled = true;
        return;
    }
    if (args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        args.handled = true;
        setHoveredIndex(visual_->segmentAt(view(), args.position));
        setPressedIndex(hoveredIndex_);
        // 水波纹从按点长出来，因此位置交给实现。
        visual_->pressed(view(), args.position);
        visual_->stateChanged(view());
        return;
    }
    if (args.action == PointerAction::Up) {
        // 松开事件来自捕获目标，本地坐标才决定松手时停在不在控件上。
        const int index = visual_->segmentAt(view(), args.position);
        setPressedIndex(-1);
        setHoveredIndex(index);
        visual_->released(view());
        visual_->stateChanged(view());
        if (index >= 0) {
            selectFromUser(index);
        }
        args.handled = true;
    }
}

void SegmentedButton::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    const int count = static_cast<int>(items_.size());
    if (count == 0) {
        return;
    }
    switch (args.code) {
    case KeyCode::Right:
        // 到头回绕，与单选按钮一致：方向键直接把选中挪走——本控件只有一个焦点停靠点，
        // 没有"焦点在段之间移动"这回事。
        selectFromUser((selectedIndex_ + 1) % count);
        args.handled = true;
        break;
    case KeyCode::Left:
        selectFromUser((selectedIndex_ + count - 1) % count);
        args.handled = true;
        break;
    case KeyCode::Home:
        selectFromUser(0);
        args.handled = true;
        break;
    case KeyCode::End:
        selectFromUser(count - 1);
        args.handled = true;
        break;
    case KeyCode::Space:
    case KeyCode::Enter:
        // 空格与回车确认"当前位置"；已经选中时不会回调，与单选按钮点已选中的一项一致。
        selectFromUser(selectedIndex_);
        args.handled = true;
        break;
    default:
        break;
    }
}

void SegmentedButton::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    // 祖先也会收到这个事件，因此读自己的焦点标志而不是事件里的方向。
    invalidatePaint();
    visual_->stateChanged(view());
}

void SegmentedButton::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    // 命令没有参数：用户换到哪一段都算"作用于它"，因此选中回调统一接到命令上。
    onSelectionChanged([command](int) { command(); });
}

void SegmentedButton::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, ItemsProperty, items_);
    addProperty(properties, IsSelectedIndexProperty, selectedIndex_);
}

std::shared_ptr<const detail::ElementPayload> SegmentedButton::snapshotPayload() const {
    // 回调是行为不是值：键没法比较 `std::function`，因此随载荷走。
    auto payload = std::make_shared<detail::SegmentedButtonPayload>();
    payload->onSelectionChanged = selection_;
    return payload;
}

void SegmentedButton::applyElement(const detail::ElementPayload& payload) {
    if (const auto* segmented = dynamic_cast<const detail::SegmentedButtonPayload*>(&payload)) {
        onSelectionChanged(segmented->onSelectionChanged);
    }
}

} // namespace jewel
