#include <jewel/ui/controls/button.hpp>

#include <jewel/graphics/geometry.hpp>

#include <optional>
#include <utility>

#include "ui/element_payloads.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {

Button::Button(std::string text) : text_(std::move(text)) {}

Button::Button(Element content) {
    ContentControl::content(std::move(content));
}

Button::Button(Dispatcher& dispatcher) : ContentControl(dispatcher) {}

void Button::setCommonState(CommonState state) {
    if (commonState_ != state) {
        commonState_ = state;
        invalidatePaint();
        visualStateChanged();
    }
}

style::ButtonView Button::view() const {
    const CommonState state = commonState();
    return style::ButtonView{
        .theme = theme(),
        .text = text_,
        .bounds = localBounds(),
        .contentBounds = contentSlot(),
        .dpiScale = dpiScale(),
        // 样式名原样交给包：框架不认识 "filled" 这些名字，也就不该替包解释。
        .variant = variant_,
        .enabled = isEnabled(),
        .hovered = state != CommonState::Normal,
        .pressed = state == CommonState::Pressed,
        .focused = isFocused(),
    };
}

Button& Button::text(std::string value) {
    setProperty(TextKey, std::move(value));
    return *this;
}

Button& Button::onClick(ClickHandler handler) {
    click_ = std::move(handler);
    return *this;
}

Button& Button::variant(std::string value) {
    setProperty(VariantKey, std::move(value));
    return *this;
}

Size Button::measure(Size availableSize) {
    std::optional<Size> measured;
    if (!children().empty()) {
        // A content child brings its own size; the button only guarantees its minimum.
        measured = ContentControl::measure(availableSize);
    }
    return visual_->measure(view(), contentConstraint(availableSize), measured);
}

void Button::paint(PaintContext& context) { visual_->paint(context, view()); }

void Button::performClick() {
    if (!isEnabled()) {
        return;
    }
    if (click_) {
        RoutedEventArgs args;
        args.source = this;
        args.target = this;
        args.phase = RoutingPhase::Target;
        click_(args);
    }
    // 激活的统一出口：身上挂了浮层的按钮，鼠标点与 Space/Enter 走同一条路。
    onActivated();
}

void Button::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
    // 悬停是"指针在不在"的问题，按下是"捕获在谁手里"的问题，两者属于同一组互斥状态，
    // 因此在这里翻译成组内状态；绘制那边只认状态。
    if (args.action == PointerAction::Enter) {
        setCommonState(isPressed() ? CommonState::Pressed : CommonState::PointerOver);
        return;
    }
    if (args.action == PointerAction::Leave) {
        setCommonState(CommonState::Normal);
        return;
    }
    if (args.action == PointerAction::Cancel) {
        // 按下被取消了（捕获被收走、Esc、窗口失活）：抬起不会再来，按下态收回去也不算点击。
        setCommonState(isPointerOver() ? CommonState::PointerOver : CommonState::Normal);
        visualReleased();
        args.handled = true;
        return;
    }
    if (args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        // Consumed so an ancestor does not start a drag from a press on the button.
        args.handled = true;
        setCommonState(CommonState::Pressed);
        // 按压反馈从按点开始，因此把位置交给实现。
        visualPressed(args.position);
        return;
    }
    if (args.action == PointerAction::Up) {
        // The router sends the release to the capture target; the local point decides
        // whether the press ended on the button.
        const bool inside = localBounds().contains(args.position);
        setCommonState(inside ? CommonState::PointerOver : CommonState::Normal);
        visualReleased();
        if (inside) {
            performClick();
        }
        args.handled = true;
    }
}

void Button::onFocusChanged(FocusEventArgs& args) {
    ContentControl::onFocusChanged(args);
    // 祖先也会收到这个事件，因此读自己的焦点标志而不是事件里的方向。
    const auto next = isFocused() ? FocusState::Focused : FocusState::Unfocused;
    if (focusState_ != next) {
        focusState_ = next;
        invalidatePaint();
        visualStateChanged();
    }
}

void Button::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    if (args.code == KeyCode::Space || args.code == KeyCode::Enter) {
        performClick();
        args.handled = true;
    }
}

std::shared_ptr<const detail::ElementPayload> Button::snapshotPayload() const {
    auto payload = std::make_shared<detail::ButtonPayload>();
    payload->captureClick(*this);
    return payload;
}

void Button::applyElement(const detail::ElementPayload& payload) {
    if (const auto* button = dynamic_cast<const detail::ButtonPayload*>(&payload)) {
        onClick(button->onClick);
    }
}

void Button::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    // The control supplies the meaning of "acted on": a declared command is a click.
    onClick([command](const RoutedEventArgs&) { command(); });
}

void Button::collectProperties(std::vector<PropertyEntry>& properties) const {
    ContentControl::collectProperties(properties);
    detail::snapshotProperties(*this, properties, TextKey, VariantKey);
}

} // namespace jewel
