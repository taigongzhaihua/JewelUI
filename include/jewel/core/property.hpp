#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <concepts>
#include <functional>
#include <memory>
#include <utility>

#include <jewel/core/detail/property_core.hpp>
#include <jewel/core/subscription.hpp>

namespace jewel {

template <class T>
class Property;

namespace detail {

struct PropertyAccess;

} // namespace detail

/// Observable value that can be read and written from any thread.
///
/// Notifications run synchronously on the writing thread; callbacks that throw
/// are reported through the unhandled-exception hook instead of propagating.
/// Properties have a stable identity and are neither copyable nor movable.
template <class T>
class Property {
public:
    using value_type = T;

    Property() requires std::default_initializable<T>
        : core_(std::make_shared<detail::PropertyCore<T>>(T{})) {}

    explicit Property(T initial)
        : core_(std::make_shared<detail::PropertyCore<T>>(std::move(initial))) {}

    Property(const Property&) = delete;
    Property& operator=(const Property&) = delete;
    Property(Property&&) = delete;
    Property& operator=(Property&&) = delete;
    ~Property() = default;

    /// Snapshot of the current value; callable from any thread.
    T get() const { return core_->get(); }

    /// Writes the value and notifies when it changed.
    void set(T value) { core_->set(std::move(value), false); }

    /// Writes the value and notifies even when it is unchanged.
    void setAlways(T value) { core_->set(std::move(value), true); }

    Property& operator=(T value) {
        set(std::move(value));
        return *this;
    }

    [[nodiscard]] Subscription subscribe(std::function<void(const T&)> handler) {
        return core_->subscribe(std::move(handler));
    }

    [[nodiscard]] Subscription subscribeChanged(
        std::function<void(const T& previous, const T& current)> handler) {
        return core_->subscribeChanged(std::move(handler));
    }

    /// True when the stored value equals the candidate (always false for types
    /// without operator==).
    bool equals(const T& candidate) const { return core_->equals(candidate); }

private:
    friend struct detail::PropertyAccess;

    std::shared_ptr<detail::PropertyCore<T>> core_;
};

namespace detail {

struct PropertyAccess {
    template <class T>
    static std::weak_ptr<PropertyCore<T>> core(const Property<T>& property) noexcept {
        return property.core_;
    }
};

} // namespace detail

} // namespace jewel
