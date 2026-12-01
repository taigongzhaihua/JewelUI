#include <render/api/scene_builder.hpp>

#include "graphics/shape_desc.hpp"

#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace jewel::render {

namespace {

/// Device pixels of fringe the quad adds around the shape so anti-aliased edges
/// are never clipped by the geometry.
constexpr float kAaPaddingPixels = 2.0f;

/// Keeps unused polygon half planes out of the maximum in the fragment shader.
constexpr float kUnusedEdgeOffset = 1e20f;

bool intersects(const Rect& a, const Rect& b) noexcept {
    return a.x < b.right() && b.x < a.right() && a.y < b.bottom() && b.y < a.bottom();
}

/// Samples normalised stops at `t` with clamped spread.
jewel::Color sampleStops(const std::vector<jewel::GradientStop>& stops, float t) {
    if (stops.empty()) {
        return jewel::Color{};
    }
    if (t <= stops.front().offset) {
        return stops.front().color;
    }
    for (std::size_t index = 1; index < stops.size(); ++index) {
        const jewel::GradientStop& next = stops[index];
        if (t <= next.offset) {
            const jewel::GradientStop& previous = stops[index - 1];
            const float span = next.offset - previous.offset;
            const float amount = span > 1e-6f ? (t - previous.offset) / span : 1.0f;
            return jewel::Color{
                previous.color.r + (next.color.r - previous.color.r) * amount,
                previous.color.g + (next.color.g - previous.color.g) * amount,
                previous.color.b + (next.color.b - previous.color.b) * amount,
                previous.color.a + (next.color.a - previous.color.a) * amount,
            };
        }
    }
    return stops.back().color;
}

/// Fills the four stop slots, keeping short gradients exact and resampling long
/// ones. Returns the number of active slots.
std::uint32_t fillStops(const std::vector<jewel::GradientStop>& stops, InstanceData& instance) {
    const auto write = [&instance](std::uint32_t slot, float offset, const jewel::Color& color) {
        instance.stopOffsets[slot] = offset;
        instance.stopColors[slot][0] = color.r;
        instance.stopColors[slot][1] = color.g;
        instance.stopColors[slot][2] = color.b;
        instance.stopColors[slot][3] = color.a;
    };

    if (stops.empty()) {
        write(0, 0.0f, jewel::Color{});
        return 1;
    }
    if (stops.size() <= kMaxGradientStops) {
        for (std::size_t index = 0; index < stops.size(); ++index) {
            write(static_cast<std::uint32_t>(index), stops[index].offset, stops[index].color);
        }
        return static_cast<std::uint32_t>(stops.size());
    }
    for (std::uint32_t slot = 0; slot < kMaxGradientStops; ++slot) {
        const float t = static_cast<float>(slot) / static_cast<float>(kMaxGradientStops - 1);
        write(slot, t, sampleStops(stops, t));
    }
    return kMaxGradientStops;
}

void clearEdges(float (&edges)[kMaxPolygonEdges][4]) {
    for (std::uint32_t index = 0; index < kMaxPolygonEdges; ++index) {
        edges[index][0] = 0.0f;
        edges[index][1] = 0.0f;
        edges[index][2] = kUnusedEdgeOffset;
        edges[index][3] = 0.0f;
    }
}

/// Outward half planes of a convex polygon, winding agnostic.
void fillEdges(const std::vector<jewel::Point>& points, float (&edges)[kMaxPolygonEdges][4]) {
    clearEdges(edges);
    if (points.size() < 3) {
        return;
    }

    jewel::Point centroid{};
    for (const jewel::Point& point : points) {
        centroid.x += point.x;
        centroid.y += point.y;
    }
    centroid.x /= static_cast<float>(points.size());
    centroid.y /= static_cast<float>(points.size());

    const std::size_t count = std::min<std::size_t>(points.size(), kMaxPolygonEdges);
    for (std::size_t index = 0; index < count; ++index) {
        const jewel::Point& from = points[index];
        const jewel::Point& to = points[(index + 1) % points.size()];
        const float dx = to.x - from.x;
        const float dy = to.y - from.y;
        const float length = std::sqrt(dx * dx + dy * dy);
        if (length <= 1e-6f) {
            continue;
        }
        // Perpendicular, then flipped so the centroid (always inside a convex
        // polygon) is behind the plane.
        float nx = -dy / length;
        float ny = dx / length;
        if (nx * (centroid.x - from.x) + ny * (centroid.y - from.y) > 0.0f) {
            nx = -nx;
            ny = -ny;
        }
        edges[index][0] = nx;
        edges[index][1] = ny;
        edges[index][2] = nx * from.x + ny * from.y;
        edges[index][3] = 0.0f;
    }
}

/// First stop of a gradient, used when the brush has to degrade to a solid.
jewel::Color firstStopColor(const jewel::Brush& brush) {
    if (const jewel::LinearGradientBrush* linear = brush.asLinearGradient();
        linear != nullptr && !linear->stops.empty()) {
        return linear->stops.front().color;
    }
    if (const jewel::RadialGradientBrush* radial = brush.asRadialGradient();
        radial != nullptr && !radial->stops.empty()) {
        return radial->stops.front().color;
    }
    return jewel::Color{};
}

} // namespace

