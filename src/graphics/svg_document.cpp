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

// 对齐分量：0 表示贴起点、0.5 居中、1 贴终点。
float alignFraction(SvgAlign align, bool horizontal) noexcept {
    switch (align) {
    case SvgAlign::None:
        return 0.0f;
    case SvgAlign::MinMin:
        return 0.0f;
    case SvgAlign::MidMin:
        return horizontal ? 0.5f : 0.0f;
    case SvgAlign::MaxMin:
        return horizontal ? 1.0f : 0.0f;
    case SvgAlign::MinMid:
        return horizontal ? 0.0f : 0.5f;
    case SvgAlign::MidMid:
        return 0.5f;
    case SvgAlign::MaxMid:
        return horizontal ? 1.0f : 0.5f;
    case SvgAlign::MinMax:
        return horizontal ? 0.0f : 1.0f;
    case SvgAlign::MidMax:
        return horizontal ? 0.5f : 1.0f;
    case SvgAlign::MaxMax:
        return 1.0f;
    }
    return 0.0f;
}

Color resolvePaint(const SvgPaint& paint, const SvgPalette& palette) noexcept {
    return paint.kind == SvgPaint::Kind::CurrentColor ? palette.currentColor : paint.color;
}

// 把渐变定义换算成归一化坐标的画刷。
//
// `objectBoundingBox`（默认）的坐标本来就是 0..1；`userSpaceOnUse` 要按元素包围盒
// 归一化，`gradientTransform` 也随之共轭变换，否则用户空间的旋转会在画刷里走形。
Brush gradientBrush(const SvgGradient& gradient, Rect bounds, float opacity) {
    std::vector<GradientStop> stops = gradient.stops;
    for (GradientStop& stop : stops) {
        stop.color.a *= opacity;
    }
    if (!gradient.userSpace) {
        if (gradient.kind == SvgGradient::Kind::Linear) {
            LinearGradientBrush brush;
            brush.start = gradient.start;
            brush.end = gradient.end;
            brush.stops = std::move(stops);
            brush.spread = gradient.spread;
            brush.transform = gradient.transform;
            return static_cast<Brush>(brush);
        }
        RadialGradientBrush brush;
        brush.center = gradient.center;
        brush.origin = gradient.origin;
        brush.radius = gradient.radius;
        brush.stops = std::move(stops);
        brush.spread = gradient.spread;
        brush.transform = gradient.transform;
        return static_cast<Brush>(brush);
    }
    if (bounds.isEmpty()) {
        return Brush::none();
    }
    const Transform2D toLocal = Transform2D::scale(bounds.width, bounds.height)
                                    .then(Transform2D::translation(Point{bounds.x, bounds.y}));
    const Transform2D toNormalized =
        Transform2D::translation(Point{-bounds.x, -bounds.y})
            .then(Transform2D::scale(1.0f / bounds.width, 1.0f / bounds.height));
    const auto normalize = [&bounds](Point point) {
        return Point{(point.x - bounds.x) / bounds.width, (point.y - bounds.y) / bounds.height};
    };
    if (gradient.kind == SvgGradient::Kind::Linear) {
        LinearGradientBrush brush;
        brush.start = normalize(gradient.start);
        brush.end = normalize(gradient.end);
        brush.stops = std::move(stops);
        brush.spread = gradient.spread;
        brush.transform = toLocal.then(gradient.transform).then(toNormalized);
        return static_cast<Brush>(brush);
    }
    RadialGradientBrush brush;
    brush.center = normalize(gradient.center);
    brush.origin = normalize(gradient.origin);
    brush.radius =
        Size{gradient.radius.width / bounds.width, gradient.radius.height / bounds.height};
    brush.stops = std::move(stops);
    brush.spread = gradient.spread;
    brush.transform = toLocal.then(gradient.transform).then(toNormalized);
    return static_cast<Brush>(brush);
}

Transform2D placementOf(Rect box, Size target, SvgAspectRatio ratio) noexcept {
    if (!(target.width > 0.0f) || !(target.height > 0.0f) || !(box.width > 0.0f) ||
        !(box.height > 0.0f)) {
        // 退化输入返回不可逆缩放：调用方据此跳过绘制，而不是画出无穷大的图形。
        return Transform2D::scale(0.0f, 0.0f);
    }
    float scaleX = target.width / box.width;
    float scaleY = target.height / box.height;
    if (ratio.align != SvgAlign::None) {
        const float uniform =
            ratio.slice ? (std::max)(scaleX, scaleY) : (std::min)(scaleX, scaleY);
        scaleX = uniform;
        scaleY = uniform;
    }
    const float offsetX = alignFraction(ratio.align, true) * (target.width - box.width * scaleX);
    const float offsetY = alignFraction(ratio.align, false) * (target.height - box.height * scaleY);
    return Transform2D::translation(Point{-box.x, -box.y})
        .then(Transform2D::scale(scaleX, scaleY))
        .then(Transform2D::translation(Point{offsetX, offsetY}));
}

} // namespace

SvgShape SvgShape::transformed(const Transform2D& transform) const {
    SvgShape result = *this;
    result.shape = shape.transformed(transform);
    result.clip = clip.isEmpty() ? Shape{} : clip.transformed(transform);
    if (stroke.scaling == StrokeScaling::ScaleWithShape) {
        const float scale = std::sqrt(std::abs(transform.determinant()));
        const float factor = std::isfinite(scale) ? scale : 1.0f;
        result.stroke.width = stroke.effectiveWidth() * factor;
        result.stroke.offset = stroke.offset * factor;
        result.stroke.dash.offset = stroke.dash.offset * factor;
        for (float& entry : result.stroke.dash.pattern) {
            entry *= factor;
        }
    }
    return result;
}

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
    return placement(target, aspectRatio());
}

Transform2D SvgDocument::placement(Size target, SvgAspectRatio ratio) const noexcept {
    return placementOf(viewBox(), target, ratio);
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
        shape.clip = item.clip;
        shape.opacity = item.opacity;
        // 没有描边的元素必须给出空描边：`StrokeStyle` 的默认宽度是 1，直接沿用会
        // 给每个图标描一圈黑边。
        shape.stroke.width = 0.0f;
        if (item.fill.kind == SvgPaint::Kind::Gradient && item.fill.gradient != nullptr) {
            if (item.fillOpacity > 0.0f) {
                shape.fill = gradientBrush(*item.fill.gradient, item.shape.bounds(),
                                           item.fillOpacity);
            }
        } else if (!item.fill.isNone() && item.fillOpacity > 0.0f) {
            Color color = resolvePaint(item.fill, palette);
            color.a *= item.fillOpacity;
            shape.fill = SolidBrush{color};
        }
        if (!item.stroke.isNone() && item.strokeOpacity > 0.0f &&
            item.strokeStyle.effectiveWidth() > 0.0f) {
            shape.stroke = item.strokeStyle;
            if (item.stroke.kind == SvgPaint::Kind::Gradient && item.stroke.gradient != nullptr) {
                shape.stroke.brush =
                    gradientBrush(*item.stroke.gradient, item.shape.bounds(), item.strokeOpacity);
            } else {
                Color color = resolvePaint(item.stroke, palette);
                color.a *= item.strokeOpacity;
                shape.stroke.brush = SolidBrush{color};
            }
        }
        result.push_back(std::move(shape));
    }
    return result;
}

} // namespace jewel
