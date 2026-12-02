#include "ui/hit_test.hpp"

#include <jewel/ui/control.hpp>

#include <optional>
#include <utility>
#include <vector>

#include "ui/input_internal.hpp"

namespace jewel {

namespace {

/// Half-open containment, matching the renderer's scissor convention.
bool insideRect(Rect rect, Point point) {
    return point.x >= rect.x && point.x < rect.right() && point.y >= rect.y &&
           point.y < rect.bottom();
}

/// Point in `widget`'s parent space to its own space, undoing the render transform
/// about the transform origin. Null when the transform cannot be inverted.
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

/// Walks the subtree and appends the widgets of the hit path. False when the point
/// hits nothing there.
bool hitTestInto(Widget& widget,
                 Point localPoint,
                 const HitTestOptions& options,
                 std::vector<Widget*>& widgets,
                 std::vector<Point>& points) {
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
    if (widget.clipToBounds() && !insideRect(widget.localBounds(), *point)) {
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
        if (hitTestInto(**child, childPoint, options, widgets, points)) {
            return true;
        }
    }

    HitTestResult self;
    if (detail::HitTestAccess::core(widget, *point, options, self)) {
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
    return result;
}

bool Widget::hitTestCore(Point localPoint,
                         const HitTestOptions& options,
                         HitTestResult& result) const {
    (void)options;
    const bool hit = !hitTestShape_.isEmpty() ? hitTestShape_.contains(localPoint)
                                              : insideRect(localBounds(), localPoint);
    if (hit) {
        result.inside = true;
        result.localPoint = localPoint;
    }
    return hit;
}

namespace detail {

std::vector<HitPathEntry>
hitTestPath(Widget& root, Point localPoint, const HitTestOptions& options) {
    std::vector<Widget*> widgets;
    std::vector<Point> points;
    std::vector<HitPathEntry> path;
    if (!hitTestInto(root, localPoint, options, widgets, points)) {
        return path;
    }
    path.reserve(widgets.size());
    for (std::size_t index = 0; index < widgets.size(); ++index) {
        path.push_back(HitPathEntry{acquireWidget(widgets[index]), points[index]});
    }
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
