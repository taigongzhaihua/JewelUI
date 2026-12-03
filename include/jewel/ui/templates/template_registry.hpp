#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/templates/control_template.hpp>
#include <jewel/ui/type_id.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace jewel {

/// Maps `(control type, template key)` to the template a control instantiates
/// (design 05 §7.5).
///
/// Resolution order for one control is
/// `templateOverride()` → registry entry for `templateKey()` → registry entry for the
/// empty key (the type's default) → `Control::buildDefaultTemplate()`. An empty key is
/// the default template of its control, so a design language registers its standard
/// look there and an application can swap one control type without touching code.
class JEWEL_API TemplateRegistry {
public:
    /// Registers `value` for `control` under `key`; an existing entry is replaced.
    void add(TypeId control, std::string_view key, ControlTemplate value);

    /// Empty when nothing matches; the returned pointer stays valid until the next
    /// mutation.
    const ControlTemplate* find(TypeId control, std::string_view key) const;

    bool contains(TypeId control, std::string_view key) const;

    /// Removes one entry; returns true when something was removed.
    bool remove(TypeId control, std::string_view key);

    /// Number of registered templates.
    std::size_t size() const noexcept { return entries_.size(); }

    /// Monotonic counter bumped by every mutation. A control compares it with the
    /// value it instantiated at, so a registry change re-resolves without a manual
    /// invalidation call.
    std::uint64_t revision() const noexcept { return revision_; }

    void clear();

private:
    struct Entry {
        TypeId control;
        std::string key;
        ControlTemplate value;
    };

    std::vector<Entry> entries_;
    std::uint64_t revision_ = 0;
};

/// Process wide registry; `Application::templates()` returns the same instance, and
/// the reconciler reads it when it instantiates a control's template.
TemplateRegistry& defaultTemplateRegistry();

} // namespace jewel