std::int32_t pixelCeil(float dip, float dpiScale) noexcept {
    return static_cast<std::int32_t>(std::ceil(dip * dpiScale));
}

std::int32_t pixelFloor(float dip, float dpiScale) noexcept {
    return static_cast<std::int32_t>(std::floor(dip * dpiScale));
}

BuiltScene buildScene(const SceneSnapshot& scene) {
    BuiltScene built;
    built.stats.submitted = static_cast<std::uint32_t>(scene.items.size());

    const float dpiScale = scene.dpiScale > 0.0f ? scene.dpiScale : 1.0f;
    const jewel::Rect viewport{0.0f, 0.0f, scene.viewport.width, scene.viewport.height};
    const std::int32_t targetRight = pixelCeil(viewport.right(), dpiScale);
    const std::int32_t targetBottom = pixelCeil(viewport.bottom(), dpiScale);
    const float padding = kAaPaddingPixels / dpiScale;

    built.instances.reserve(scene.items.size());
    built.batches.reserve(8);

    for (const ShapeItem& item : scene.items) {
        const jewel::detail::ShapeDescription description =
            jewel::detail::describeShape(item.shape);
        if (description.kind == jewel::detail::RenderableShapeKind::Empty ||
            description.kind == jewel::detail::RenderableShapeKind::Unsupported) {
            ++built.stats.dropped;
            continue;
        }
        if (item.brush.isNone()) {
            ++built.stats.dropped;
            continue;
        }

        SdfKind sdfKind = SdfKind::Box;
        switch (description.kind) {
        case jewel::detail::RenderableShapeKind::Box:
            sdfKind = SdfKind::Box;
            break;
        case jewel::detail::RenderableShapeKind::Ellipse:
            sdfKind = SdfKind::Ellipse;
            break;
        case jewel::detail::RenderableShapeKind::ConvexPolygon:
            sdfKind = SdfKind::ConvexPolygon;
            break;
        default:
            ++built.stats.dropped;
            continue;
        }

        const jewel::Transform2D combined = description.transform.then(item.transform);
        if (!combined.isInvertible()) {
            ++built.stats.dropped;
            continue;
        }

        jewel::Rect bounds = combined.transformBounds(description.localBounds);
        bounds = jewel::Rect{bounds.x - padding, bounds.y - padding, bounds.width + 2.0f * padding,
                             bounds.height + 2.0f * padding};
        if (!intersects(bounds, viewport)) {
            ++built.stats.dropped;
            continue;
        }

        const float opacity = std::clamp(item.opacity * item.brush.opacity(), 0.0f, 1.0f);
        if (opacity <= 0.0f) {
            ++built.stats.dropped;
            continue;
        }

        BatchKey key;
        key.sdfKind = sdfKind;
        if (item.clip.has_value()) {
            const std::int32_t left = std::max(pixelFloor(item.clip->x, dpiScale), 0);
            const std::int32_t top = std::max(pixelFloor(item.clip->y, dpiScale), 0);
            const std::int32_t right =
                std::min(pixelCeil(item.clip->right(), dpiScale), targetRight);
            const std::int32_t bottom =
                std::min(pixelCeil(item.clip->bottom(), dpiScale), targetBottom);
            if (right <= left || bottom <= top) {
                ++built.stats.dropped;
                continue;
            }
            // A clip covering the whole target costs nothing, so it must not break
            // the batch.
            if (left > 0 || top > 0 || right < targetRight || bottom < targetBottom) {
                key.clipped = true;
                key.left = left;
                key.top = top;
                key.right = right;
                key.bottom = bottom;
                ++built.stats.clipped;
            }
        }

        InstanceData instance{};
        instance.localBounds[0] = description.localBounds.x;
        instance.localBounds[1] = description.localBounds.y;
        instance.localBounds[2] = description.localBounds.width;
        instance.localBounds[3] = description.localBounds.height;

        instance.radii[0] = description.radii.topLeft;
        instance.radii[1] = description.radii.topRight;
        instance.radii[2] = description.radii.bottomRight;
        instance.radii[3] = description.radii.bottomLeft;

        instance.smoothing[0] = description.smoothing.topLeft;
        instance.smoothing[1] = description.smoothing.topRight;
        instance.smoothing[2] = description.smoothing.bottomRight;
        instance.smoothing[3] = description.smoothing.bottomLeft;

        instance.transform[0] = combined.m11;
        instance.transform[1] = combined.m12;
        instance.transform[2] = combined.m21;
        instance.transform[3] = combined.m22;
        instance.translation[0] = combined.dx;
        instance.translation[1] = combined.dy;
        instance.translation[2] = opacity;
        instance.translation[3] = 0.0f;

        if (sdfKind == SdfKind::ConvexPolygon) {
            fillEdges(description.points, instance.edges);
        } else {
            clearEdges(instance.edges);
        }

        jewel::Color solid{1.0f, 1.0f, 1.0f, 1.0f};
        float spread = 0.0f;
        std::uint32_t stopCount = 1;

        switch (item.brush.type()) {
        case jewel::BrushType::Solid: {
            if (const jewel::SolidBrush* brush = item.brush.asSolid(); brush != nullptr) {
                solid = brush->color;
            }
            key.materialKind = MaterialKind::Solid;
            break;
        }
        case jewel::BrushType::Linear: {
            const jewel::LinearGradientBrush* linear = item.brush.asLinearGradient();
            // The brush transform maps gradient space; without an inverse in the
            // shader a transformed brush degrades to its first stop rather than
            // painting the wrong colour.
            if (linear == nullptr || linear->transform != jewel::Transform2D::identity()) {
                solid = firstStopColor(item.brush);
                key.materialKind = MaterialKind::Solid;
                break;
            }
            stopCount = fillStops(linear->stops, instance);
            spread = static_cast<float>(linear->spread);
            instance.axis[0] = linear->start.x;
            instance.axis[1] = linear->start.y;
            instance.axis[2] = linear->end.x;
            instance.axis[3] = linear->end.y;
            instance.extra[0] = linear->start.x;
            instance.extra[1] = linear->start.y;
            key.materialKind = MaterialKind::Linear;
            break;
        }
        case jewel::BrushType::Radial: {
            const jewel::RadialGradientBrush* radial = item.brush.asRadialGradient();
            if (radial == nullptr || radial->transform != jewel::Transform2D::identity()) {
                solid = firstStopColor(item.brush);
                key.materialKind = MaterialKind::Solid;
                break;
            }
            stopCount = fillStops(radial->stops, instance);
            spread = static_cast<float>(radial->spread);
            instance.axis[0] = radial->center.x;
            instance.axis[1] = radial->center.y;
            instance.axis[2] = radial->radius.width;
            instance.axis[3] = radial->radius.height;
            instance.extra[0] = radial->origin.x;
            instance.extra[1] = radial->origin.y;
            key.materialKind = MaterialKind::Radial;
            break;
        }
        default:
            // Sweep, image and background brushes need resources the pipeline
            // does not bind yet.
            ++built.stats.dropped;
            continue;
        }

        if (key.materialKind == MaterialKind::Solid) {
            stopCount = 1;
            spread = 0.0f;
            instance.stopOffsets[0] = 0.0f;
            instance.stopColors[0][0] = solid.r;
            instance.stopColors[0][1] = solid.g;
            instance.stopColors[0][2] = solid.b;
            instance.stopColors[0][3] = solid.a;
        }
        instance.extra[2] = spread;
        instance.extra[3] = static_cast<float>(stopCount);

        const std::uint32_t instanceIndex = static_cast<std::uint32_t>(built.instances.size());
        built.instances.push_back(instance);
        ++built.stats.drawn;

        if (!built.batches.empty() && built.batches.back().key == key) {
            ++built.batches.back().instanceCount;
        } else {
            DrawBatch batch;
            batch.key = key;
            batch.firstInstance = instanceIndex;
            batch.instanceCount = 1;
            built.batches.push_back(batch);
        }
    }

    return built;
}

} // namespace jewel::render
