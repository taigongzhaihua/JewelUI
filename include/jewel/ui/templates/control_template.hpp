#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/templates/template_binding.hpp>
#include <jewel/ui/templates/template_part.hpp>
#include <jewel/ui/type_id.hpp>
#include <jewel/ui/widget.hpp>

#include <concepts>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace jewel {

/// Visual tree a control instantiates to render itself (design 05 §7.3).
///
/// A template is an ordinary `Element` plus what the control needs to drive it: the
/// named parts it promises and the template bindings that connect control properties
/// to part properties. The design language supplies a default one, the template
/// registry maps control type + key to it, and `Control::templateOverride` replaces it
/// for a single instance. Expanding the tree is the reconciler's job (S4.4).
class JEWEL_API ControlTemplate {
public:
    ControlTemplate() noexcept = default;

    explicit ControlTemplate(Element content) noexcept : content_(std::move(content)) {}

    /// Declares a named part of the visual tree. `name` has to match an element that
    /// carries `Element::withPart`.
    ControlTemplate& part(std::string name, TypeId type, bool required = true);

    /// Declares a part and takes the expected type from `T::typeTag()`, the same
    /// identity `Widget::typeId()` reports.
    template <class T>
    ControlTemplate& part(std::string name, bool required = true) {
        static_assert(std::is_base_of_v<Widget, T>, "a template part has to be a widget");
        return part(std::move(name), T::typeTag(), required);
    }

    /// Adds a `{TemplateBinding}` edge: `source` on the templated control drives
    /// `target` on the part named `targetPart` (design 05 §7.5).
    template <class T>
    ControlTemplate&
    bind(const PropertyKey<T>& source, std::string targetPart, const PropertyKey<T>& target) {
        bindings_.push_back(
            std::make_shared<const TemplateBinding<T>>(source, std::move(targetPart), target));
        return *this;
    }

    bool isValid() const noexcept { return content_.isValid(); }

    const Element& content() const noexcept { return content_; }

    std::span<const TemplatePart> parts() const noexcept { return parts_; }

    std::span<const std::shared_ptr<const TemplateBindingBase>> bindings() const noexcept {
        return bindings_;
    }

    /// True when the template declares `name` as a part.
    bool declaresPart(std::string_view name) const noexcept;

private:
    Element content_;
    std::vector<TemplatePart> parts_;
    std::vector<std::shared_ptr<const TemplateBindingBase>> bindings_;
};

} // namespace jewel
