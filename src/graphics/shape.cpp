#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/detail/path_builder.hpp>
#include <jewel/graphics/ellipse_shape.hpp>
#include <jewel/graphics/group_shape.hpp>
#include <jewel/graphics/path.hpp>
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

#include "graphics/path_internal.hpp"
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

    Path toPath() const override {
        // 平滑角是超椭圆，路径只有圆弧，因此这里按圆角矩形近似；解析渲染仍走
        // `sdRoundedBox`，只有必须转成路径的场景（布尔组合）才会看到这点差异。
        detail::PathBuilder builder;
        builder.addRoundedRect(bounds_, radii_);
        return builder.build();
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

    Path toPath() const override {
        detail::PathBuilder builder;
        builder.addEllipse(bounds_);
        return builder.build();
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

    Path toPath() const override {
        if (points_.empty()) {
            return Path{};
        }
        detail::PathBuilder builder;
        builder.moveTo(points_.front());
        for (std::size_t index = 1; index < points_.size(); ++index) {
            builder.lineTo(points_[index]);
        }
        builder.close();
        return builder.build(rule_);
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
        // 任何可逆仿射变换下符号都精确；幅值按保守因子缩放，保证不会高估。
        return base_.distance(inverse_.transformPoint(point)) * scale_;
    }

    Path toPath() const override { return base_.toPath().transformed(transform_); }

    const Shape& base() const noexcept { return base_; }

    const Transform2D& baseTransform() const noexcept { return transform_; }

private:
    Shape base_;
    Transform2D transform_;
    Transform2D inverse_;
    float scale_ = 1.0f;
    Rect bounds_;
};

// 任意矢量路径的命中与距离：几何由 `Path` 自己回答，因此与路径 SDF 烘焙共用同一份
// 扁平化结果，不会出现“画出来的形状”和“能点中的形状”两套。
class PathNode final : public detail::ShapeNode {
public:
    explicit PathNode(Path path) : path_(std::move(path)), bounds_(path_.bounds()) {}

    Rect bounds() const noexcept override { return bounds_; }

    float distance(Point point) const noexcept override { return path_.distance(point); }

    Path toPath() const override { return path_; }

    const Path& value() const noexcept { return path_; }

private:
    Path path_;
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
            // (a 且非 b) 或 (b 且非 a)
            return std::min(std::max(da, -db), std::max(db, -da));
        }
        return kInfinity;
    }

    // 布尔树没有闭式距离以外的表示，转成路径时对子形状的路径做布尔运算；结果按
    // 内容缓存，重复压平不会重算。
    Path toPath() const override { return booleanOp(a_.toPath(), b_.toPath(), op_); }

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

Shape ShapeAccess::wrap(std::shared_ptr<const ShapeNode> node) noexcept {
    if (node == nullptr) {
        return Shape{};
    }
    return Shape{std::move(node)};
}

} // namespace detail

Shape wrapPathShape(const Path& path) {
    if (path.isEmpty()) {
        return Shape{};
    }
    return detail::ShapeAccess::wrap(std::make_shared<PathNode>(path));
}

Rect Shape::bounds() const noexcept {
    return node_ != nullptr ? node_->bounds() : Rect{};
}

bool Shape::contains(Point point) const {
    return node_ != nullptr && node_->distance(point) < 0.0f;
}

float Shape::distance(Point point) const {
    return node_ != nullptr ? node_->distance(point) : kInfinity;
}

Path Shape::toPath() const {
    return node_ != nullptr ? node_->toPath() : Path{};
}

Shape Shape::transformed(const Transform2D& transform) const {
    if (node_ == nullptr || transform == Transform2D::identity()) {
        return *this;
    }
    const std::optional<Transform2D> inverse = transform.inverse();
    if (!inverse.has_value()) {
        // 退化变换把形状收缩为空，而不是在命中测试中产生无穷大。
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
    // `BoxShape` 只有"左/上内缩"一个位置入口，而负内缩按 0 处理（文档行为：负值表示
    // "不内缩"）。原点为负时因此会悄悄丢掉左/上那一段——`Rect{-10, 2, 40, 40}` 会画成
    // 从 0 开始的 30 宽。这里把负原点改写成一次平移：仍然是同一个解析圆角矩形，只是带上
    // 非恒等变换，`bounds()`、命中与距离都与传入的矩形一致。
    const float shiftX = std::min(bounds.x, 0.0f);
    const float shiftY = std::min(bounds.y, 0.0f);
    BoxShape box;
    box.size = {bounds.right() - shiftX, bounds.bottom() - shiftY};
    box.edgeInsets = {bounds.x - shiftX, bounds.y - shiftY, 0.0f, 0.0f};
    box.corners = corners;
    box.smoothing = smoothing;
    const Shape shape = static_cast<Shape>(box);
    if (shiftX != 0.0f || shiftY != 0.0f) {
        return shape.transformed(Transform2D::translation(Point{shiftX, shiftY}));
    }
    return shape;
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

// 所有转向一致时为凸多边形；GPU 路径只处理凸多边形。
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
    if (const auto* path = dynamic_cast<const PathNode*>(&node)) {
        // 任意路径没有闭式距离，交给距离场贴图；包围盒仍来自扁平化顶点。
        description.kind = RenderableShapeKind::Path;
        description.localBounds = path->bounds();
        description.transform = accumulated;
        description.path = path->value();
        return;
    }
    if (const auto* group = dynamic_cast<const GroupNode*>(&node)) {
        // 布尔组合没有闭式距离函数：转成路径后烘焙距离场。
        const Path path = group->toPath();
        if (path.isEmpty()) {
            description.kind = RenderableShapeKind::Empty;
            return;
        }
        description.kind = RenderableShapeKind::Path;
        description.localBounds = path.bounds();
        description.transform = accumulated;
        description.path = path;
        return;
    }
    if (const auto* transformed = dynamic_cast<const TransformedNode*>(&node)) {
        accumulated = transformed->baseTransform().then(accumulated);
        describeNode(*ShapeAccess::get(transformed->base()), description, accumulated);
        return;
    }
    // 未知节点只能如实报告不支持，而不是画错。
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
