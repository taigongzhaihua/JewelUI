#include <jewel/ui/controls/snackbar.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/ui/control_paint.hpp>
#include <jewel/ui/window.hpp>

#include <algorithm>
#include <utility>

#include "ui/element_payloads.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {

namespace {

std::chrono::milliseconds nonNegative(std::chrono::milliseconds value) noexcept {
    return value < std::chrono::milliseconds::zero() ? std::chrono::milliseconds::zero() : value;
}

bool hasTarget(std::string_view action, bool closeIcon, std::size_t target) noexcept {
    if (target == style::SnackbarView::kAction) {
        return !action.empty();
    }
    if (target == style::SnackbarView::kClose) {
        return closeIcon;
    }
    return false;
}

} // namespace

Snackbar::Snackbar() { initialize(); }

Snackbar::Snackbar(std::string text) : text_(std::move(text)) { initialize(); }

Snackbar::Snackbar(Dispatcher& dispatcher) : Control(dispatcher) { initialize(); }

void Snackbar::initialize() {
    // 消息条自己管两个内部目标（动作与关闭）的键盘高亮，Tab 仍是普通的焦点导航。
    focusable(true);
    focusOnPress(true);
    reveal_.onChanged([this] {
        invalidatePaint();
        if (closing_ && !closed_ && reveal_.get() <= 0.001f) {
            finishClosing();
        }
    });
}

style::SnackbarView Snackbar::view() const {
    return style::SnackbarView{
        .theme = theme(),
        .text = text_,
        .action = action_,
        .closeIcon = closeIcon_,
        .bounds = localBounds(),
        .hovered = hovered_,
        .pressed = pressed_,
        .active = active_,
        .focused = isFocused(),
        .reveal = reveal_.get(),
        .dpiScale = dpiScale(),
    };
}

Snackbar& Snackbar::text(std::string value) {
    setProperty(TextKey, std::move(value));
    return *this;
}

Snackbar& Snackbar::action(std::string value) {
    setProperty(ActionKey, std::move(value));
    return *this;
}

Snackbar& Snackbar::closeIcon(bool value) {
    setProperty(CloseIconKey, value);
    return *this;
}

Snackbar& Snackbar::duration(std::chrono::milliseconds value) {
    setProperty(DurationKey, value);
    return *this;
}

Snackbar& Snackbar::dismissOnEscape(bool value) {
    dismissOnEscape_ = value;
    return *this;
}

Snackbar& Snackbar::onClosed(ClosedHandler handler) {
    closedHandler_ = std::move(handler);
    return *this;
}

void Snackbar::writeText(std::string value) {
    if (text_ == value) {
        return;
    }
    text_ = std::move(value);
    invalidateMeasure();
    invalidatePaint();
}

void Snackbar::writeAction(std::string value) {
    if (action_ == value) {
        return;
    }
    action_ = std::move(value);
    if (action_.empty()) {
        if (hovered_ == style::SnackbarView::kAction) {
            hovered_ = kNoAction;
        }
        if (pressed_ == style::SnackbarView::kAction) {
            pressed_ = kNoAction;
        }
        if (active_ == style::SnackbarView::kAction) {
            active_ = kNoAction;
        }
    }
    invalidateMeasure();
    invalidatePaint();
    syncVisual();
}

void Snackbar::writeCloseIcon(bool value) {
    if (closeIcon_ == value) {
        return;
    }
    closeIcon_ = value;
    if (!closeIcon_) {
        if (hovered_ == style::SnackbarView::kClose) {
            hovered_ = kNoAction;
        }
        if (pressed_ == style::SnackbarView::kClose) {
            pressed_ = kNoAction;
        }
        if (active_ == style::SnackbarView::kClose) {
            active_ = kNoAction;
        }
    }
    invalidateMeasure();
    invalidatePaint();
    syncVisual();
}

void Snackbar::writeDuration(std::chrono::milliseconds value) {
    duration_ = nonNegative(value);
}

