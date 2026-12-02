#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/ellipse_shape.hpp>
#include <jewel/graphics/group_shape.hpp>
#include <jewel/graphics/polygon_shape.hpp>
#include <jewel/graphics/shape.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "graphics/sdf.hpp"
#include "graphics/shape_desc.hpp"
#include "graphics/shape_internal.hpp"

namespace jewel {

namespace {

constexpr float kInfinity = std::numeric_limits<float>::infinity();

Rect unionBounds(const Rect& a, const Rect& b) noexcept {
    if (a.width <= 0.0f || a.height <= 0.0f) {
        return b;
    }
    if (b.width <= 0.0f || b.height <= 0.0f) {
        return a;
    }
    const float left = std::min(a.x, b.x);
    const float top = std::min(a.y, b.y);
    const float right = std::max(a.right(), b.right());
    const float bottom = std::max(a.bottom(), b.bottom());
    return Rect{left, top, right - left, bottom - top};
}

Rect intersectBounds(const Rect& a, const Rect& b) noexcept {
    const float left = std::max(a.x, b.x);
    const float top = std::max(a.y, b.y);
    const float right = std::min(a.right(), b.right());
    const float bottom = std::min(a.bottom(), b.bottom());
    if (right <= left || bottom <= top) {
        return Rect{};
    }
    return Rect{left, top, right - left, bottom - top};
}

class BoxNode final : public detail::ShapeNode {
public:
    explicit BoxNode(const BoxShape& box)
        : bounds_(box.insetBounds()), radii_(box.corners), smoothing_(box.smoothing) {}

    Rect bounds() const noexcept override { return bounds_; }

    float distance(Point point) const noexcept override {
        return detail::sdRoundedBox(point, bounds_, radii_, smoothing_);
    }

    const Rect& boundsRect() const noexcept { return bounds_; }

    const CornerRadii& radii() const noexcept { return radii_; }

    const CornerSmoothing& smoothing() const noexcept { return smoothing_; }

private:
    Rect bounds_;
    CornerRadii radii_;
    CornerSmoothing smoothing_;
};

class EllipseNode final : public detail::ShapeNode {
public:
    explicit EllipseNode(Rect bounds) : bounds_(bounds) {}

    Rect bounds() const noexcept override { return bounds_; }

    float distance(Point point) const noexcept override {
        return detail::sdEllipse(point, bounds_);
    }

    const Rect& boundsRect() const noexcept { return bounds_; }

private:
    Rect bounds_;
};

class PolygonNode final : public detail::ShapeNode {
public:
    PolygonNode(std::vector<Point> points, FillRule rule)
        : points_(std::move(points)), rule_(rule) {
        float minX = points_.front().x;
        float maxX = minX;
        float minY = points_.front().y;
        float maxY = minY;
        for (const Point& point : points_) {
            minX = std::min(minX, point.x);
            maxX = std::max(maxX, point.x);
            minY = std::min(minY, point.y);
            maxY = std::max(maxY, point.y);
        }
        bounds_ = Rect{minX, minY, maxX - minX, maxY - minY};
    }

    Rect bounds() const noexcept override { return bounds_; }

    float distance(Point point) const noexcept override {
        return detail::sdPolygon(point, std::span<const Point>{points_}, rule_);
    }

    const std::vector<Point>& pointList() const noexcept { return points_; }

    const Rect& boundsRect() const noexcept { return bounds_; }

private:
    std::vector<Point> points_;
    FillRule rule_;
    Rect bounds_;
};

class TransformedNode final : public detail::ShapeNode {
public:
    TransformedNode(Shape base, const Transform2D& transform, const Transform2D& inverse)
        : base_(std::move(base)), transform_(transform), inverse_(inverse),
          scale_(detail::minScaleFactor(transform)) {
        bounds_ = transform.transformBounds(base_.bounds());
    }

    Rect bounds() const noexcept override { return bounds_; }

    float distance(Point point) const noexcept override {
        // The sign is exact under any invertible affine map; the magnitude is
        // scaled conservatively so it never overestimates.
        return base_.distance(inverse_.transformPoint(point)) * scale_;
    }

