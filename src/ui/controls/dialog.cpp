#include <jewel/ui/controls/dialog.hpp>

#include <jewel/ui/window.hpp>

#include <algorithm>
#include <utility>

#include "ui/element_payloads.hpp"

namespace jewel {

// 对话框是模态的输入接收者：它铺满窗口，指针按下落在它身上时焦点应该留在/回到它，
// 而不是被路由器的"点空白清焦点"收走（弹窗里的文本输入借此保住键盘焦点）。
Dialog::Dialog() {
    focusable(true);
    focusOnPress(true);
}

Dialog::Dialog(Dispatcher& dispatcher) : Control(dispatcher) {
    focusable(true);
    focusOnPress(true);
}

style::DialogView Dialog::view() const {
    return style::DialogView{
        .theme = theme(),
        .title = title_,
        .message = message_,
        .actions = actions_,
        .bounds = localBounds(),
        .hovered = hovered_,
        .pressed = pressed_,
        .active = active_,
        .focused = isFocused(),
        .dpiScale = dpiScale(),
    };
}

Dialog& Dialog::title(std::string value) {
    setProperty(TitleKey, std::move(value));
    return *this;
}

void Dialog::writeTitle(std::string value) {
    if (title_ == value) {
        return;
    }
    title_ = std::move(value);
    // 标题参与卡片的宽高；尺寸不变时（窗口够小、卡片被夹住）也得重录字形。
    invalidateMeasure();
    invalidatePaint();
}

Dialog& Dialog::message(std::string value) {
    setProperty(MessageKey, std::move(value));
    return *this;
}

void Dialog::writeMessage(std::string value) {
    if (message_ == value) {
        return;
    }
    message_ = std::move(value);
    invalidateMeasure();
    invalidatePaint();
}

Dialog& Dialog::actions(std::vector<DialogAction> value) {
    setProperty(ActionsKey, std::move(value));
    return *this;
}

void Dialog::writeActions(std::vector<DialogAction> value) {
    if (actions_ == value) {
        return;
    }
    actions_ = std::move(value);
    // 旧下标可能已经指到不存在的动作上：越界的下标一律回到"没有"。
    if (hovered_ >= actions_.size()) {
        hovered_ = kNoAction;
    }
    if (pressed_ >= actions_.size()) {
        pressed_ = kNoAction;
    }
    if (active_ >= actions_.size()) {
        active_ = kNoAction;
    }
    invalidateMeasure();
    invalidatePaint();
}

Dialog& Dialog::dismissOnScrim(bool value) {
    dismissOnScrim_ = value;
    return *this;
}

Dialog& Dialog::dismissOnEscape(bool value) {
    dismissOnEscape_ = value;
    return *this;
}

Dialog& Dialog::onClosed(ClosedHandler handler) {
    closedHandler_ = std::move(handler);
    return *this;
}

void Dialog::close(DialogResult result) {
    if (closed_) {
        return;
    }
    // 挂在窗口的对话框层里：由窗口统一摘除、恢复焦点并完成（它摘掉之后会回来走本地结束）。
    if (Window* window = rootWindow(); window != nullptr && window->currentDialog() == this) {
        window->closeDialog(result);
        return;
    }
    complete(result);
}

void Dialog::complete(DialogResult result) {
    if (closed_) {
        return;
    }
    closed_ = true;
    result_ = result;
    invalidatePaint();
    if (closedHandler_) {
        // 回调可能销毁这个控件，之后不再碰成员：先拷一份再调。
        const ClosedHandler handler = closedHandler_;
        handler(result);
    }
}

std::size_t Dialog::actionAt(Point point) const {
    return visual_->actionAt(view(), point);
}

bool Dialog::onScrim(Point point) const {
    return !visual_->cardBounds(view()).contains(point);
}

void Dialog::syncVisual() { visual_->stateChanged(view()); }

void Dialog::setHovered(std::size_t index) {
    if (hovered_ == index) {
        return;
    }
    hovered_ = index;
    // 悬停可能从一个动作挪到另一个动作：蒙版跟着换位置，必须重录显示列表。
    invalidatePaint();
    syncVisual();
}

void Dialog::activate(std::size_t index) {
    if (index >= actions_.size() || !actions_[index].enabled) {
        return;
    }
    // 结束之后可能回调并销毁这个控件，之后不再碰任何成员。
    close(actions_[index].result);
}

void Dialog::moveActive(int step) {
    const std::size_t count = actions_.size();
    if (count == 0) {
        return;
    }
    // 没有高亮时从起点外面一格开始：向后从最后一个走起、向前从第一个走起。
    std::size_t cursor = active_;
    if (cursor == kNoAction) {
        cursor = step > 0 ? count - 1 : 0;
    }
    for (std::size_t i = 0; i < count; ++i) {
        cursor = step > 0 ? (cursor + 1) % count : (cursor + count - 1) % count;
        if (!actions_[cursor].enabled) {
            continue;
        }
        if (active_ != cursor) {
            active_ = cursor;
            invalidatePaint();
            syncVisual();
        }
        return;
    }
}

Size Dialog::measure(Size availableSize) {
    return visual_->measure(view(), contentConstraint(availableSize));
}

void Dialog::paint(PaintContext& context) { visual_->paint(context, view()); }

void Dialog::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
    if (args.action == PointerAction::Enter || args.action == PointerAction::Move) {
        // 按住之后指针换了位置：悬停高亮不跟着跑，抬起时按"还在不在按下的动作上"结算。
        if (pressed_ == kNoAction && !pressedScrim_) {
            setHovered(actionAt(args.position));
        }
        return;
    }
    if (args.action == PointerAction::Leave) {
        setHovered(kNoAction);
        return;
    }
    if (args.action == PointerAction::Cancel) {
        // 按下被取消了（捕获被收走、窗口失活）：抬起不会再来，按下态收回去也不算点击。
        const bool hadPress = pressed_ != kNoAction;
        pressed_ = kNoAction;
        pressedScrim_ = false;
        if (hadPress) {
            visual_->released(view());
            syncVisual();
        }
        args.handled = true;
        return;
    }
    if (args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        args.handled = true;
        const std::size_t index = actionAt(args.position);
        if (index != kNoAction) {
            if (!actions_[index].enabled) {
                // 禁用的动作：按下没有任何反馈，抬起也不算点击。
                return;
            }
            pressed_ = index;
            setHovered(index);
            invalidatePaint();
            visual_->pressed(view(), args.position);
            syncVisual();
            return;
        }
        if (onScrim(args.position)) {
            pressedScrim_ = true;
        }
        return;
    }
    if (args.action == PointerAction::Up) {
        args.handled = true;
        const std::size_t pressedIndex = pressed_;
        const bool scrim = pressedScrim_;
        pressed_ = kNoAction;
        pressedScrim_ = false;
        if (pressedIndex != kNoAction) {
            visual_->released(view());
            // 抬起仍落在按下的那个动作上才算一次点击（与按钮一致）。
            if (actionAt(args.position) == pressedIndex) {
                activate(pressedIndex);
                return;
            }
            setHovered(actionAt(args.position));
            syncVisual();
            return;
        }
        if (scrim && dismissOnScrim_ && onScrim(args.position)) {
            close(DialogResult::Cancel);
            return;
        }
    }
}

