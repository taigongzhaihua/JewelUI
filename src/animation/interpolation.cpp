#include <jewel/animation/interpolation.hpp>

#include <algorithm>
#include <vector>

#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>

namespace jewel::anim {

namespace {

// 结构不相容时的离散切换：进度过半才换，保证"同一进度只对应一个画刷"。
Brush snapTo(const Brush& from, const Brush& to, float progress) {
    return progress >= 0.5f ? to : from;
}

bool sameStopCount(const std::vector<GradientStop>& left, const std::vector<GradientStop>& right) {
    return left.size() == right.size();
}

std::vector<GradientStop> lerpStops(const std::vector<GradientStop>& from,
                                    const std::vector<GradientStop>& to,
                                    float progress) {
    std::vector<GradientStop> stops = from;
    for (std::size_t index = 0; index < stops.size(); ++index) {
        stops[index].offset = std::lerp(from[index].offset, to[index].offset, progress);
        stops[index].color = Lerp<Color>{}(from[index].color, to[index].color, progress);
    }
    return stops;
}

} // namespace

Brush Lerp<Brush>::operator()(const Brush& from, const Brush& to, float progress) const {
    if (from == to) {
        return from;
    }
    if (from.isNone() || to.isNone()) {
        return snapTo(from, to, progress);
    }
    const float opacity = std::lerp(from.opacity(), to.opacity(), progress);

    if (const SolidBrush* left = from.asSolid()) {
        if (const SolidBrush* right = to.asSolid()) {
            return static_cast<Brush>(SolidBrush{Lerp<Color>{}(left->color, right->color, progress)})
                .withOpacity(opacity);
        }
        return snapTo(from, to, progress);
    }
    if (const LinearGradientBrush* left = from.asLinearGradient()) {
        const LinearGradientBrush* right = to.asLinearGradient();
        if (right == nullptr || !sameStopCount(left->stops, right->stops)) {
            return snapTo(from, to, progress);
        }
        LinearGradientBrush shape = *left;
        shape.start = Lerp<Point>{}(left->start, right->start, progress);
        shape.end = Lerp<Point>{}(left->end, right->end, progress);
        shape.transform = Lerp<Transform2D>{}(left->transform, right->transform, progress);
        shape.stops = lerpStops(left->stops, right->stops, progress);
        return static_cast<Brush>(shape).withOpacity(opacity);
    }
    if (const RadialGradientBrush* left = from.asRadialGradient()) {
        const RadialGradientBrush* right = to.asRadialGradient();
        if (right == nullptr || !sameStopCount(left->stops, right->stops)) {
            return snapTo(from, to, progress);
        }
        RadialGradientBrush shape = *left;
        shape.center = Lerp<Point>{}(left->center, right->center, progress);
        shape.origin = Lerp<Point>{}(left->origin, right->origin, progress);
        shape.radius = Lerp<Size>{}(left->radius, right->radius, progress);
        shape.transform = Lerp<Transform2D>{}(left->transform, right->transform, progress);
        shape.stops = lerpStops(left->stops, right->stops, progress);
        return static_cast<Brush>(shape).withOpacity(opacity);
    }
    return snapTo(from, to, progress);
}

} // namespace jewel::anim
