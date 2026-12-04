#include <jewel/graphics/path.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "graphics/path_internal.hpp"

namespace jewel {

namespace {

constexpr float kInfinity = std::numeric_limits<float>::infinity();

// 与 `brush.cpp` 相同的混合器；路径哈希只需一致，不需要与画刷共享实现。
constexpr std::size_t kHashSeed = 0x9E3779B97F4A7C15ull;

void hashCombine(std::size_t& seed, std::size_t value) noexcept {
    seed ^= value + kHashSeed + (seed << 6) + (seed >> 2);
}

void hashCombine(std::size_t& seed, float value) noexcept {
    hashCombine(seed, std::hash<float>{}(value));
}

void hashCombine(std::size_t& seed, Point point) noexcept {
    hashCombine(seed, point.x);
    hashCombine(seed, point.y);
}

float pointDistance(Point a, Point b) noexcept {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    return std::sqrt(dx * dx + dy * dy);
}

// 点到线段的距离；退化线段退化为点到点。
float segmentDistance(Point point, Point a, Point b) noexcept {
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float lengthSquared = dx * dx + dy * dy;
    if (!(lengthSquared > 0.0f)) {
        return pointDistance(point, a);
    }
    const float t = std::clamp(((point.x - a.x) * dx + (point.y - a.y) * dy) / lengthSquared,
                               0.0f, 1.0f);
    return pointDistance(point, Point{a.x + t * dx, a.y + t * dy});
}

// 三点转向：正值表示 point 在 a->b 的左侧。
float cross(Point a, Point b, Point point) noexcept {
    return (b.x - a.x) * (point.y - a.y) - (point.x - a.x) * (b.y - a.y);
}

// 遍历闭合轮廓上的全部边；`body(from, to)` 收到每一对相邻顶点（含收尾的那一段）。
//
// 单独抽出来是为了避开 `(index + 1) % size`：整数取模在逐边内层循环里是实打实的
// 除法，千级顶点 × 每次指针查询会明显拖慢命中测试。
template <typename Body>
void forEachEdge(const std::vector<Point>& points, Body&& body) {
    const std::size_t count = points.size();
    if (count < 2) {
        return;
    }
    for (std::size_t index = 0; index + 1 < count; ++index) {
        body(points[index], points[index + 1]);
    }
    body(points[count - 1], points[0]);
}

// 按填充规则统计穿过点右侧的射线。所有子路径都按闭合处理，与 SVG 的填充一致：
// 开放子路径在填充时也要被隐式闭合。
bool insideContours(const std::vector<detail::PathContour>& contours,
                    Point point,
                    FillRule rule) noexcept {
    int winding = 0;
    int crossings = 0;
    for (const detail::PathContour& contour : contours) {
        forEachEdge(contour.points, [&](const Point& a, const Point& b) {
            if (a.y == b.y) {
                return;
            }
            // 半开区间抬高复检：恰好落在顶点上的射线只算一次。
            const bool upward = b.y > a.y;
            if ((upward && !(point.y >= a.y && point.y < b.y)) ||
                (!upward && !(point.y >= b.y && point.y < a.y))) {
                return;
            }
            const float t = (point.y - a.y) / (b.y - a.y);
            const float x = a.x + t * (b.x - a.x);
            if (!(x > point.x)) {
                return;
            }
            ++crossings;
            winding += upward ? 1 : -1;
        });
    }
    return rule == FillRule::EvenOdd ? (crossings % 2) != 0 : winding != 0;
}

// 到最近轮廓的绝对距离；所有子路径按闭合处理，与 `insideContours` 保持同一几何。
float boundaryDistance(const std::vector<detail::PathContour>& contours, Point point) noexcept {
    float best = kInfinity;
    for (const detail::PathContour& contour : contours) {
        forEachEdge(contour.points,
                    [&](const Point& a, const Point& b) {
                        best = std::min(best, segmentDistance(point, a, b));
                    });
    }
    return best;
}

Rect contourBounds(const std::vector<detail::PathContour>& contours) noexcept {
    float minX = kInfinity;
    float minY = kInfinity;
    float maxX = -kInfinity;
    float maxY = -kInfinity;
    for (const detail::PathContour& contour : contours) {
        for (const Point& point : contour.points) {
            minX = std::min(minX, point.x);
            minY = std::min(minY, point.y);
            maxX = std::max(maxX, point.x);
            maxY = std::max(maxY, point.y);
        }
    }
    if (!(maxX >= minX) || !(maxY >= minY)) {
        return Rect{};
    }
    // 一条直线也保留它自己的包围盒：它没有面积，但仍是路径的一部分（描边要用）。
    return Rect{minX, minY, maxX - minX, maxY - minY};
}

} // namespace

namespace detail {

const PathData* PathAccess::get(const Path& path) noexcept {
    return path.data_.get();
}

Path PathAccess::adopt(std::shared_ptr<const PathData> data) noexcept {
    return Path{std::move(data)};
}

std::shared_ptr<const PathData> finishPath(std::vector<PathContour> contours, FillRule rule) {
    // 规范化：逐条扁平化并丢掉点数不足的子路径。零长度段由
    // `appendFlattenedSegment` 就地丢弃。
    std::vector<PathContour> kept;
    kept.reserve(contours.size());
    for (PathContour& contour : contours) {
        contour.points.clear();
        if (contour.segments.empty()) {
            continue;
        }
        contour.points.push_back(contour.segments.front().start);
        for (const PathSegment& segment : contour.segments) {
            appendFlattenedSegment(contour.points, segment);
        }
        // 闭合子路径的最后一个顶点若与起点重合，去掉它：首尾不重复存储。
        if (contour.points.size() >= 2 &&
            pointDistance(contour.points.front(), contour.points.back()) == 0.0f) {
            contour.points.pop_back();
        }
        if (contour.points.size() < 2) {
            continue;
        }
        kept.push_back(std::move(contour));
    }
    if (kept.empty()) {
        return nullptr;
    }

    auto data = std::make_shared<PathData>();
    data->rule = rule;
    data->bounds = contourBounds(kept);
    data->contours = std::move(kept);

    std::size_t hash = static_cast<std::size_t>(rule);
    for (const PathContour& contour : data->contours) {
        hashCombine(hash, static_cast<std::size_t>(contour.closed ? 1u : 0u));
        hashCombine(hash, contour.segments.size());
        for (const PathSegment& segment : contour.segments) {
            hashCombine(hash, static_cast<std::size_t>(segment.straight ? 1u : 0u));
            hashCombine(hash, segment.start);
            if (!segment.straight) {
                hashCombine(hash, segment.control1);
                hashCombine(hash, segment.control2);
            }
            hashCombine(hash, segment.end);
        }
    }
    data->hash = hash;
    return data;
}

void appendFlattenedSegment(std::vector<Point>& points, const PathSegment& segment) {
    if (segment.straight) {
        if (points.empty() || pointDistance(points.back(), segment.end) > 0.0f) {
            points.push_back(segment.end);
        }
        return;
    }

    // 自适应细分：控制点离弦足够近时直接收弦，否则对半递归。深度上限保证病态
    // 控制点也不会无穷细分。
    constexpr int kMaxDepth = 14;
    const auto flatten = [&points](const PathSegment& cubic, int depth, auto&& self) -> void {
        const Point& p0 = cubic.start;
        const Point& p1 = cubic.control1;
        const Point& p2 = cubic.control2;
        const Point& p3 = cubic.end;
        // 与弦的偏差上界；弦退化时改用控制点到起点的距离。
        const float chord = pointDistance(p0, p3);
        const float deviation = chord > 0.0f
                                    ? (std::abs(cross(p0, p3, p1)) + std::abs(cross(p0, p3, p2))) /
                                          chord
                                    : pointDistance(p0, p1) + pointDistance(p0, p2);
        if (depth >= kMaxDepth || deviation <= kPathFlattenTolerance) {
            if (pointDistance(points.back(), p3) > 0.0f) {
                points.push_back(p3);
            }
            return;
        }
        const Point p01{(p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f};
        const Point p12{(p1.x + p2.x) * 0.5f, (p1.y + p2.y) * 0.5f};
        const Point p23{(p2.x + p3.x) * 0.5f, (p2.y + p3.y) * 0.5f};
        const Point p012{(p01.x + p12.x) * 0.5f, (p01.y + p12.y) * 0.5f};
        const Point p123{(p12.x + p23.x) * 0.5f, (p12.y + p23.y) * 0.5f};
        const Point middle{(p012.x + p123.x) * 0.5f, (p012.y + p123.y) * 0.5f};
        self(PathSegment{p0, p01, p012, middle, false}, depth + 1, self);
        self(PathSegment{middle, p123, p23, p3, false}, depth + 1, self);
    };
    flatten(segment, 0, flatten);
}

} // namespace detail

Rect Path::bounds() const noexcept {
    return data_ != nullptr ? data_->bounds : Rect{};
}

FillRule Path::fillRule() const noexcept {
    return data_ != nullptr ? data_->rule : FillRule::NonZero;
}

bool Path::contains(Point point) const noexcept {
    return contains(point, fillRule());
}

bool Path::contains(Point point, FillRule rule) const noexcept {
    if (data_ == nullptr || !data_->bounds.contains(point)) {
        // 包围盒之外必然在外部，省掉逐边遍历。
        return false;
    }
    return insideContours(data_->contours, point, rule);
}

float Path::distance(Point point) const noexcept {
    if (data_ == nullptr) {
        return kInfinity;
    }
    const float boundary = boundaryDistance(data_->contours, point);
    if (!(boundary < kInfinity)) {
        return kInfinity;
    }
    return insideContours(data_->contours, point, data_->rule) ? -boundary : boundary;
}

Path Path::transformed(const Transform2D& transform) const {
    if (data_ == nullptr || transform == Transform2D::identity()) {
        return *this;
    }
    if (!transform.isInvertible()) {
        // 与 `Shape::transformed` 一致：退化变换收缩为空路径。
        return Path{};
    }
    std::vector<detail::PathContour> contours = data_->contours;
    for (detail::PathContour& contour : contours) {
        for (detail::PathSegment& segment : contour.segments) {
            segment.start = transform.transformPoint(segment.start);
            segment.control1 = transform.transformPoint(segment.control1);
            segment.control2 = transform.transformPoint(segment.control2);
            segment.end = transform.transformPoint(segment.end);
        }
        contour.points.clear();
    }
    return detail::PathAccess::adopt(detail::finishPath(std::move(contours), data_->rule));
}

std::size_t Path::subpathCount() const noexcept {
    return data_ != nullptr ? data_->contours.size() : 0;
}

std::span<const Point> Path::subpath(std::size_t index) const noexcept {
    if (data_ == nullptr || index >= data_->contours.size()) {
        return {};
    }
    return data_->contours[index].points;
}

bool Path::isSubpathClosed(std::size_t index) const noexcept {
    return data_ != nullptr && index < data_->contours.size() && data_->contours[index].closed;
}

Path::operator Shape() const {
    return wrapPathShape(*this);
}

std::size_t Path::hash() const noexcept {
    return data_ != nullptr ? data_->hash : 0;
}

bool operator==(const Path& lhs, const Path& rhs) noexcept {
    if (lhs.data_ == rhs.data_) {
        return true;
    }
    if (lhs.data_ == nullptr || rhs.data_ == nullptr) {
        return false;
    }
    const detail::PathData& a = *lhs.data_;
    const detail::PathData& b = *rhs.data_;
    if (a.rule != b.rule || a.contours.size() != b.contours.size()) {
        return false;
    }
    for (std::size_t index = 0; index < a.contours.size(); ++index) {
        const detail::PathContour& left = a.contours[index];
        const detail::PathContour& right = b.contours[index];
        if (left.closed != right.closed || left.segments != right.segments) {
            return false;
        }
    }
    return true;
}

} // namespace jewel
