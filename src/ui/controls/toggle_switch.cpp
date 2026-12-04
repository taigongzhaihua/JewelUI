#include <jewel/ui/controls/toggle_switch.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <utility>

#include "ui/controls/control_paint.hpp"
#include "ui/element_payloads.hpp"


namespace jewel {

namespace {

// MD3 开关度量，位于 4 DIP 网格。
constexpr float kTrackWidth = 52.0f;
constexpr float kTrackHeight = 32.0f;
constexpr float kKnobSize = 24.0f;
constexpr float kKnobInset = 4.0f;
constexpr float kOutlineWidth = 2.0f;

} // namespace

ToggleSwitch::ToggleSwitch(Dispatcher& dispatcher) : Control(dispatcher) {}

ToggleSwitch& ToggleSwitch::checked(bool value) {
    setProperty(CheckedKey, value);
    return *this;
}

void ToggleSwitch::writeChecked(bool value) {
    if (checked_ == value) {
        return;
    }
    checked_ = value;
    invalidatePaint();
}

void ToggleSwitch::toggle() {
    checked(!checked_);
    if (toggled_) {
        toggled_(checked_);
    }
}

ToggleSwitch& ToggleSwitch::onToggled(ToggleHandler handler) {
    toggled_ = std::move(handler);
    return *this;
}

Shape ToggleSwitch::trackShape() const {
    const Rect bounds = localBounds();
    const float radius = theme().cornerRadius(style::ShapeScale::Full,
                                              (std::min)(bounds.width, bounds.height));
    return rectShape(bounds,
                     resolveCornerRadii(CornerRadii::uniform(radius)),
                     resolveCornerSmoothing(CornerSmoothing{}));
}

Shape ToggleSwitch::knobShape() const {
    const Rect bounds = localBounds();
    // The knob sits at the leading edge when off and at the trailing edge when on.
    const float x = checked_ ? bounds.width - kKnobInset - kKnobSize : kKnobInset;
    const float y = (bounds.height - kKnobSize) * 0.5f;
    return rectShape(Rect{x, y, kKnobSize, kKnobSize},
                     CornerRadii::uniform(kKnobSize * 0.5f),
                     resolveCornerSmoothing(CornerSmoothing{}));
}

Size ToggleSwitch::measure(Size availableSize) {
    (void)availableSize;
    return Size{kTrackWidth, kTrackHeight};
}

void ToggleSwitch::paint(PaintContext& context) {
    const Theme& theme = this->theme();
    const Shape track = trackShape();
    const Shape knob = knobShape();

    if (!isEnabled()) {
        // Disabled: 12% track, 38% knob, like the MD3 disabled container.
        context.drawShape(
            track, SolidBrush{theme.color(style::ColorRole::OnSurface).withAlpha(0.12f)});
        context.drawShape(knob,
                          SolidBrush{theme.color(style::ColorRole::OnSurface).withAlpha(0.38f)});
        return;
    }

    if (checked_) {
        context.drawShape(track,
                          resolveBackground(theme.brush(style::ColorRole::Primary)));
    } else {
        context.drawShape(
            track,
            resolveBackground(theme.brush(style::ColorRole::SurfaceContainerHighest)));
        BorderStyle outline;
        for (const BorderEdge edge : {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom,
                                      BorderEdge::Left}) {
            EdgeStroke& target = outline.edge(edge);
            target.width = kOutlineWidth;
            target.brush = theme.brush(style::ColorRole::Outline);
        }
        const BorderStyle border = resolveBorderStyle(outline);
        if (!border.isEmpty()) {
            context.drawBorder(track, border);
        }
    }
    // The knob is the "on" colour of the track, the state layer sits on the track.
    detail::paintInteraction(context,
                             *this,
                             track,
                             checked_ ? style::ColorRole::Primary : style::ColorRole::OnSurface,
                             style::ColorRole::Primary);
    context.drawShape(knob,
                      resolveForeground(theme.brush(checked_ ? style::ColorRole::OnPrimary
                                                             : style::ColorRole::Outline)));
}

void ToggleSwitch::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target ||
        args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        args.handled = true;
        return;
    }
    if (args.action == PointerAction::Up) {
        if (localBounds().contains(args.position)) {
            toggle();
        }
        args.handled = true;
    }
}

void ToggleSwitch::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    if (args.code == KeyCode::Space || args.code == KeyCode::Enter) {
        toggle();
        args.handled = true;
    }
}

void ToggleSwitch::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    onToggled([command](bool) { command(); });
}

void ToggleSwitch::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, CheckedKey, checked_);
}

std::shared_ptr<const detail::ElementPayload> ToggleSwitch::snapshotPayload() const {
    // Handlers are behaviour, not data: a key cannot compare `std::function`, so the
    // callback travels in the payload while every observable value lives in a key.
    auto payload = std::make_shared<detail::ToggleSwitchPayload>();
    payload->onToggled = toggled_;
    return payload;
}

void ToggleSwitch::applyElement(const detail::ElementPayload& payload) {
    if (const auto* toggle = dynamic_cast<const detail::ToggleSwitchPayload*>(&payload)) {
        onToggled(toggle->onToggled);
    }
}

} // namespace jewel
