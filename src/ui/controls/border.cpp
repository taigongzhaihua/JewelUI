#include <jewel/ui/controls/border.hpp>

#include <jewel/graphics/box_shape.hpp>

#include <algorithm>
#include <utility>

namespace jewel {

bool Border::applyBackground(Widget& widget, const Brush& value) {
    auto& border = static_cast<Border&>(widget);
    const bool changed = border.background() != value;
    border.writeBackground(value);
    return changed;
}

bool Border::applyBorder(Widget& widget, const StrokeStyle& value) {
    auto& border = static_cast<Border&>(widget);
    const bool changed = border.border() != value;
    border.writeBorder(value);
    return changed;
}

bool Border::applyCornerRadius(Widget& widget, const CornerRadii& value) {
    auto& border = static_cast<Border&>(widget);
    const bool changed = border.cornerRadius() != value;
    border.writeCornerRadius(value);
    return changed;
}

bool Border::applyShape(Widget& widget, const Shape& value) {
    auto& border = static_cast<Border&>(widget);
    // A shape has no equality, so the write is compared by whether it clears or sets
    // geometry; a different non-empty shape still repaints, it just does not notify.
    const bool changed = border.shape().isEmpty() != value.isEmpty();
    border.writeShape(value);
    return changed;
}

Brush Border::readBackground(const Widget& widget) {
    return static_cast<const Border&>(widget).background();
}

StrokeStyle Border::readBorder(const Widget& widget) {
    return static_cast<const Border&>(widget).border();
}

CornerRadii Border::readCornerRadius(const Widget& widget) {
    return static_cast<const Border&>(widget).cornerRadius();
}

Shape Border::readShape(const Widget& widget) {
    return static_cast<const Border&>(widget).shape();
}

const PropertyKey<Brush> Border::BackgroundKey{"Border.Background",
                                               &Border::applyBackground,
                                               &Border::readBackground,
                                               &detail::bindPropertyThrough<Brush>,
                                               Invalidation::Paint};
const PropertyKey<StrokeStyle> Border::BorderKey{"Border.Border",
                                                 &Border::applyBorder,
                                                 &Border::readBorder,
                                                 &detail::bindPropertyThrough<StrokeStyle>,
                                                 Invalidation::Paint};
const PropertyKey<CornerRadii> Border::CornerRadiusKey{
    "Border.CornerRadius",
    &Border::applyCornerRadius,
    &Border::readCornerRadius,
    &detail::bindPropertyThrough<CornerRadii>,
    Invalidation::Paint};
const PropertyKey<Shape> Border::ShapeKey{"Border.Shape",
                                          &Border::applyShape,
                                          &Border::readShape,
                                          &detail::bindPropertyThrough<Shape>,
                                          Invalidation::Paint};

Border::Border(Element child) {
    content(std::move(child));
}

Border::Border(Dispatcher& dispatcher) : ContentControl(dispatcher) {}

Border& Border::background(Brush value) {
    setProperty(BackgroundKey, std::move(value));
    return *this;
}

Border& Border::border(StrokeStyle value) {
    setProperty(BorderKey, std::move(value));
    return *this;
}

Border& Border::cornerRadius(CornerRadii value) {
    setProperty(CornerRadiusKey, value);
    return *this;
}

Border& Border::cornerRadius(float value) {
    // Shorthand only: the four radii stay the source of truth.
    return cornerRadius(CornerRadii::uniform((std::max)(value, 0.0f)));
}

Border& Border::shape(Shape value) {
    setProperty(ShapeKey, std::move(value));
    return *this;
}

void Border::writeBackground(Brush value) {
    StyleOverrides overrides = styleOverrides();
    if (overrides.background == value) {
        return;
    }
    overrides.background = std::move(value);
    styleOverrides(std::move(overrides));
}

void Border::writeBorder(StrokeStyle value) {
    StyleOverrides overrides = styleOverrides();
    if (overrides.border == value) {
        return;
    }
    overrides.border = std::move(value);
    styleOverrides(std::move(overrides));
}

void Border::writeCornerRadius(CornerRadii value) {
    StyleOverrides overrides = styleOverrides();
    if (overrides.cornerRadii == value) {
        return;
    }
    overrides.cornerRadii = value;
    styleOverrides(std::move(overrides));
}

void Border::writeShape(Shape value) {
    shape_ = std::move(value);
    invalidatePaint();
}

Brush Border::background() const {
    return styleOverrides().background.value_or(Brush{});
}

StrokeStyle Border::border() const {
    return styleOverrides().border.value_or(StrokeStyle{});
}

CornerRadii Border::cornerRadius() const {
    return styleOverrides().cornerRadii.value_or(CornerRadii{});
}

Shape Border::outline() const {
    if (!shape_.isEmpty()) {
        return shape_;
    }
    // Square by default: the radii come from the override only, and a plain frame
    // never guesses a design-language corner.
    return rectShape(localBounds(), resolveCornerRadii(CornerRadii{}));
}

void Border::paint(PaintContext& context) {
    const Shape bounds = outline();
    const Brush fill = resolveBackground(Brush{});
    if (!fill.isNone()) {
        context.drawShape(bounds, fill);
    }
    const StrokeStyle stroke = resolveBorder(StrokeStyle{});
    if (!stroke.isEmpty()) {
        // Stroke only: an empty fill with a stroke records the outline alone.
        context.drawShape(bounds, Brush{}, stroke);
    }
}

void Border::collectProperties(std::vector<PropertyEntry>& properties) const {
    ContentControl::collectProperties(properties);
    addProperty(properties, BackgroundKey, background());
    addProperty(properties, BorderKey, border());
    addProperty(properties, CornerRadiusKey, cornerRadius());
    // An empty shape is the default; emitting it would only repaint on every patch.
    if (!shape_.isEmpty()) {
        addProperty(properties, ShapeKey, shape_);
    }
}

} // namespace jewel