void Snackbar::close(SnackbarResult result) {
    if (closed_ || closing_) {
        return;
    }
    // 挂在窗口的消息条层里：由窗口统一播放收起过渡、摘除并完成。
    if (Window* window = rootWindow(); window != nullptr && window->currentSnackbar() == this) {
        window->dismissSnackbar(result);
        return;
    }
    complete(result);
}

void Snackbar::complete(SnackbarResult result) {
    if (closed_) {
        return;
    }
    closed_ = true;
    closing_ = false;
    result_ = result;
    invalidatePaint();
    if (closedHandler_) {
        // 回调可能销毁这个控件，之后不再碰成员：先拷一份再调。
        const ClosedHandler handler = closedHandler_;
        handler(result);
    }
}

void Snackbar::beginShow(bool withAnimation) {
    closed_ = false;
    closing_ = false;
    result_ = SnackbarResult::None;
    pendingResult_ = SnackbarResult::None;
    hovered_ = kNoAction;
    pressed_ = kNoAction;
    active_ = kNoAction;
    if (isFocused()) {
        if (!action_.empty()) {
            active_ = style::SnackbarView::kAction;
        } else if (closeIcon_) {
            active_ = style::SnackbarView::kClose;
        }
    }
    const detail::AnimMotion motion =
        detail::motionOf(theme(), style::MotionToken::StandardDecelerate);
    if (!withAnimation || motion.duration <= anim::Duration::zero()) {
        reveal_.set(1.0f);
        syncVisual();
        invalidatePaint();
        return;
    }
    reveal_.set(0.0f);
    animate(anim::tween(reveal_, 1.0f, motion.duration, motion.easing));
    syncVisual();
    invalidatePaint();
}

void Snackbar::beginClose(SnackbarResult result) {
    if (closed_ || closing_) {
        return;
    }
    closing_ = true;
    pendingResult_ = result;
    const detail::AnimMotion motion =
        detail::motionOf(theme(), style::MotionToken::StandardAccelerate);
    if (motion.duration <= anim::Duration::zero()) {
        // 归零会触发 finishClosing()，之后不能再碰成员。
        reveal_.set(0.0f);
        return;
    }
    // 若控件没有时钟，animate() 会立刻落到终点并同步完成；同样不能再碰成员。
    animate(anim::tween(reveal_, 0.0f, motion.duration, motion.easing));
}

void Snackbar::finishClosing() {
    if (closed_) {
        return;
    }
    closing_ = false;
    closed_ = true;
    const SnackbarResult result = pendingResult_;
    result_ = result;
    const ClosedHandler handler = closedHandler_;
    // 摘除窗口时窗口会释放它持有的引用；先保住自己，回调前后才都能安全访问。
    const Ref<Widget> keepAlive = detail::acquireWidget(this);
    if (Window* window = rootWindow(); window != nullptr && window->currentSnackbar() == this) {
        window->detachSnackbarNow(this);
    }
    if (handler) {
        handler(result);
    }
}

std::size_t Snackbar::targetAt(Point point) const {
    return visual_->targetAt(view(), point);
}

void Snackbar::setHovered(std::size_t target) {
    if (hovered_ == target) {
        return;
    }
    hovered_ = target;
    // 悬停可能从一个目标挪到另一个：蒙版跟着换位置，必须重录显示列表。
    invalidatePaint();
    syncVisual();
}

void Snackbar::syncVisual() { visual_->stateChanged(view()); }

void Snackbar::activate(std::size_t target) {
    if (!hasTarget(action_, closeIcon_, target)) {
        return;
    }
    // 结束之后可能回调并销毁这个控件，之后不再碰任何成员。
    close(target == style::SnackbarView::kClose ? SnackbarResult::Dismissed
                                               : SnackbarResult::Action);
}

