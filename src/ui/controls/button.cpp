#include <jewel/ui/controls/button.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/text/text_layout.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/controls/control_paint.hpp"
#include "ui/element_payloads.hpp"

namespace jewel {

namespace {

/// Button metrics on the 4 DIP grid (design 08 §8.1 allows control-local ratios on
/// the grid; colours and radii still come from tokens).
constexpr float kHorizontalPadding = 24.0f;
constexpr float kVerticalPadding = 10.0f;
constexpr float kMinHeight = 40.0f;
constexpr float kMinWidth = 64.0f;

/// Content box of the button: its padding box inset by the control's own padding. The
/// control owns these metrics, so they stay out of `Widget::padding` (a property).
Rect innerBox(const Rect& paddingBox) {
    return Rect{paddingBox.x + kHorizontalPadding,
                paddingBox.y + kVerticalPadding,
                (std::max)(paddingBox.width - 2.0f * kHorizontalPadding, 0.0f),
                (std::max)(paddingBox.height - 2.0f * kVerticalPadding, 0.0f)};
}

} // namespace

Button::Button(std::string text) : text_(std::move(text)) {}

Button::Button(Element content) {
    ContentControl::content(std::move(content));
}

Button::Button(Dispatcher& dispatcher) : ContentControl(dispatcher) {}

Button& Button::text(std::string value) {
    setProperty(TextKey, std::move(value));
    return *this;
}

void Button::writeText(std::string value) {
    if (text_ == value) {
        return;
    }
    text_ = std::move(value);
    invalidateMeasure();
}

Button& Button::onClick(ClickHandler handler) {
    click_ = std::move(handler);
    return *this;
}


Shape Button::surface() const {
    // A fully rounded (pill) surface: `Full` is a ratio of the shorter side.
    const Rect bounds = localBounds();
    const float radius = theme().cornerRadius(style::ShapeScale::Full,
                                              (std::min)(bounds.width, bounds.height));
    return rectShape(bounds, resolveCornerRadii(CornerRadii::uniform(radius)));
}

Brush Button::resolvedBackground() const {
    if (!isEnabled()) {
        // MD3 disabled container: 12% of the on-surface colour over whatever is below.
        return SolidBrush{theme().color(style::ColorRole::OnSurface).withAlpha(0.12f)};
    }
    // No property of its own: the fill is the token, unless the control is overridden.
    return resolveBackground(theme().brush(style::ColorRole::Primary));
}

Brush Button::resolvedForeground() const {
    if (!isEnabled()) {
        return SolidBrush{theme().color(style::ColorRole::OnSurface).withAlpha(0.38f)};
    }
    return resolveForeground(theme().brush(style::ColorRole::OnPrimary));
}

TextLayout Button::labelLayout(float width) const {
    const style::TypeStyle& label = theme().typography(style::TypeScale::LabelLarge);
    TextStyle style;
    style.font = resolveFont(label.font);
    style.lineHeight = label.lineHeight;
    style.letterSpacing = label.letterSpacing;
    style.wrapping = TextWrapping::NoWrap;
    style.foreground = resolvedForeground();
    return TextLayout::create(text_, style, width, dpiScale());
}

Size Button::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    Size desired;
    if (content().isValid()) {
        // A content child brings its own size; the button only guarantees its minimum.
        desired = ContentControl::measure(availableSize);
    } else {
        // A label asks for its own width and only shrinks when the button is squeezed.
        // `TextLayout` reports the width it was given as its box width, so the natural
        // width comes from a layout built without a width limit.
        const TextLayout natural = labelLayout(0.0f);
        const float bounded = std::isfinite(inner.width) ? inner.width : 0.0f;
        const float available = bounded > 0.0f
                                    ? (std::max)(bounded - 2.0f * kHorizontalPadding, 0.0f)
                                    : natural.width();
        const float labelWidth = (std::min)(natural.width(), available);
        desired = Size{labelWidth + 2.0f * kHorizontalPadding,
                       (std::max)(natural.height() + 2.0f * kVerticalPadding, kMinHeight)};
    }
    return Size{(std::max)(desired.width, kMinWidth), (std::max)(desired.height, kMinHeight)};
}

void Button::paint(PaintContext& context) {
    const Shape bounds = surface();
    context.drawShape(bounds, resolvedBackground());
    // The state layer sits on the fill, so the label stays readable on top of it.
    detail::paintInteraction(context,
                             *this,
                             bounds,
                             style::ColorRole::OnPrimary,
                             style::ColorRole::OnPrimary);
    // An outlined variant is just an override away; the control keeps no border of
    // its own, so the two never fight.
    const StrokeStyle stroke = resolveBorder(StrokeStyle{});
    if (!stroke.isEmpty()) {
        context.drawShape(bounds, Brush{}, stroke);
    }
    if (!text_.empty()) {
        const Rect inner = innerBox(contentSlot());
        // Centring needs the ink width, not the box width: a layout built with a width
        // limit reports that limit as its width, so the text's own width comes from an
        // unconstrained layout. When the label does not fit, the constrained layout
        // fills the box and starts at its left edge.
        const TextLayout label = labelLayout(inner.width);
        const float inkWidth = (std::min)(labelLayout(0.0f).width(), inner.width);
        const Point origin{inner.x + (inner.width - inkWidth) * 0.5f,
                           inner.y + (std::max)((inner.height - label.height()) * 0.5f, 0.0f)};
        context.drawText(label, origin, resolvedForeground());
    }
}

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
}

void Button::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target ||
        args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        // Consumed so an ancestor does not start a drag from a press on the button.
        args.handled = true;
        return;
    }
    if (args.action == PointerAction::Up) {
        // The router sends the release to the capture target; the local point decides
        // whether the press ended on the button.
        if (localBounds().contains(args.position)) {
            performClick();
        }
        args.handled = true;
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
    payload->onClick = click_;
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
    addProperty(properties, TextKey, text_);
}

} // namespace jewel
