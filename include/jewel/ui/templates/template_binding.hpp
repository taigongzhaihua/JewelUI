#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/ref.hpp>
#include <jewel/core/subscription.hpp>
#include <jewel/ui/property_key.hpp>
#include <jewel/ui/widget.hpp>

#include <string>
#include <string_view>
#include <utility>

namespace jewel {

/// One `{TemplateBinding …}` edge: a property of the templated control drives a
/// property of a named template part (design 05 §7.5).
///
/// The value is a description, not a live connection: a `ControlTemplate` is copied
/// into every control that uses it, so the subscriptions belong to the control
/// instance. Connecting goes through `Widget::observeProperty`, the same observer path
/// a declarative binding uses, so a template binding only writes the target property
/// and never rebuilds the template tree.
class JEWEL_API TemplateBindingBase {
public:
    virtual ~TemplateBindingBase();

    TemplateBindingBase(const TemplateBindingBase&) = delete;
    TemplateBindingBase& operator=(const TemplateBindingBase&) = delete;

    /// Value type of both ends; a template binding cannot convert between types.
    virtual TypeId valueType() const noexcept = 0;
    /// Name of the part whose property is the target.
    virtual std::string_view targetPart() const noexcept = 0;
    /// Pushes the current value and keeps the target updated. The returned
    /// subscription is owned by the control that instantiated the template.
    virtual Subscription connect(Widget& source, Widget& target) const = 0;

protected:
    TemplateBindingBase() = default;
};

/// Typed template binding: `source` on the templated control → `target` on a part.
template <class T>
class TemplateBinding final : public TemplateBindingBase {
public:
    TemplateBinding(const PropertyKey<T>& source,
                    std::string targetPart,
                    const PropertyKey<T>& target)
        : source_(&source), targetPart_(std::move(targetPart)), target_(&target) {}

    TypeId valueType() const noexcept override { return TypeId(&detail::kPropertyValueTag<T>); }

    std::string_view targetPart() const noexcept override { return targetPart_; }

    Subscription connect(Widget& source, Widget& target) const override {
        static_cast<void>(target.setProperty(*target_, source.getProperty(*source_)));
        // The target leaves the tree when the template is replaced or the control dies,
        // so the handler holds a weak handle instead of a raw pointer.
        WeakRef<Widget> weakTarget = target.weakSelf();
        const PropertyKey<T>* key = target_;
        return source.observeProperty(*source_, [weakTarget, key](const T& value) {
            if (const Ref<Widget> alive = weakTarget.lock()) {
                alive->setProperty(*key, value);
            }
        });
    }

private:
    const PropertyKey<T>* source_;
    std::string targetPart_;
    const PropertyKey<T>* target_;
};

} // namespace jewel
