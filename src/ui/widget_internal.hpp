#pragma once

// Friends of Widget, so the reconciler and the layout/paint pass can drive it
// without widening the public API. Widget declares `friend class WidgetAccess`.

#include <jewel/ui/component.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "ui/element_internal.hpp"

namespace jewel::detail {

/// Adopts a reference to `widget`; `Ref(T*)` takes ownership of one reference, so
/// the count is bumped first.
inline Ref<Widget> acquireWidget(Widget* widget) {
    if (widget == nullptr) {
        return {};
    }
    widget->addRef();
    return Ref<Widget>(widget);
}

/// Children in paint order: by z index, ties keep declaration order. Hit testing
/// and input routing walk the reverse, because the last painted child is the
/// topmost one.
inline std::vector<Widget*> paintOrder(std::span<const Ref<Widget>> children) {
    std::vector<Widget*> ordered;
    ordered.reserve(children.size());
    for (const Ref<Widget>& child : children) {
        ordered.push_back(child.get());
    }
    std::stable_sort(ordered.begin(), ordered.end(), [](const Widget* lhs, const Widget* rhs) {
        return lhs->zIndex() < rhs->zIndex();
    });
    return ordered;
}

class WidgetAccess {
public:
    static void setChildren(Widget& widget, std::vector<Ref<Widget>> children) {
        widget.setChildren(std::move(children));
    }

    static void applyElement(Widget& widget, const ElementPayload& payload) {
        widget.applyElement(payload);
    }

    /// Writes one attached layout property from an element onto the mounted widget.
    /// `storeAttachedValue` ignores an unchanged value, so an identical rebuild
    /// invalidates nothing.
    static void applyAttachment(Widget& widget, TypeId property, AttachedValue value) {
        widget.storeAttachedValue(property, value);
    }

    /// Element version the reconciler last applied to `widget`.
    static std::uint64_t appliedVersion(const Widget& widget) noexcept {
        return widget.appliedVersion_;
    }

    static void markAppliedVersion(Widget& widget, std::uint64_t version) noexcept {
        widget.appliedVersion_ = version;
    }

    static void applyCommand(Widget& widget, const Command& command) {
        widget.applyCommand(command);
    }

    static void setLoaded(Widget& widget, bool loaded) { widget.setLoaded(loaded); }

    static void setDpiScale(Widget& widget, float dpiScale) { widget.setDpiScale(dpiScale); }

    static void clearDirtyFlags(Widget& widget) {
        widget.clearMeasureDirty();
        widget.clearArrangeDirty();
        widget.clearPaintDirty();
    }
};

class ComponentAccess {
public:
    static Element build(Component& component) { return component.build(); }

    static void notifyMounted(Component& component) { component.onMounted(); }

    static void notifyUnmounted(Component& component) { component.onUnmounted(); }
};

} // namespace jewel::detail
