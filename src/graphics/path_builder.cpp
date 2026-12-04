#include <jewel/graphics/detail/path_builder.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

#include "graphics/path_internal.hpp"

namespace jewel::detail {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kHalfPi = kPi * 0.5f;

// 椭圆上参数角对应的点；坐标系是 y 向下的屏幕空间，因此角度增大即顺时针。
Point ellipsePoint(Point center, Size radius, float rotation, float angle) noexcept {
    const float cosine = std::cos(rotation);
    const float sine = std::sin(rotation);
    const float x = radius.width * std::cos(angle);
    const float y = radius.height * std::sin(angle);
    return Point{center.x + cosine * x - sine * y, center.y + sine * x + cosine * y};
}

// 椭圆参数方程对角度的一阶导数，已乘上弧长的三次逼近系数。
Point ellipseTangent(Size radius, float rotation, float angle, float factor) noexcept {
    const float cosine = std::cos(rotation);
    const float sine = std::sin(rotation);
    const float x = -radius.width * std::sin(angle);
    const float y = radius.height * std::cos(angle);
    return Point{(cosine * x - sine * y) * factor, (sine * x + cosine * y) * factor};
}

// 把一段椭圆弧追加为若干三次曲线（每段不超过 90 度），并推进当前点。
void appendArc(std::vector<detail::PathSegment>& segments,
               Point& current,
               Point center,
               Size radius,
               float rotation,
               float startAngle,
               float sweep) {
    if (!(radius.width > 0.0f) || !(radius.height > 0.0f) || sweep == 0.0f) {
        return;
    }
    const int steps = (std::max)(1, static_cast<int>(std::ceil(std::abs(sweep) / kHalfPi)));
    const float step = sweep / static_cast<float>(steps);
        // 一段圆弧的控制点系数是 4/3 * tan(Δ/4)；带符号才能保证反向弧的控制点落在
        // 前进方向上，而不是把弧顶出去。
        const float factor = 4.0f / 3.0f * std::tan(step / 4.0f);
    float angle = startAngle;
    for (int index = 0; index < steps; ++index) {
        const float next = angle + step;
        const Point start = ellipsePoint(center, radius, rotation, angle);
        const Point tangentStart = ellipseTangent(radius, rotation, angle, factor);
        const Point end = ellipsePoint(center, radius, rotation, next);
        const Point tangentEnd = ellipseTangent(radius, rotation, next, factor);
        detail::PathSegment segment;
        segment.start = current;
        segment.control1 = Point{start.x + tangentStart.x, start.y + tangentStart.y};
        segment.end = end;
        segment.control2 = Point{end.x - tangentEnd.x, end.y - tangentEnd.y};
        segments.push_back(segment);
        current = segment.end;
        angle = next;
    }
}

} // namespace

// 构建器的全部可变状态；公开头只持有它的指针，命令表示因此不泄漏到 ABI。
class PathBuilder::Impl {
public:
    std::vector<detail::PathContour> contours;
    Point current;
    Point start;
    bool open = false;

    // 取得当前追加中的子路径；没有时按 `start` 新建一条（SVG：`Z` 之后的绘制命令
    // 从子路径起点继续）。
    std::vector<detail::PathSegment>& openContour() {
        if (!open) {
            contours.emplace_back();
            start = current;
            open = true;
        }
        return contours.back().segments;
    }
};

PathBuilder::PathBuilder() : impl_(std::make_unique<Impl>()) {}

PathBuilder::PathBuilder(const PathBuilder& other)
    : impl_(std::make_unique<Impl>(*other.impl_)) {}

PathBuilder::PathBuilder(PathBuilder&& other) noexcept : impl_(std::move(other.impl_)) {
    // 被移动的构建器仍可继续使用：给它一个空状态。
    if (impl_ == nullptr) {
        impl_ = std::make_unique<Impl>();
    }
    other.impl_ = std::make_unique<Impl>();
}

PathBuilder& PathBuilder::operator=(const PathBuilder& other) {
    if (this != &other) {
        impl_ = std::make_unique<Impl>(*other.impl_);
    }
    return *this;
}

