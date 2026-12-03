#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/type_id.hpp>

#include <string>

namespace jewel {

/// One named widget a control template promises to its control (design 05 §7.3).
///
/// The template marks the element with `Element::withPart`; instantiating the
/// template records the mounted widget under that name, and the control reaches it
/// through `Control::part<T>()`. Declaring the expected type here is what makes the
/// lookup type safe: a part that resolves to the wrong widget type reports null
/// instead of a lie.
struct JEWEL_API TemplatePart {
    /// Conventionally `PART_*`, e.g. `PART_Background`.
    std::string name;
    /// Widget type the part has to be.
    TypeId type;
    /// A required part missing from the tree is a template mistake; an optional one
    /// may be absent and the control has to cope.
    bool required = true;
};

/// Part name a content control's content is hosted in (design 05 §7.5).
inline constexpr std::string_view kContentPart = "PART_Content";

} // namespace jewel
