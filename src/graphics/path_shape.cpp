#include <jewel/graphics/detail/path_builder.hpp>
#include <jewel/graphics/path_shape.hpp>

#include <cmath>
#include <numbers>
#include <type_traits>

namespace jewel {

namespace {

void appendSegment(detail::PathBuilder& builder, const LineSegment& segment) {
    builder.lineTo(segment.point);
}

void appendSegment(detail::PathBuilder& builder, const PolyLineSegment& segment) {
    for (const Point& point : segment.points) {
        builder.lineTo(point);
    }
}

void appendSegment(detail::PathBuilder& builder, const QuadraticBezierSegment& segment) {
    builder.quadTo(segment.control, segment.point);
}

void appendSegment(detail::PathBuilder& builder, const PolyQuadraticBezierSegment& segment) {
    for (std::size_t index = 0; index + 1 < segment.points.size(); index += 2) {
        builder.quadTo(segment.points[index], segment.points[index + 1]);
    }
}

void appendSegment(detail::PathBuilder& builder, const BezierSegment& segment) {
    builder.cubicTo(segment.control1, segment.control2, segment.point);
}

void appendSegment(detail::PathBuilder& builder, const PolyBezierSegment& segment) {
    for (std::size_t index = 0; index + 2 < segment.points.size(); index += 3) {
        builder.cubicTo(segment.points[index], segment.points[index + 1],
                        segment.points[index + 2]);
    }
}

void appendSegment(detail::PathBuilder& builder, const ArcSegment& segment) {
    // 公开模型用度（与 WPF 一致），构建器用弧度。
    const float radians = segment.rotationAngle * std::numbers::pi_v<float> / 180.0f;
    builder.arcTo(segment.size, radians, segment.isLargeArc,
                  segment.sweepDirection == SweepDirection::Clockwise, segment.point);
}

} // namespace

bool PathShape::isEmpty() const noexcept {
    for (const PathFigure& figure : figures) {
        if (!figure.segments.empty()) {
            return false;
        }
    }
    return true;
}

Path PathShape::toPath() const {
    if (isEmpty()) {
        return Path{};
    }
    detail::PathBuilder builder;
    for (const PathFigure& figure : figures) {
        builder.moveTo(figure.startPoint);
        for (const PathSegment& segment : figure.segments) {
            std::visit([&builder](const auto& value) { appendSegment(builder, value); }, segment);
        }
        if (figure.isClosed) {
            builder.close();
        }
    }
    return builder.build(fillRule);
}

PathShape::operator Shape() const {
    return static_cast<Shape>(toPath());
}

} // namespace jewel
