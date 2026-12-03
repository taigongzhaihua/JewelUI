#include <jewel/ui/controls/border.hpp>

#include <jewel/graphics/box_shape.hpp>

#include <algorithm>
#include <utility>

namespace jewel {

bool Border::applyShape(Widget& widget, const Shape& value) {
    auto& border = static_cast<Border&>(widget);
    // 形状没有相等比较，因此只按“是否清空几何”判断变化；换一个非空形状仍会重绘，
    // 只是不再通知观察者。
    const bool changed = border.shape().isEmpty() != value.isEmpty();
    border.writeShape(value);
    return changed;
}

Shape Border::readShape(const Widget& widget) {
    return static_cast<const Border&>(widget).shape();
}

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
    Control::background(std::move(value));
    return *this;
}

Border& Border::border(StrokeStyle value) {
    Control::border(std::move(value));
    return *this;
}

Border& Border::cornerRadius(CornerRadii value) {
    Control::cornerRadii(value);
    return *this;
}

Border& Border::cornerRadius(float value) {
    // 简写：四角半径仍是唯一事实来源。
    return cornerRadius(CornerRadii::uniform((std::max)(value, 0.0f)));
}

Border& Border::shape(Shape value) {
    return static_cast<Border&>(setProperty(ShapeKey, std::move(value)));
}

void Border::writeShape(Shape value) {
    shape_ = std::move(value);
    invalidatePaint();
}

CornerRadii Border::cornerRadius() const {
    return cornerRadii().value_or(CornerRadii{});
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
    // 填充、描边与圆角由 `Control::collectProperties()` 提供，这里只补自有几何。
    // 空形状是默认值，写入它只会让每次属性对比都触发重绘。
    if (!shape_.isEmpty()) {
        addProperty(properties, ShapeKey, shape_);
    }
}

} // namespace jewel
