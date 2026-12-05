#include "ui/hit_test.hpp"

#include <jewel/ui/control.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>

#include "ui/input_internal.hpp"

namespace jewel {

namespace {

// 把 `widget` 父空间中的点转换到自身空间，并按变换原点撤销渲染变换。
// 变换不可逆时返回空。
std::optional<Point> toLocal(const Widget& widget, Point point) {
    const Transform2D transform = widget.transform();
    if (transform == Transform2D::identity()) {
        return point;
    }
    const Transform2D effective =
        Transform2D::around(widget.transformOrigin().resolve(widget.localBounds()), transform);
    const std::optional<Transform2D> inverse = effective.inverse();
    if (!inverse.has_value()) {
        return std::nullopt;
    }
    return inverse->transformPoint(point);
}

// 点到矩形的有符号距离：内部为负、外部为正。没有自定义形状时，容差命中就靠它。
float distanceToBounds(Rect bounds, Point point) noexcept {
    const float halfWidth = bounds.width * 0.5f;
    const float halfHeight = bounds.height * 0.5f;
    const float dx = std::abs(point.x - (bounds.x + halfWidth)) - halfWidth;
    const float dy = std::abs(point.y - (bounds.y + halfHeight)) - halfHeight;
    const float outsideX = (std::max)(dx, 0.0f);
    const float outsideY = (std::max)(dy, 0.0f);
    return std::sqrt(outsideX * outsideX + outsideY * outsideY) +
           (std::min)((std::max)(dx, dy), 0.0f);
}

// 遍历子树并追加命中路径上的控件；该点没有命中任何内容时返回 `false`。
bool hitTestInto(Widget& widget,
                 Point localPoint,
                 const HitTestOptions& options,
                 std::vector<Widget*>& widgets,
                 std::vector<Point>& points,
                 HitPart& part) {
    if ((!widget.isVisible() && !options.includeInvisible) || !widget.hitTestVisible()) {
        return false;
    }
    // A disabled control is transparent to input, subtree included (design 05 §7.1).
    if (const auto* control = dynamic_cast<const Control*>(&widget);
        control != nullptr && !control->isEnabled()) {
        return false;
    }

    const std::optional<Point> point = toLocal(widget, localPoint);
    if (!point.has_value()) {
        return false;
    }

    // Anything outside the clip cannot be hit, children included.
    if (widget.clipToBounds() && !widget.localBounds().contains(*point)) {
        return false;
    }
    if (const Shape& clip = widget.clip(); !clip.isEmpty() && !clip.contains(*point)) {
        return false;
    }

    widgets.push_back(&widget);
    points.push_back(*point);

    const std::vector<Widget*> ordered = detail::paintOrder(widget.children());
    for (auto child = ordered.rbegin(); child != ordered.rend(); ++child) {
        const Rect bounds = (*child)->layoutBounds();
        const Point childPoint{point->x - bounds.x, point->y - bounds.y};
        if (hitTestInto(**child, childPoint, options, widgets, points, part)) {
            return true;
        }
    }

    HitTestResult self;
    if (detail::HitTestAccess::core(widget, *point, options, self)) {
        part = self.part;
        return true;
    }
    widgets.pop_back();
    points.pop_back();
    return false;
}

} // namespace

HitTestResult Widget::hitTest(Point localPoint, const HitTestOptions& options) const {
    HitTestResult result;
    std::vector<detail::HitPathEntry> path =
        detail::hitTestPath(const_cast<Widget&>(*this), localPoint, options);
    if (path.empty()) {
        return result;
    }
    result.target = std::move(path.back().widget);
    result.localPoint = path.back().localPoint;
    result.inside = true;
    result.part = path.back().part;
    return result;
}

bool Widget::hitTestCore(Point localPoint,
                         const HitTestOptions& options,
                         HitTestResult& result) const {
    const float tolerance = (std::max)(options.tolerance, 0.0f);
    HitPart part = HitPart::None;
    const Shape geometry = hitGeometry();
    if (!geometry.isEmpty()) {
        // 命中用的就是绘制用的那份几何：圆角、椭圆与细线描边的边界带因此也能点中。
        part = jewel::hitTestShape(geometry, localPoint, tolerance);
    } else if (localBounds().contains(localPoint)) {
        part = HitPart::Fill;
    } else if (tolerance > 0.0f && distanceToBounds(localBounds(), localPoint) <= tolerance) {
        // 没有自定义形状时，容差只能放宽到控件矩形的边界带，否则子控件的留白会
        // 抢走本应属于父容器的指针事件。
        part = HitPart::Stroke;
    }
    if (part == HitPart::None) {
        return false;
    }
    result.inside = true;
    result.localPoint = localPoint;
    result.part = part;
    return true;
}

namespace detail {

std::vector<HitPathEntry>
hitTestPath(Widget& root, Point localPoint, const HitTestOptions& options) {
    std::vector<Widget*> widgets;
    std::vector<Point> points;
    std::vector<HitPathEntry> path;
    HitPart part = HitPart::None;
    if (!hitTestInto(root, localPoint, options, widgets, points, part)) {
        return path;
    }
    path.reserve(widgets.size());
    for (std::size_t index = 0; index < widgets.size(); ++index) {
        path.push_back(HitPathEntry{acquireWidget(widgets[index]), points[index], HitPart::None});
    }
    path.back().part = part;
    return path;
}

std::vector<HitPathEntry> resolvePath(Widget& root, Widget& target, Point windowPoint) {
    std::vector<HitPathEntry> path;
    for (Widget* node = &target; node != nullptr; node = node->parent()) {
        path.push_back(HitPathEntry{acquireWidget(node), Point{}});
    }
    if (path.empty() || path.back().widget.get() != &root) {
        return {};
    }
    std::reverse(path.begin(), path.end());

    Point point = windowPoint;
    for (std::size_t index = 0; index < path.size(); ++index) {
        Widget& widget = *path[index].widget;
        const std::optional<Point> local = toLocal(widget, point);
        if (!local.has_value()) {
            return {};
        }
        path[index].localPoint = *local;
        if (index + 1 < path.size()) {
            const Rect bounds = path[index + 1].widget->layoutBounds();
            point = Point{local->x - bounds.x, local->y - bounds.y};
        }
    }
    return path;
}

} // namespace detail

} // namespace jewel