void Snackbar::moveActive(int step) {
    std::size_t targets[2]{};
    std::size_t count = 0;
    if (!action_.empty()) {
        targets[count++] = style::SnackbarView::kAction;
    }
    if (closeIcon_) {
        targets[count++] = style::SnackbarView::kClose;
    }
    if (count == 0) {
        if (active_ != kNoAction) {
            active_ = kNoAction;
            invalidatePaint();
            syncVisual();
        }
        return;
    }
    int current = -1;
    for (std::size_t index = 0; index < count; ++index) {
        if (targets[index] == active_) {
            current = static_cast<int>(index);
            break;
        }
    }
    int next = current;
    if (next < 0) {
        next = step > 0 ? 0 : static_cast<int>(count) - 1;
    } else {
        next = (next + step + static_cast<int>(count)) % static_cast<int>(count);
    }
    const std::size_t chosen = targets[next];
    if (active_ != chosen) {
        active_ = chosen;
        invalidatePaint();
        syncVisual();
    }
}

Size Snackbar::measure(Size availableSize) {
    return visual_->measure(view(), contentConstraint(availableSize));
}

void Snackbar::paint(PaintContext& context) { visual_->paint(context, view()); }

Shape Snackbar::surfaceGeometry() const { return visual_->surface(view()); }

void Snackbar::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || closing_ || closed_) {
        return;
    }
    if (args.action == PointerAction::Enter || args.action == PointerAction::Move) {
        if (pressed_ == kNoAction) {
            setHovered(targetAt(args.position));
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
        const std::size_t target = targetAt(args.position);
        if (target == kNoAction) {
            return;
        }
        pressed_ = target;
        setHovered(target);
        invalidatePaint();
        visual_->pressed(view(), args.position);
        syncVisual();
        return;
    }
    if (args.action == PointerAction::Up) {
        args.handled = true;
        const std::size_t pressedTarget = pressed_;
        pressed_ = kNoAction;
        if (pressedTarget == kNoAction) {
            // 按下发生在卡片外（或不是从目标开始）：抬起不结算任何点击。
            return;
        }
        visual_->released(view());
        if (targetAt(args.position) == pressedTarget) {
            activate(pressedTarget);
            return;
        }
        setHovered(targetAt(args.position));
        syncVisual();
    }
}

void Snackbar::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    switch (args.code) {
    case KeyCode::Escape:
        if (dismissOnEscape_) {
            args.handled = true;
            close(SnackbarResult::Dismissed);
        }
        return;
    case KeyCode::Left:
        args.handled = true;
        moveActive(-1);
        return;
    case KeyCode::Right:
        args.handled = true;
        moveActive(1);
        return;
    case KeyCode::Enter:
    case KeyCode::Space:
        if (active_ != kNoAction && hasTarget(action_, closeIcon_, active_)) {
            args.handled = true;
            activate(active_);
        }
        return;
    default:
        return;
    }
}

void Snackbar::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    if (isFocused()) {
        // 焦点刚落到消息条上：高亮默认落在第一个可用目标（动作优先，其次关闭）。
        if (active_ == kNoAction) {
            if (!action_.empty()) {
                active_ = style::SnackbarView::kAction;
            } else if (closeIcon_) {
                active_ = style::SnackbarView::kClose;
            }
        }
    } else {
        active_ = kNoAction;
    }
    invalidatePaint();
    syncVisual();
}

void Snackbar::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, TextKey, text_);
    addProperty(properties, ActionKey, action_);
    addProperty(properties, CloseIconKey, closeIcon_);
    addProperty(properties, DurationKey, duration_);
}

void Snackbar::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    // 声明式命令就是"消息条结束了"：参数只有结果，命令不关心它。
    onClosed([command](SnackbarResult) { command(); });
}

std::shared_ptr<const detail::ElementPayload> Snackbar::snapshotPayload() const {
    // 回调是行为不是值：`std::function` 没有相等语义，因此随载荷走，不上属性表。
    auto payload = std::make_shared<detail::SnackbarPayload>();
    payload->onClosed = closedHandler_;
    return payload;
}

void Snackbar::applyElement(const detail::ElementPayload& payload) {
    if (const auto* snackbar = dynamic_cast<const detail::SnackbarPayload*>(&payload)) {
        onClosed(snackbar->onClosed);
    }
}

} // namespace jewel
