#include <jewel/ui/controls/vector_image.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/detail/path_builder.hpp>
#include <jewel/graphics/solid_brush.hpp>

#include <algorithm>
#include <span>
#include <utility>

#include "ui/property_snapshot.hpp"

namespace jewel {

namespace {

Color multiply(Color left, Color right) noexcept {
    return Color{left.r * right.r, left.g * right.g, left.b * right.b, left.a * right.a};
}

bool isNeutral(Color value) noexcept {
    return value.r == 1.0f && value.g == 1.0f && value.b == 1.0f && value.a == 1.0f;
}

// 乘色：纯色直接相乘，渐变逐停靠点相乘，其余画刷原样返回。
Brush tinted(const Brush& brush, Color tint) {
    if (brush.isNone() || isNeutral(tint)) {
        return brush;
    }
    if (const SolidBrush* solid = brush.asSolid()) {
        return static_cast<Brush>(SolidBrush{multiply(solid->color, tint)});
    }
    if (const LinearGradientBrush* gradient = brush.asLinearGradient()) {
        LinearGradientBrush copy = *gradient;
        for (GradientStop& stop : copy.stops) {
            stop.color = multiply(stop.color, tint);
        }
        return static_cast<Brush>(copy);
    }
    if (const RadialGradientBrush* gradient = brush.asRadialGradient()) {
        RadialGradientBrush copy = *gradient;
        for (GradientStop& stop : copy.stops) {
            stop.color = multiply(stop.color, tint);
        }
        return static_cast<Brush>(copy);
    }
    return brush;
}

// 收集一个形状的全部轮廓到同一个路径。相邻的纯描边元素若样式相同，合并成一条路径
// 再交给 `Path::stroked()`，其内部的并集步骤会消除重叠描边的抗锯齿接缝（例如 Home
// 图标门框与屋身底部重合时，两条独立描边各自混合会在底线上叠出两个暗凸起）。
void appendContours(detail::PathBuilder& builder, const Shape& shape) {
    const Path path = shape.toPath();
    for (std::size_t contour = 0; contour < path.subpathCount(); ++contour) {
        const std::span<const Point> points = path.subpath(contour);
        if (points.size() < 2) {
            continue;
        }
        builder.moveTo(points.front());
        for (std::size_t index = 1; index < points.size(); ++index) {
            builder.lineTo(points[index]);
        }
        if (path.isSubpathClosed(contour)) {
            builder.close();
        }
    }
}

} // namespace

VectorImage::VectorImage(SvgDocument document) : document_(std::move(document)) {}

VectorImage::VectorImage(Dispatcher& dispatcher) : Control(dispatcher) {}

VectorImage& VectorImage::document(SvgDocument value) {
    setProperty(DocumentProperty, std::move(value));
    return *this;
}

VectorImage& VectorImage::palette(SvgPalette value) {
    setProperty(PaletteProperty, std::move(value));
    return *this;
}

VectorImage& VectorImage::tint(Color value) {
    setProperty(TintProperty, value);
    return *this;
}

VectorImage& VectorImage::stretch(Stretch value) {
    setProperty(StretchProperty, value);
    return *this;
}

Size VectorImage::naturalSize() const noexcept {
    return document_.isEmpty() ? Size{} : document_.size();
}

void VectorImage::writeDocument(SvgDocument value) {
    if (document_ == value) {
        return;
    }
    const bool relayout = !(document_.size() == value.size());
    document_ = std::move(value);
    invalidateShapes();
    if (relayout) {
        invalidateMeasure();
    } else {
        invalidatePaint();
    }
}

void VectorImage::writePalette(SvgPalette value) {
    if (palette_ == value) {
        return;
    }
    palette_ = value;
    invalidateShapes();
    invalidatePaint();
}

void VectorImage::writeTint(Color value) {
    if (tint_ == value) {
        return;
    }
    tint_ = value;
    invalidatePaint();
}

void VectorImage::writeStretch(Stretch value) {
    if (stretch_ == value) {
        return;
    }
    stretch_ = value;
    invalidatePaint();
}

Size VectorImage::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    const Size natural = naturalSize();
    return Size{(std::min)(natural.width, inner.width > 0.0f ? inner.width : natural.width),
                natural.height};
}

