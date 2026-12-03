#include <jewel/graphics/image_brush.hpp>

#include <algorithm>
#include <utility>

namespace jewel {

ImageBrush::operator Brush() const {
    // 裁剪源矩形，保证无论调用方传入什么，采样区域都落在图像内。
    ImageBrush normalized = *this;
    Rect& rect = normalized.sourceRect;
    rect.x = std::clamp(rect.x, 0.0f, 1.0f);
    rect.y = std::clamp(rect.y, 0.0f, 1.0f);
    rect.width = std::clamp(rect.width, 0.0f, 1.0f - rect.x);
    rect.height = std::clamp(rect.height, 0.0f, 1.0f - rect.y);
    return Brush::fromImage(std::move(normalized));
}

} // namespace jewel