PathBuilder& PathBuilder::operator=(PathBuilder&& other) noexcept {
    if (this != &other) {
        impl_ = std::move(other.impl_);
        if (impl_ == nullptr) {
            impl_ = std::make_unique<Impl>();
        }
        other.impl_ = std::make_unique<Impl>();
    }
    return *this;
}

PathBuilder::~PathBuilder() = default;

PathBuilder& PathBuilder::moveTo(Point point) {
    impl_->contours.emplace_back();
    impl_->current = point;
    impl_->start = point;
    impl_->open = true;
    return *this;
}

PathBuilder& PathBuilder::lineTo(Point point) {
    std::vector<detail::PathSegment>& segments = impl_->openContour();
    if (point == impl_->current) {
        return *this;
    }
    detail::PathSegment segment;
    segment.start = impl_->current;
    segment.end = point;
    segment.straight = true;
    segments.push_back(segment);
    impl_->current = point;
    return *this;
}

PathBuilder& PathBuilder::quadTo(Point control, Point end) {
    const Point from = impl_->current;
    // 二次升三次：控制点分别落在两边连线的 2/3 处。
    const Point control1{from.x + (control.x - from.x) * (2.0f / 3.0f),
                         from.y + (control.y - from.y) * (2.0f / 3.0f)};
    const Point control2{end.x + (control.x - end.x) * (2.0f / 3.0f),
                         end.y + (control.y - end.y) * (2.0f / 3.0f)};
    return cubicTo(control1, control2, end);
}

PathBuilder& PathBuilder::cubicTo(Point control1, Point control2, Point end) {
    std::vector<detail::PathSegment>& segments = impl_->openContour();
    detail::PathSegment segment;
    segment.start = impl_->current;
    segment.control1 = control1;
    segment.control2 = control2;
    segment.end = end;
    segments.push_back(segment);
    impl_->current = end;
    return *this;
}

PathBuilder& PathBuilder::arcTo(Size radius,
                                    float rotationRadians,
                                    bool largeArc,
                                    bool sweep,
                                    Point end) {
    const Point from = impl_->current;
    if (from == end) {
        // 与 SVG 一致：终点与当前点重合时整条命令被忽略。
        return *this;
    }
    Size radii{std::abs(radius.width), std::abs(radius.height)};
    if (!(radii.width > 0.0f) || !(radii.height > 0.0f)) {
        return lineTo(end);
    }
    impl_->openContour();

    // SVG 规范 F.6.5：先把弦旋转到椭圆坐标系，求圆心参数，再换算回世界坐标。
    const float cosine = std::cos(rotationRadians);
    const float sine = std::sin(rotationRadians);
    const float halfDx = (from.x - end.x) * 0.5f;
    const float halfDy = (from.y - end.y) * 0.5f;
    const float x1 = cosine * halfDx + sine * halfDy;
    const float y1 = -sine * halfDx + cosine * halfDy;

    // 半径不足以跨过弦长时按比例放大到刚好够用。
    const float lambda =
        (x1 * x1) / (radii.width * radii.width) + (y1 * y1) / (radii.height * radii.height);
    if (lambda > 1.0f) {
        const float scale = std::sqrt(lambda);
        radii.width *= scale;
        radii.height *= scale;
    }

    const float rx2 = radii.width * radii.width;
    const float ry2 = radii.height * radii.height;
    const float numerator = rx2 * ry2 - rx2 * y1 * y1 - ry2 * x1 * x1;
    const float denominator = rx2 * y1 * y1 + ry2 * x1 * x1;
    const float coefficient =
        (largeArc != sweep ? 1.0f : -1.0f) *
        std::sqrt((std::max)(0.0f, numerator / (denominator > 0.0f ? denominator : 1.0f)));
    const float centerX1 = coefficient * radii.width * y1 / radii.height;
    const float centerY1 = -coefficient * radii.height * x1 / radii.width;
    const Point center{cosine * centerX1 - sine * centerY1 + (from.x + end.x) * 0.5f,
                       sine * centerX1 + cosine * centerY1 + (from.y + end.y) * 0.5f};

    const float startAngle =
        std::atan2((y1 - centerY1) / radii.height, (x1 - centerX1) / radii.width);
    const float endAngle =
        std::atan2((-y1 - centerY1) / radii.height, (-x1 - centerX1) / radii.width);
    float deltaAngle = endAngle - startAngle;
    if (!sweep && deltaAngle > 0.0f) {
        deltaAngle -= 2.0f * kPi;
    } else if (sweep && deltaAngle < 0.0f) {
        deltaAngle += 2.0f * kPi;
    }

    std::vector<detail::PathSegment>& segments = impl_->contours.back().segments;
    appendArc(segments, impl_->current, center, radii, rotationRadians, startAngle, deltaAngle);
    return *this;
}

