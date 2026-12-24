#include <jewel/ui/controls/button.hpp>

#include <jewel/graphics/geometry.hpp>
#include <jewel/ui/properties.hpp>

#include <optional>
#include <utility>

#include "ui/behaviors/activation.hpp"
#include "ui/element_payloads.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {

namespace {
void collectButtonValues(const Button& button, std::vector<PropertyEntry>& entries) {
    detail::snapshotProperties(button, entries, Button::TextProperty, Button::VariantProperty);
}
} // namespace

detail::PropertyPipe::PropertyPipe(const Button& widget)
    : PropertyPipe(widget, typeid(widget) == typeid(Button) ? &PropertyDefaults::seed<Button>() : nullptr) {
    if (data_->properties) {
        collectButtonValues(widget, entries_);
    }
}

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
    setProperty(TextProperty, std::move(value));
    return *this;
}

Button& Button::onClick(ClickHandler handler) {
    click_ = std::move(handler);
    return *this;
}

Button& Button::variant(std::string value) {
    setProperty(VariantProperty, std::move(value));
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
    detail::handlePress<&Button::setCommonState, &Button::visualPressed, &Button::visualReleased>(
        *this, args, [this] { performClick(); });
}

void Button::onFocusChanged(FocusEventArgs& args) {
    ContentControl::onFocusChanged(args);
    if (detail::updateFocusState(*this, focusState_)) {
        visualStateChanged();
    }
}

void Button::onKeyEvent(KeyEventArgs& args) {
    if (detail::targetKeyDown(*this, args) && detail::activationKey(args.code)) {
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
    collectButtonValues(*this, properties);
}

} // namespace jewel
