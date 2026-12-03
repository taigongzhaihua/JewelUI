#pragma once

// Element → widget tree reconciliation: mount, property update, child matching and
// reordering. Internal; Window and the control library drive it (M3-S3.3/S3.5).

#include <jewel/ui/element.hpp>
#include <jewel/ui/widget.hpp>

#include <cstddef>
#include <span>

#include "ui/widget_factory.hpp"

namespace jewel {

class Component;

namespace detail {

/// What one reconcile pass did. A pass over an unchanged tree reports zero for
/// everything except `reused`.
struct ReconcileStats {
    /// New widgets created because no existing child matched.
    std::size_t mounted = 0;
    /// Widgets whose element version changed and were patched.
    std::size_t updated = 0;
    /// Widgets that left the tree.
    std::size_t unmounted = 0;
    /// Existing widgets matched to an element and kept.
    std::size_t reused = 0;
    /// Retained children that had to move, i.e. matched minus the longest
    /// increasing subsequence of their old positions.
    std::size_t moved = 0;

    bool changed() const noexcept { return mounted != 0 || updated != 0 || unmounted != 0; }

    friend bool operator==(const ReconcileStats&, const ReconcileStats&) = default;
};

/// Turns declarative elements into retained widgets and patches them on later
/// passes.
///
/// Matching follows design 05 §4.2: keyed children match by key anywhere in the
/// list, unkeyed ones by type and position. Retained children keep their state and
/// only the child vector is reordered, so a list reorder never recreates widgets.
class Reconciler {
public:
    explicit Reconciler(WidgetFactoryRegistry& registry = defaultWidgetRegistry());

    /// Builds a fresh widget subtree for `element`. Everything starts unloaded.
    Ref<Widget> mount(const Element& element, Dispatcher& dispatcher);

    /// Patches `parent` (and its subtree) so it matches `element`.
    ///
    /// A component rebuilds from its own `build()` instead of the element's
    /// children; everything else reconciles the element's children.
    ReconcileStats reconcile(const Element& element, Widget& parent);

    /// Gives a directly hosted view its build pass. Hosts that attach a ready-made
    /// widget (`ContentControl::content(Ref<Widget>)`) bypass element reconciliation, so a
    /// component among them would never build; this applies a pending (or first) build
    /// and reports what it did. A plain widget is left untouched.
    ReconcileStats mountHosted(Widget& view);

    /// Reconciles `parent`'s children to be exactly `element`, or none when the
    /// element is invalid. Content hosts such as `Window` use it.
    ReconcileStats reconcileChild(const Element& element, Widget& parent);

    /// Stats of the most recent mount()/reconcile() call.
    const ReconcileStats& stats() const noexcept { return stats_; }

private:
    Ref<Widget> mountElement(const Element& element, Dispatcher& dispatcher, bool loaded);
    void updateWidget(Widget& widget, const Element& element);
    void reconcileChildren(Widget& parent, std::span<const Element> elements);
    /// Rebuilds a component's subtree from its build function.
    void rebuildComponent(Component& component);
    void notifyMounted(Widget& widget);
    void notifyUnmounted(Widget& widget);

    WidgetFactoryRegistry& registry_;
    ReconcileStats stats_;
};

} // namespace detail

} // namespace jewel