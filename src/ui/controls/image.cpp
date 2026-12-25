#include <jewel/ui/controls/image.hpp>

#include <jewel/graphics/box_shape.hpp>

#include <algorithm>
#include <utility>

namespace jewel {

Image::Image(ImageBrush source) : source_(std::move(source)) {}

Image::Image(Bitmap source)
    : source_{.image = std::move(source), .stretch = Stretch::Auto} {}

Image::Image(Dispatcher& dispatcher) : Control(dispatcher) {}

Image& Image::source(ImageBrush value) {
    setProperty(SourceProperty, std::move(value));
    return *this;
}

Size Image::naturalSize() const noexcept {
    return source_.image.isEmpty() ? Size{} : source_.image.pixelSize();
}

void Image::writeSource(ImageBrush value) {
    if (source_ == value) {
        return;
    }
    // 位图身份不变时尺寸不会变，拉伸/九宫格/色调只影响绘制；换图才需要重新测量。
    const bool relayout = !(source_.image == value.image);
    source_ = std::move(value);
    if (relayout) {
        invalidateMeasure();
    } else {
        invalidatePaint();
    }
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

Shape Image::imageShape() const {
    return rectShape(contentSlot(), resolveCornerRadii(CornerRadii{}),
                     resolveCornerSmoothing(CornerSmoothing{}));
}

void Image::paint(PaintContext& context) {
    if (source_.image.isEmpty()) {
        return;
    }
    // 图像画刷就是画刷：没有专用的图像绘制入口，矩形形状 + 图像画刷即可。圆角来自
    // `Control` 的外观属性，与其他控件一致；裁剪边界始终是控件外框，不随图像内容和
    // 拉伸模式变化。
    context.drawShape(imageShape(), source_);
}

void Image::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, SourceProperty, source_);
}

} // namespace jewel
