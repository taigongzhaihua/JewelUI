#include <jewel/ui/controls/image.hpp>

#include <jewel/graphics/box_shape.hpp>

#include <algorithm>
#include <utility>

namespace jewel {

Image::Image(ImageBrush source) : source_(std::move(source)) {}

Image::Image(Dispatcher& dispatcher) : Control(dispatcher) {}

Image& Image::source(ImageBrush value) {
    setProperty(SourceKey, std::move(value));
    return *this;
}

Image& Image::stretch(Stretch value) {
    setProperty(StretchKey, value);
    return *this;
}

Size Image::naturalSize() const noexcept {
    return source_.image.isEmpty() ? Size{} : source_.image.pixelSize();
}

void Image::writeSource(ImageBrush value) {
    if (source_ == value) {
        return;
    }
    source_ = std::move(value);
    invalidateMeasure();
}

void Image::writeStretch(Stretch value) {
    if (source_.stretch == value) {
        return;
    }
    source_.stretch = value;
    // Stretch changes how the bitmap fills the box, not how large the box is.
    invalidatePaint();
}

Size Image::measure(Size availableSize) {
    (void)availableSize;
    // The bitmap is authored in pixels and the control reports DIP, so the physical
    // size of the asset is preserved on high DPI displays.
    const Size inner = contentConstraint(availableSize);
    const Size natural = naturalSize();
    return Size{(std::min)(natural.width, inner.width > 0.0f ? inner.width : natural.width),
                natural.height};
}

void Image::paint(PaintContext& context) {
    if (source_.image.isEmpty()) {
        return;
    }
    // 图像画刷就是画刷：没有专用的图像绘制入口，矩形形状 + 图像画刷即可。圆角来自
    // `Control` 的外观属性，与其他控件一致。
    const Rect slot = contentSlot();
    context.drawShape(rectShape(slot, resolveCornerRadii(CornerRadii{}),
                                resolveCornerSmoothing(CornerSmoothing{})),
                      source_);
}

void Image::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, SourceKey, source_);
    addProperty(properties, StretchKey, source_.stretch);
}

} // namespace jewel
