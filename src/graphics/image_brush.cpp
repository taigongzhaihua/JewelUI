#include <jewel/graphics/image_brush.hpp>

#include <algorithm>
#include <utility>

namespace jewel {

ImageBrush::operator Brush() const {
    // Clamp the source rectangle so the sampled region always stays inside the
    // image, whatever the caller passed.
    ImageBrush normalized = *this;
    Rect& rect = normalized.sourceRect;
    rect.x = std::clamp(rect.x, 0.0f, 1.0f);
    rect.y = std::clamp(rect.y, 0.0f, 1.0f);
    rect.width = std::clamp(rect.width, 0.0f, 1.0f - rect.x);
    rect.height = std::clamp(rect.height, 0.0f, 1.0f - rect.y);
    return Brush::fromImage(std::move(normalized));
}

} // namespace jewel
