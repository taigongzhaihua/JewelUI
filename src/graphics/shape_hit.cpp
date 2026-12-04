#include <jewel/graphics/shape_hit.hpp>

#include <algorithm>

namespace jewel {

HitPart hitTestShape(const Shape& shape, Point point, float tolerance) noexcept {
    if (shape.isEmpty()) {
        return HitPart::None;
    }
    const float distance = shape.distance(point);
    if (distance < 0.0f) {
        return HitPart::Fill;
    }
    const float band = (std::max)(tolerance, 0.0f);
    return distance <= band ? HitPart::Stroke : HitPart::None;
}

} // namespace jewel
