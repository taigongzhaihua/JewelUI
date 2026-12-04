#include <jewel/graphics/svg_document.hpp>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include <jewel/graphics/solid_brush.hpp>

#include "graphics/svg_internal.hpp"

namespace jewel {

namespace {

Rect spanOf(const detail::SvgData& data) noexcept {
    if (!data.declaredViewBox.isEmpty()) {
        return data.declaredViewBox;
    }
    return data.contentBounds;
}

// 对齐分量：0 表示贴起点、1 表示贴终点。
float alignFraction(SvgAlign align, bool horizontal) noexcept {
    switch (align) {
    case SvgAlign::None:
    case SvgAlign::MinMin:
    case SvgAlign::MinMid:
    case SvgAlign::MinMax:
        return horizontal ? 0.0f : (align == SvgAlign::MinMin   ? 0.0f
                                    : align == SvgAlign::MinMid ? 0.5f
                                                                : 1.0f);
    case SvgAlign::MidMin:
    case SvgAlign::MidMid:
    case SvgAlign::MidMax:
        return horizontal ? 0.5f : (align == SvgAlign::MidMin   ? 0.0f
                                    : align == SvgAlign::MidMid ? 0.5f
                                                                : 1.0f);
    case SvgAlign::MaxMin:
    case SvgAlign::MaxMid:
    case SvgAlign::MaxMax:
        return horizontal ? 1.0f : (align == SvgAlign::MaxMin   ? 0.0f
                                    : align == SvgAlign::MaxMid ? 0.5f
                                                                : 1.0f);
    }
    return 0.5f;
}

Color resolvePaint(const SvgPaint& paint, const SvgPalette& palette) noexcept {
    return paint.kind == SvgPaint::Kind::CurrentColor ? palette.currentColor : paint.color;
}

} // namespace

Rect SvgDocument::viewBox() const noexcept {
    return data_ != nullptr ? spanOf(*data_) : Rect{};
}

Size SvgDocument::size() const noexcept {
    if (data_ == nullptr) {
        return Size{};
    }
    if (data_->hasDeclaredSize) {
        return data_->declaredSize;
    }
    const Rect box = spanOf(*data_);
    return Size{box.width, box.height};
}

SvgAspectRatio SvgDocument::aspectRatio() const noexcept {
    return data_ != nullptr ? data_->aspectRatio : SvgAspectRatio{};
}

std::span<const SvgItem> SvgDocument::items() const noexcept {
    if (data_ == nullptr) {
        return {};
    }
    return data_->items;
}

std::span<const std::string> SvgDocument::warnings() const noexcept {
    if (data_ == nullptr) {
        return {};
    }
    return data_->warnings;
}

Transform2D SvgDocument::placement(Size target) const noexcept {
    const Rect box = viewBox();
    if (!(target.width > 0.0f) || !(target.height > 0.0f) || !(box.width > 0.0f) ||
        !(box.height > 0.0f)) {
        // 退化输入返回不可逆缩放：调用方据此跳过绘制，而不是画出一个无穷大的图形。
        return Transform2D::scale(0.0f, 0.0f);
    }
    const SvgAspectRatio ratio = aspectRatio();
    float scaleX = target.width / box.width;
    float scaleY = target.height / box.height;
    if (ratio.align != SvgAlign::None) {
        const float uniform =
            ratio.slice ? (std::max)(scaleX, scaleY) : (std::min)(scaleX, scaleY);
        scaleX = uniform;
        scaleY = uniform;
    }
    const float offsetX = alignFraction(ratio.align, true) * (target.width - box.width * scaleX);
    const float offsetY =
        alignFraction(ratio.align, false) * (target.height - box.height * scaleY);
    return Transform2D::translation(Point{-box.x, -box.y})
        .then(Transform2D::scale(scaleX, scaleY))
        .then(Transform2D::translation(Point{offsetX, offsetY}));
}

std::vector<SvgShape> SvgDocument::toShapes(const SvgPalette& palette) const {
    std::vector<SvgShape> result;
    if (data_ == nullptr) {
        return result;
    }
    result.reserve(data_->items.size());
    for (const SvgItem& item : data_->items) {
        SvgShape shape;
        shape.shape = item.shape;
        shape.opacity = item.opacity;
        if (!item.fill.isNone() && item.fillOpacity > 0.0f) {
            Color color = resolvePaint(item.fill, palette);
            color.a *= item.fillOpacity;
            shape.fill = SolidBrush{color};
        }
        if (!item.stroke.isNone() && item.strokeOpacity > 0.0f &&
            item.strokeStyle.effectiveWidth() > 0.0f) {
            Color color = resolvePaint(item.stroke, palette);
            color.a *= item.strokeOpacity;
            shape.stroke = item.strokeStyle;
            shape.stroke.brush = SolidBrush{color};
        }
        result.push_back(std::move(shape));
    }
    return result;
}

} // namespace jewel
