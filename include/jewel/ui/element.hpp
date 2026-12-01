#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>

namespace jewel {

/// Declarative UI description (see design 05 §2). M0 only needs the type to
/// exist so Window can accept content; the element model, builders, reconcile
/// and layout arrive with M3.
class JEWEL_API Element {
public:
    Element() = default;
};

} // namespace jewel
