#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstddef>

namespace jewel {

/// Identity of a type, stable for the whole process.
///
/// The tag is the address of a per-type static, so comparing two TypeIds is a
/// pointer comparison and no RTTI or type registry is involved. `Widget::typeId()`
/// hands them out; a class that declares itself through `typeIdOf<Self>()` gets a
/// tag no other class shares. Property keys use the same mechanism for value types.
class TypeId {
public:
    constexpr TypeId() noexcept = default;

    constexpr explicit TypeId(const void* tag) noexcept : tag_(tag) {}

    bool isValid() const noexcept { return tag_ != nullptr; }

    /// Raw tag, for diagnostics and maps. Only equality is meaningful.
    const void* tag() const noexcept { return tag_; }

    friend bool operator==(TypeId, TypeId) noexcept = default;

    std::size_t hash() const noexcept { return reinterpret_cast<std::size_t>(tag_); }

private:
    const void* tag_ = nullptr;
};

} // namespace jewel
