#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace jewel {

namespace detail {
struct ElementData;
class ElementAccess;
} // namespace detail

/// Identity of a widget type, stable for the whole process.
///
/// The tag is the address of a per-type static, so comparing two TypeIds is a
/// pointer comparison and no RTTI or type registry is involved. `Widget::typeId()`
/// hands them out; a class that declares itself through `typeIdOf<Self>()` gets a
/// tag no other class shares.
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

/// Immutable description of one widget in the declarative tree.
///
/// Elements are cheap values that share their payload, so a rebuilt tree can be
/// handed to another thread while the previous one is still being read. An invalid
/// element means "no content"; mounting skips it.
class JEWEL_API Element {
public:
    Element() noexcept = default;

    /// False for a default constructed element.
    bool isValid() const noexcept { return data_ != nullptr; }

    /// Widget type this element describes.
    TypeId type() const noexcept;
    /// Stable identity among siblings; empty when the widget did not set one.
    std::string_view key() const noexcept;
    /// Child elements in declaration order.
    std::span<const Element> children() const noexcept;
    /// Property version of the widget that produced this element.
    std::uint64_t version() const noexcept;

    /// Copy with a different key; everything else is shared.
    Element withKey(std::string_view key) const;

    /// True when both handles describe the same snapshot.
    friend bool operator==(const Element& lhs, const Element& rhs) noexcept {
        return lhs.data_ == rhs.data_;
    }

    friend bool operator!=(const Element& lhs, const Element& rhs) noexcept {
        return !(lhs == rhs);
    }

private:
    friend class detail::ElementAccess;
    std::shared_ptr<const detail::ElementData> data_;
};

} // namespace jewel