    const Shape& base() const noexcept { return base_; }

    const Transform2D& baseTransform() const noexcept { return transform_; }

private:
    Shape base_;
    Transform2D transform_;
    Transform2D inverse_;
    float scale_ = 1.0f;
    Rect bounds_;
};

class GroupNode final : public detail::ShapeNode {
public:
    GroupNode(Shape a, Shape b, BooleanOp op) : a_(std::move(a)), b_(std::move(b)), op_(op) {
        switch (op_) {
        case BooleanOp::Union:
        case BooleanOp::Exclude:
            bounds_ = unionBounds(a_.bounds(), b_.bounds());
            break;
        case BooleanOp::Intersect:
            bounds_ = intersectBounds(a_.bounds(), b_.bounds());
            break;
        case BooleanOp::Subtract:
            bounds_ = a_.bounds();
            break;
        }
    }

    Rect bounds() const noexcept override { return bounds_; }

    float distance(Point point) const noexcept override {
        const float da = a_.distance(point);
        const float db = b_.distance(point);
        switch (op_) {
        case BooleanOp::Union:
            return std::min(da, db);
        case BooleanOp::Intersect:
            return std::max(da, db);
        case BooleanOp::Subtract:
            return std::max(da, -db);
        case BooleanOp::Exclude:
            // (a and not b) or (b and not a)
            return std::min(std::max(da, -db), std::max(db, -da));
        }
        return kInfinity;
    }

private:
    Shape a_;
    Shape b_;
    BooleanOp op_;
    Rect bounds_;
};

} // namespace

namespace detail {

const ShapeNode* ShapeAccess::get(const Shape& shape) noexcept {
    return shape.node_.get();
}

} // namespace detail

Rect Shape::bounds() const noexcept {
    return node_ != nullptr ? node_->bounds() : Rect{};
}

bool Shape::contains(Point point) const {
    return node_ != nullptr && node_->distance(point) < 0.0f;
}

float Shape::distance(Point point) const {
    return node_ != nullptr ? node_->distance(point) : kInfinity;
}

Shape Shape::transformed(const Transform2D& transform) const {
    if (node_ == nullptr || transform == Transform2D::identity()) {
        return *this;
    }
    const std::optional<Transform2D> inverse = transform.inverse();
    if (!inverse.has_value()) {
        // A degenerate transform collapses the shape to nothing rather than
        // producing infinities in hit testing.
        return Shape{};
    }
    return Shape{std::make_shared<TransformedNode>(*this, transform, *inverse)};
}

Shape Shape::operator|(const Shape& other) const {
    if (node_ == nullptr) {
        return other;
    }
    if (other.node_ == nullptr) {
        return *this;
    }
    return Shape{std::make_shared<GroupNode>(*this, other, BooleanOp::Union)};
}

Shape Shape::operator&(const Shape& other) const {
    if (node_ == nullptr || other.node_ == nullptr) {
        return Shape{};
    }
    return Shape{std::make_shared<GroupNode>(*this, other, BooleanOp::Intersect)};
}

Shape Shape::operator-(const Shape& other) const {
    if (node_ == nullptr) {
        return Shape{};
    }
    if (other.node_ == nullptr) {
        return *this;
    }
    return Shape{std::make_shared<GroupNode>(*this, other, BooleanOp::Subtract)};
}

Shape Shape::operator^(const Shape& other) const {
    if (node_ == nullptr) {
        return other;
    }
    if (other.node_ == nullptr) {
        return *this;
    }
    return Shape{std::make_shared<GroupNode>(*this, other, BooleanOp::Exclude)};
}

Rect BoxShape::insetBounds() const noexcept {
    const float left = std::max(edgeInsets.left, 0.0f);
    const float top = std::max(edgeInsets.top, 0.0f);
    const float width = std::max(size.width - left - std::max(edgeInsets.right, 0.0f), 0.0f);
    const float height = std::max(size.height - top - std::max(edgeInsets.bottom, 0.0f), 0.0f);
    return Rect{left, top, width, height};
}

BoxShape::operator Shape() const {
    if (insetBounds().width <= 0.0f || insetBounds().height <= 0.0f) {
        return Shape{};
    }
    return Shape{std::make_shared<BoxNode>(*this)};
}

Shape rectShape(Rect bounds, CornerRadii corners, CornerSmoothing smoothing) {
    if (bounds.isEmpty()) {
        return Shape{};
    }
    BoxShape box;
    box.size = {bounds.right(), bounds.bottom()};
    box.edgeInsets = {bounds.x, bounds.y, 0.0f, 0.0f};
    box.corners = corners;
    box.smoothing = smoothing;
    return static_cast<Shape>(box);
}

EllipseShape::operator Shape() const {
    if (bounds.width <= 0.0f || bounds.height <= 0.0f) {
        return Shape{};
    }
    return Shape{std::make_shared<EllipseNode>(bounds)};
}

PolygonShape::operator Shape() const {
    if (points.size() < 3) {
        return Shape{};
    }
    return Shape{std::make_shared<PolygonNode>(points, fillRule)};
}

GroupShape::operator Shape() const {
    switch (op) {
    case BooleanOp::Union:
        return a | b;
    case BooleanOp::Intersect:
        return a & b;
    case BooleanOp::Subtract:
        return a - b;
    case BooleanOp::Exclude:
        return a ^ b;
    }
    return Shape{};
}

namespace detail {

namespace {

/// True when every turn goes the same way; the GPU path only handles convex
/// polygons.
bool isConvex(std::span<const Point> points) noexcept {
    const std::size_t count = points.size();
    int sign = 0;
    for (std::size_t index = 0; index < count; ++index) {
        const Point& a = points[index];
        const Point& b = points[(index + 1) % count];
        const Point& c = points[(index + 2) % count];
        const float cross = (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x);
        if (cross == 0.0f) {
            continue;
        }
        const int current = cross > 0.0f ? 1 : -1;
        if (sign == 0) {
            sign = current;
        } else if (sign != current) {
            return false;
        }
    }
    return true;
}

void describeNode(const ShapeNode& node, ShapeDescription& description, Transform2D& accumulated) {
    if (const auto* box = dynamic_cast<const BoxNode*>(&node)) {
        description.kind = RenderableShapeKind::Box;
        description.localBounds = box->boundsRect();
        description.radii = box->radii();
        description.smoothing = box->smoothing();
        description.transform = accumulated;
        return;
    }
    if (const auto* ellipse = dynamic_cast<const EllipseNode*>(&node)) {
        description.kind = RenderableShapeKind::Ellipse;
        description.localBounds = ellipse->boundsRect();
        description.transform = accumulated;
        return;
    }
    if (const auto* polygon = dynamic_cast<const PolygonNode*>(&node)) {
        const std::vector<Point>& points = polygon->pointList();
        description.localBounds = polygon->boundsRect();
        description.transform = accumulated;
        description.kind = points.size() <= kMaxPolygonEdges && isConvex(points)
                               ? RenderableShapeKind::ConvexPolygon
                               : RenderableShapeKind::Unsupported;
        if (description.kind == RenderableShapeKind::ConvexPolygon) {
            description.points = points;
        }
        return;
    }
    if (const auto* transformed = dynamic_cast<const TransformedNode*>(&node)) {
        accumulated = transformed->baseTransform().then(accumulated);
        describeNode(*ShapeAccess::get(transformed->base()), description, accumulated);
        return;
    }
    // Group nodes and anything unknown need the path/SDF-texture route.
    description.kind = RenderableShapeKind::Unsupported;
}

} // namespace

ShapeDescription describeShape(const Shape& shape) {
    ShapeDescription description;
    const ShapeNode* node = ShapeAccess::get(shape);
    if (node == nullptr) {
        description.kind = RenderableShapeKind::Empty;
        return description;
    }
    Transform2D accumulated = Transform2D::identity();
    describeNode(*node, description, accumulated);
    if (!description.transform.isInvertible()) {
        description = ShapeDescription{};
        return description;
    }
    return description;
}

} // namespace detail

} // namespace jewel
