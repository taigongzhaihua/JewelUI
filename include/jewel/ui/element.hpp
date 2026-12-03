#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/property_key.hpp>
#include <jewel/ui/type_id.hpp>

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

template <class T>
class Binding;

/// Value an attached layout property carries (`Grid::row`, `Canvas::left`, ...).
///
/// Only the two shapes the built-in containers need: an integer (a track index, a
/// span, or an enum's underlying value) and a real (a DIP offset). Keeping the value
/// comparable is what lets a rebuilt declaration that carries the same attachments
/// invalidate nothing.
class AttachedValue {
public:
    constexpr AttachedValue() noexcept = default;

    constexpr explicit AttachedValue(std::int64_t value) noexcept
        : integer_(value), kind_(Kind::Integer) {}

    constexpr explicit AttachedValue(float value) noexcept : real_(value), kind_(Kind::Real) {}

    bool isEmpty() const noexcept { return kind_ == Kind::Empty; }

    bool isInteger() const noexcept { return kind_ == Kind::Integer; }

    bool isReal() const noexcept { return kind_ == Kind::Real; }

    std::int64_t asInteger(std::int64_t fallback = 0) const noexcept {
        return kind_ == Kind::Integer ? integer_ : fallback;
    }

    float asReal(float fallback = 0.0f) const noexcept {
        return kind_ == Kind::Real ? static_cast<float>(real_) : fallback;
    }

    friend bool operator==(const AttachedValue&, const AttachedValue&) noexcept = default;

private:
    enum class Kind : std::uint8_t { Empty, Integer, Real };

    Kind kind_ = Kind::Empty;
    std::int64_t integer_ = 0;
    double real_ = 0.0;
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
    /// Name this element answers to inside a control template, empty when unset
    /// (design 05 §7.3). `Control::part<T>()` looks the mounted widget up by it.
    std::string_view part() const noexcept;

    /// Copy with a different key; everything else is shared.
    Element withKey(std::string_view key) const;
    /// Copy naming this element inside a control template. The name travels with the
    /// element, so a template can be inspected before it is instantiated.
    Element withPart(std::string_view name) const;

    /// Copy carrying one property value (design 05 §3.4). Repeated calls accumulate,
    /// and a second call for the same key replaces the first.
    template <class T>
    Element withProperty(const PropertyKey<T>& key, T value) const {
        return withPropertyValue(key, std::make_shared<const T>(std::move(value)));
    }

    /// Copy carrying a binding for one property. The reconciler pushes the current
    /// value and subscribes; it owns the subscription for as long as the widget is
    /// mounted.
    template <class T>
    Element withBinding(const PropertyKey<T>& key, Binding<T> binding) const {
        return withBindingValue(key, std::make_shared<const Binding<T>>(std::move(binding)));
    }

    /// Copy carrying one extra attached layout property. Containers use it to put
    /// `Grid::row`/`Dock::side`/`Canvas::left` on a child element; the reconciler
    /// writes the attachments back to the mounted child.
    Element withAttached(TypeId property, AttachedValue value) const;

    /// Copy carrying a command the control picks up when it is mounted (design 05 §7.5).
    /// A command is behaviour, so it stays out of the property table.
    Element withCommand(Command command) const;
    /// Command the element carries, or null when it carries none.
    const Command* command() const noexcept;
    /// Attached value of `property`, or an empty value when unset.
    AttachedValue attached(TypeId property) const noexcept;
    /// Number of attached properties carried.
    std::size_t attachmentCount() const noexcept;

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

    /// Type-erased form of `withProperty`; lives in the implementation because it has
    /// to copy the element data, which the public header does not know.
    Element withPropertyValue(const PropertyKeyBase& key, std::shared_ptr<const void> value) const;
    Element withBindingValue(const PropertyKeyBase& key, std::shared_ptr<const void> binding) const;
};

} // namespace jewel