void VectorImage::paint(PaintContext& context) {
    if (document_.isEmpty()) {
        return;
    }
    const Rect slot = contentSlot();
    if (slot.isEmpty()) {
        return;
    }
    if (shapesDirty_) {
        shapes_ = document_.toShapes(palette_);
        shapesDirty_ = false;
    }
    if (shapes_.empty()) {
        return;
    }
    const Size target{slot.width, slot.height};
    Transform2D transform;
    switch (stretch_) {
    case Stretch::None: {
        // 保持自然尺寸，贴内容槽左上角。
        const Rect box = document_.viewBox();
        transform = Transform2D::translation(Point{slot.x - box.x, slot.y - box.y});
        break;
    }
    case Stretch::Fill:
        transform = document_.placement(target, SvgAspectRatio{SvgAlign::None, false});
        transform = transform.then(Transform2D::translation(Point{slot.x, slot.y}));
        break;
    case Stretch::Uniform:
    case Stretch::Auto: {
        const Size natural = naturalSize();
        if (stretch_ == Stretch::Auto && natural.width <= target.width &&
            natural.height <= target.height) {
            const Rect box = document_.viewBox();
            transform = Transform2D::translation(Point{slot.x - box.x, slot.y - box.y});
            break;
        }
        transform = document_.placement(target, SvgAspectRatio{SvgAlign::MidMid, false});
        transform = transform.then(Transform2D::translation(Point{slot.x, slot.y}));
        break;
    }
    case Stretch::UniformToFill:
        transform = document_.placement(target, SvgAspectRatio{SvgAlign::MidMid, true});
        transform = transform.then(Transform2D::translation(Point{slot.x, slot.y}));
        break;
    }

    // 内容槽裁剪：`UniformToFill` 与 `None` 都可能超出槽位。槽位本来就是矩形，圆角为 0
    // 时只收紧剪刀矩形即可，不必让每条指令都做一次几何求交。
    const CornerRadii slotRadii = resolveCornerRadii(CornerRadii{});
    const bool roundedSlot = slotRadii.topLeft > 0.0f || slotRadii.topRight > 0.0f ||
                             slotRadii.bottomRight > 0.0f || slotRadii.bottomLeft > 0.0f;
    if (roundedSlot) {
        context.pushClip(
            rectShape(slot, slotRadii, resolveCornerSmoothing(CornerSmoothing{})));
    } else {
        context.pushClip(slot);
    }
    bool hasPendingStroke = false;
    StrokeStyle pendingStroke;
    detail::PathBuilder pendingShape;
    const auto flushPendingStroke = [&] {
        if (!hasPendingStroke) {
            return;
        }
        const Path merged = pendingShape.build(FillRule::NonZero);
        if (!merged.isEmpty()) {
            context.drawShape(static_cast<Shape>(merged), Brush::none(), pendingStroke);
        }
        hasPendingStroke = false;
        pendingStroke = StrokeStyle{};
        pendingShape = detail::PathBuilder{};
    };
    for (const SvgShape& shape : shapes_) {
        const SvgShape placed = shape.transformed(transform);
        if (placed.shape.isEmpty()) {
            continue;
        }
        Brush fill = placed.fill;
        StrokeStyle stroke = placed.stroke;
        if (!stroke.isEmpty()) {
            stroke.brush = tinted(stroke.brush, tint_);
        }
        fill = tinted(fill, tint_);
        if (placed.opacity < 1.0f) {
            fill = fill.withOpacity(placed.opacity);
            if (!stroke.isEmpty()) {
                stroke.brush = stroke.brush.withOpacity(placed.opacity);
            }
        }
        const bool strokeOnly = fill.isNone() && !stroke.isEmpty() && placed.clip.isEmpty();
        if (strokeOnly) {
            if (hasPendingStroke && !(pendingStroke == stroke)) {
                flushPendingStroke();
            }
            if (!hasPendingStroke) {
                pendingStroke = stroke;
                pendingShape = detail::PathBuilder{};
                hasPendingStroke = true;
            }
            appendContours(pendingShape, placed.shape);
            continue;
        }
        flushPendingStroke();
        if (!placed.clip.isEmpty()) {
            context.pushClip(placed.clip);
        }
        context.drawShape(placed.shape, fill, stroke);
        if (!placed.clip.isEmpty()) {
            context.popClip();
        }
    }
    flushPendingStroke();
    context.popClip();
}

void VectorImage::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, DocumentProperty, document_);
    detail::snapshotProperties(*this, properties, PaletteProperty, TintProperty, StretchProperty);
}

} // namespace jewel