void Dialog::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    switch (args.code) {
    case KeyCode::Escape:
        // 模态对话框吞掉 Esc：关不关由 `dismissOnEscape` 说了算，但不能漏到下面的控件。
        args.handled = true;
        if (dismissOnEscape_) {
            close(DialogResult::Cancel);
        }
        return;
    case KeyCode::Tab:
        // 焦点被对话框扣住：Tab 只在动作按钮之间循环，不会沿焦点链跑到下面的内容上。
        args.handled = true;
        moveActive(hasModifier(args.modifiers, Modifier::Shift) ? -1 : 1);
        return;
    case KeyCode::Enter:
    case KeyCode::Space:
        if (active_ < actions_.size() && actions_[active_].enabled) {
            args.handled = true;
            activate(active_);
        }
        return;
    default:
        return;
    }
}

void Dialog::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    if (isFocused()) {
        // 刚拿到焦点（窗口把焦点交给对话框）：键盘高亮从头开始，第一次 Tab 落在第一个
        // 可用动作上。
        active_ = kNoAction;
    }
    invalidatePaint();
    syncVisual();
}

void Dialog::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, TitleKey, title_);
    addProperty(properties, MessageKey, message_);
    addProperty(properties, ActionsKey, actions_);
}

void Dialog::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    // 声明式命令就是"对话框结束了"：参数只有结果，命令不关心它。
    onClosed([command](DialogResult) { command(); });
}

std::shared_ptr<const detail::ElementPayload> Dialog::snapshotPayload() const {
    // 回调是行为不是值：`std::function` 没有相等语义，因此随载荷走，不上属性表。
    auto payload = std::make_shared<detail::DialogPayload>();
    payload->onClosed = closedHandler_;
    return payload;
}

void Dialog::applyElement(const detail::ElementPayload& payload) {
    if (const auto* dialog = dynamic_cast<const detail::DialogPayload*>(&payload)) {
        onClosed(dialog->onClosed);
    }
}

} // namespace jewel
