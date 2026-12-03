#include <jewel/ui/controls/image.hpp>

#include <algorithm>
#include <utility>

#include "ui/element_payloads.hpp"

namespace jewel {

Image::Image(ImageBrush source) : source_(std::move(source)) {}

Image::Image(Dispatcher& dispatcher) : Control(dispatcher) {}

Image& Image::source(ImageBrush value) {
    if (source_ == value) {
        return *this;
    }
    source_ = std::move(value);
    invalidateMeasure();
    return *this;
}

Image& Image::stretch(Stretch value) {
    if (source_.stretch == value) {
        return *this;
    }
    source_.stretch = value;
    // Stretch changes how the bitmap fills the box, not how large the box is.
    invalidatePaint();
    return *this;
}

Size Image::naturalSize() const noexcept {
    return source_.image.isEmpty() ? Size{} : source_.image.pixelSize();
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
    context.drawImage(source_, contentSlot());
}

std::shared_ptr<const detail::ElementPayload> Image::snapshotPayload() const {
    auto payload = std::make_shared<detail::ImagePayload>();
    payload->capture(*this);
    payload->captureControl(*this);
    payload->source = source_;
    payload->stretch = source_.stretch;
    return payload;
}

void Image::applyElement(const detail::ElementPayload& payload) {
    Control::applyElement(payload);
    if (const auto* image = dynamic_cast<const detail::ImagePayload*>(&payload)) {
        ImageBrush brush = image->source;
        brush.stretch = image->stretch;
        source(std::move(brush));
    }
}

} // namespace jewel
