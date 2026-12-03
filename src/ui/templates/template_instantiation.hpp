#pragma once

// Template expansion (design 05 §7.3). Internal: the reconciler calls it after a
// control's properties are applied, and `ContentControl` asks where its content has to
// go. Friends of Control, so the instance state stays private.

#include <jewel/ui/control.hpp>

#include <string_view>

namespace jewel::detail {

class TemplateAccess {
public:
    /// Resolves the template of `control` (override → registry key → registry default
    /// → control default), rebuilds the instance when the resolution changed, and
    /// returns true when it did rebuild. Cheap and safe to call on every reconcile.
    static bool applyTemplate(Control& control);

    /// Drops the current instance: unsubscribes bindings, forgets parts and clears the
    /// template children. Called on unmount and before a rebuild.
    static void detachTemplate(Control& control);

    /// Widget the element children of a templated control belong to: the part named
    /// `PART_Content`, or null when the control shows no template or declares none.
    static Widget* contentHost(Control& control);

    /// Template the control is currently drawn with; invalid when none resolved.
    static const ControlTemplate& appliedTemplate(const Control& control);

    static bool hasInstance(const Control& control) { return control.hasTemplateInstance(); }

private:
    /// Walks the template elements and the freshly mounted widgets in the same order,
    /// recording every element that carries a part name.
    static void collectParts(const Element& element, Widget& widget, Control& control);

    /// Logs a missing required part and a part whose widget has the wrong type.
    static void checkParts(Control& control, const ControlTemplate& applied);
};

} // namespace jewel::detail
