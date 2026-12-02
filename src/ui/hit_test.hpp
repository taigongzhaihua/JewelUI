#pragma once

// Hit testing, including the route the input router needs: the chain from the
// root down to the hit widget with the local point of each widget.

#include <jewel/ui/widget.hpp>

#include <vector>

namespace jewel::detail {

/// One widget of a hit path together with the point in its own coordinates.
struct HitPathEntry {
    Ref<Widget> widget;
    Point localPoint;
};

/// Root to target chain; empty when the point hits nothing. The last entry is the
/// topmost widget under the point.
std::vector<HitPathEntry>
hitTestPath(Widget& root, Point localPoint, const HitTestOptions& options = {});

/// The same chain for a widget that is known to be under `windowPoint` in spirit
/// but no longer under the pointer, e.g. the widget that just lost hover or a
/// pointer capture. Empty when `target` is not attached to `root`.
std::vector<HitPathEntry> resolvePath(Widget& root, Widget& target, Point windowPoint);

/// Friends `Widget::hitTestCore`, which stays protected for widgets.
class HitTestAccess {
public:
    static bool core(const Widget& widget,
                     Point localPoint,
                     const HitTestOptions& options,
                     HitTestResult& result) {
        return widget.hitTestCore(localPoint, options, result);
    }
};

} // namespace jewel::detail