PathBuilder& PathBuilder::close() {
    if (!impl_->open) {
        return *this;
    }
    if (!impl_->contours.empty()) {
        impl_->contours.back().closed = true;
    }
    impl_->current = impl_->start;
    impl_->open = false;
    return *this;
}

PathBuilder& PathBuilder::addRect(Rect bounds) {
    if (bounds.isEmpty()) {
        return *this;
    }
    moveTo(Point{bounds.x, bounds.y});
    lineTo(Point{bounds.right(), bounds.y});
    lineTo(Point{bounds.right(), bounds.bottom()});
    lineTo(Point{bounds.x, bounds.bottom()});
    return close();
}

PathBuilder& PathBuilder::addRoundedRect(Rect bounds, CornerRadii radii) {
    if (bounds.isEmpty()) {
        return *this;
    }
    // 与 `BoxShape` 相同：半径不能超过一半短边，且四角按比例收缩。
    const float limit = (std::min)(bounds.width, bounds.height) * 0.5f;
    const auto clampRadius = [limit](float radius) {
        return (std::min)((std::max)(radius, 0.0f), limit);
    };
    const float topLeft = clampRadius(radii.topLeft);
    const float topRight = clampRadius(radii.topRight);
    const float bottomRight = clampRadius(radii.bottomRight);
    const float bottomLeft = clampRadius(radii.bottomLeft);
    if (topLeft == 0.0f && topRight == 0.0f && bottomRight == 0.0f && bottomLeft == 0.0f) {
        return addRect(bounds);
    }

    moveTo(Point{bounds.x + topLeft, bounds.y});
    lineTo(Point{bounds.right() - topRight, bounds.y});
    appendArc(impl_->contours.back().segments, impl_->current,
              Point{bounds.right() - topRight, bounds.y + topRight},
              Size{topRight, topRight}, 0.0f, -kHalfPi, kHalfPi);
    lineTo(Point{bounds.right(), bounds.bottom() - bottomRight});
    appendArc(impl_->contours.back().segments, impl_->current,
              Point{bounds.right() - bottomRight, bounds.bottom() - bottomRight},
              Size{bottomRight, bottomRight}, 0.0f, 0.0f, kHalfPi);
    lineTo(Point{bounds.x + bottomLeft, bounds.bottom()});
    appendArc(impl_->contours.back().segments, impl_->current,
              Point{bounds.x + bottomLeft, bounds.bottom() - bottomLeft},
              Size{bottomLeft, bottomLeft}, 0.0f, kHalfPi, kHalfPi);
    lineTo(Point{bounds.x, bounds.y + topLeft});
    appendArc(impl_->contours.back().segments, impl_->current,
              Point{bounds.x + topLeft, bounds.y + topLeft},
              Size{topLeft, topLeft}, 0.0f, kPi, kHalfPi);
    return close();
}

PathBuilder& PathBuilder::addEllipse(Rect bounds) {
    if (bounds.isEmpty()) {
        return *this;
    }
    const Point center{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
    const Size radius{bounds.width * 0.5f, bounds.height * 0.5f};
    moveTo(Point{bounds.right(), center.y});
    appendArc(impl_->contours.back().segments, impl_->current, center, radius, 0.0f, 0.0f,
              2.0f * kPi);
    return close();
}

Path PathBuilder::build(FillRule rule) const {
    return PathAccess::adopt(finishPath(impl_->contours, rule));
}

} // namespace jewel::detail
