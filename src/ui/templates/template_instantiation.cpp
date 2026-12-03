#include "ui/templates/template_instantiation.hpp"

#include <jewel/core/log.hpp>
#include <jewel/ui/templates/template_registry.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>

#include "ui/element_internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {

Widget* Control::findPart(std::string_view name) const {
    for (const TemplatePartEntry& entry : templateParts_) {
        if (entry.name == name) {
            return entry.widget;
        }
    }
    return nullptr;
}

namespace detail {

namespace {

/// Guards against a template whose tree contains a control of the same type, which
/// would otherwise expand forever.
constexpr int kMaxTemplateDepth = 32;
thread_local int templateDepth = 0;

/// Resolution order (design 05 §7.5): the instance override, the registry entry for the
/// control's key, the registry entry for the empty key, then the control default.
const ControlTemplate* resolveInRegistry(const Control& control) {
    const TemplateRegistry& registry = defaultTemplateRegistry();
    if (const ControlTemplate* keyed = registry.find(control.typeId(), control.templateKey())) {
        return keyed;
    }
    return registry.find(control.typeId(), std::string_view{});
}

} // namespace

bool TemplateAccess::applyTemplate(Control& control) {
    const std::uint64_t revision = defaultTemplateRegistry().revision();
    if (control.templateApplied_ && control.appliedTemplateVersion_ == control.templateVersion_ &&
        control.appliedTemplateRegistryRevision_ == revision) {
        return false;
    }

    detachTemplate(control);
    control.appliedTemplateVersion_ = control.templateVersion_;
    control.appliedTemplateRegistryRevision_ = revision;
    control.templateApplied_ = true;

    const ControlTemplate& own = control.templateOverride();
    const ControlTemplate* registered = own.isValid() ? &own : resolveInRegistry(control);
    control.appliedTemplate_ = registered != nullptr ? *registered : control.buildDefaultTemplate();
    if (!control.appliedTemplate_.isValid()) {
        return false;
    }
    if (!control.isAttached() || templateDepth >= kMaxTemplateDepth) {
        log(LogLevel::Warning, "template instantiation skipped: control is not mountable");
        return false;
    }

    Reconciler reconciler;
    ++templateDepth;
    Ref<Widget> root = reconciler.mount(control.appliedTemplate_.content(), control.dispatcher());
    --templateDepth;
    if (!root) {
        return false;
    }

    collectParts(control.appliedTemplate_.content(), *root, control);
    control.templateRoot_ = root;
    WidgetAccess::setChildren(control, {std::move(root)});
    checkParts(control, control.appliedTemplate_);

    for (const std::shared_ptr<const TemplateBindingBase>& binding :
         control.appliedTemplate_.bindings()) {
        Widget* target = control.findPart(binding->targetPart());
        if (target == nullptr) {
            log(LogLevel::Warning,
                "template binding targets a missing part: " + std::string(binding->targetPart()));
            continue;
        }
        control.templateBindings_.push_back(binding->connect(control, *target));
    }

    control.onApplyTemplate();
    return true;
}

void TemplateAccess::detachTemplate(Control& control) {
    control.templateBindings_.clear();
    control.templateParts_.clear();
    control.appliedTemplate_ = ControlTemplate{};
    control.templateApplied_ = false;
    if (control.templateRoot_ != nullptr) {
        control.templateRoot_.reset();
        WidgetAccess::setChildren(control, {});
    }
}

Widget* TemplateAccess::contentHost(Control& control) {
    for (const Control::TemplatePartEntry& entry : control.templateParts_) {
        if (entry.name == kContentPart) {
            return entry.widget;
        }
    }
    return nullptr;
}

const ControlTemplate& TemplateAccess::appliedTemplate(const Control& control) {
    return control.appliedTemplate_;
}

/// Walks the template elements and the freshly mounted widgets in the same order: the
/// reconciler preserves declaration order, so the i-th child element is the i-th child
/// widget.
void TemplateAccess::collectParts(const Element& element, Widget& widget, Control& control) {
    const std::string_view name = ElementAccess::part(element);
    if (!name.empty()) {
        control.templateParts_.push_back(Control::TemplatePartEntry{std::string(name), &widget});
    }
    const std::span<const Element> elements = element.children();
    const std::span<const Ref<Widget>> widgets = widget.children();
    const std::size_t count = (std::min)(elements.size(), widgets.size());
    for (std::size_t index = 0; index < count; ++index) {
        collectParts(elements[index], *widgets[index], control);
    }
}

/// Reports the mistakes that are cheap to catch at instantiation: a required part the
/// tree does not produce, and a part whose widget has the wrong type.
void TemplateAccess::checkParts(Control& control, const ControlTemplate& applied) {
    for (const TemplatePart& declaration : applied.parts()) {
        Widget* found = control.findPart(declaration.name);
        if (found == nullptr) {
            if (declaration.required) {
                log(LogLevel::Warning, "template part not found: " + declaration.name);
            }
            continue;
        }
        if (!declaration.type.isValid() || found->typeId() != declaration.type) {
            log(LogLevel::Warning, "template part has an unexpected type: " + declaration.name);
        }
    }
}

} // namespace detail

} // namespace jewel
