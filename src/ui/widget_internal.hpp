#pragma once

// Friends of Widget, so the reconciler and the layout/paint pass can drive it
// without widening the public API. Widget declares `friend class WidgetAccess`.

#include <jewel/ui/component.hpp>
#include <jewel/ui/widget.hpp>

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "ui/element_internal.hpp"

namespace jewel::detail {

class WidgetAccess {
public:
    static void setChildren(Widget& widget, std::vector<Ref<Widget>> children) {
        widget.setChildren(std::move(children));
    }

    static void applyElement(Widget& widget, const ElementPayload& payload) {
        widget.applyElement(payload);
    }

    /// Element version the reconciler last applied to `widget`.
    static std::uint64_t appliedVersion(const Widget& widget) noexcept {
        return widget.appliedVersion_;
    }

    static void markAppliedVersion(Widget& widget, std::uint64_t version) noexcept {
        widget.appliedVersion_ = version;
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
