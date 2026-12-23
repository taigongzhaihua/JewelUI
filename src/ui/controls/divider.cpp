#include <jewel/ui/controls/divider.hpp>

#include <utility>

#include "ui/property_snapshot.hpp"

namespace jewel {

Divider::Divider() {
    // 纯装饰：Tab 不该停在它上面，指针也不该被它挡住——分隔线是画出来的，不是控件。
    focusable(false);
    hitTestVisible(false);
}

Divider::Divider(Dispatcher& dispatcher) : Control(dispatcher) {
    focusable(false);
    hitTestVisible(false);
}

Divider& Divider::vertical(bool value) {
    setProperty(VerticalProperty, value);
    return *this;
}

void Divider::writeVertical(bool value) {
    if (vertical_ == value) {
        return;
    }
    vertical_ = value;
    // 方向决定期望尺寸落在哪个轴上，必须重新测量。
    invalidateMeasure();
}

Divider& Divider::variant(std::string value) {
    setProperty(VariantProperty, std::move(value));
    return *this;
}

void Divider::writeVariant(std::string value) {
    if (variant_ == value) {
        return;
    }
    variant_ = std::move(value);
    // 样式名可能改线宽（别的包也许会），因此一律重新测量。
    invalidateMeasure();
}

Divider& Divider::thickness(float value) {
    setProperty(ThicknessProperty, value);
    return *this;
}

void Divider::writeThickness(float value) {
    if (thickness_ == value) {
        return;
    }
    thickness_ = value;
    invalidateMeasure();
}

Divider& Divider::inset(Thickness value) {
    setProperty(InsetProperty, value);
    return *this;
}

void Divider::writeInset(Thickness value) {
    if (hasInset_ && inset_ == value) {
        return;
    }
    inset_ = value;
    hasInset_ = true;
    // 内缩只影响这条线的几何，不动布局。
    invalidatePaint();
}

style::DividerView Divider::view() const {
    const Thickness inset = inset_;
    // 父控件的内边距：通栏样式要吃掉它才能画到父控件的边上。
    Thickness parentPadding;
    if (const Widget* host = parent(); host != nullptr) {
        parentPadding = host->padding();
    }
    return style::DividerView{
        .theme = theme(),
        .bounds = localBounds(),
        // 样式名原样交给包：框架不认识 "inset" 这些名字，也就不该替包解释。
        .variant = variant_,
        .vertical = vertical_,
        .thickness = thickness_,
        .hasInset = hasInset_,
        // 横线取左右、竖线取上下：同一份 `Thickness` 在两种方向下都能表达。
        .startInset = vertical_ ? inset.top : inset.left,
        .endInset = vertical_ ? inset.bottom : inset.right,
        .parentPadding = parentPadding,
    };
}

Size Divider::measure(Size availableSize) { return visual_->measure(view(), availableSize); }

void Divider::paint(PaintContext& context) { visual_->paint(context, view()); }

void Divider::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    detail::snapshotProperties(*this, properties, VerticalProperty, VariantProperty, ThicknessProperty);
    if (hasInset_) {
        addProperty(properties, InsetProperty, inset_);
    }
}

} // namespace jewel
