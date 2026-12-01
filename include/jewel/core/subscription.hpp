#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>
#include <memory>

#include <jewel/core/export.hpp>

namespace jewel {

class Subscription;

namespace detail {

template <class T>
class PropertyCore;
template <class T>
class ComputedCore;
template <class T>
class CollectionCore;

/// Owner of a subscription table. Property, Computed and ObservableCollection
/// implement it so Subscription can outlive the handle that created it.
class JEWEL_API SubscriptionSource {
public:
    SubscriptionSource() noexcept = default;
    SubscriptionSource(const SubscriptionSource&) = delete;
    SubscriptionSource& operator=(const SubscriptionSource&) = delete;
    virtual ~SubscriptionSource();

    virtual void removeSubscription(std::uint64_t id) noexcept = 0;
};

/// Internal: binds a subscription id to the source that owns it.
JEWEL_API Subscription subscribeTo(std::weak_ptr<SubscriptionSource> source,
                                   std::uint64_t id) noexcept;

} // namespace detail

/// RAII subscription handle: unsubscribes on destruction, movable only.
class JEWEL_API Subscription {
public:
    Subscription() noexcept = default;
    Subscription(const Subscription&) = delete;
    Subscription& operator=(const Subscription&) = delete;
    Subscription(Subscription&& other) noexcept;
    Subscription& operator=(Subscription&& other) noexcept;
    ~Subscription();

    void unsubscribe() noexcept;

    /// False once the source is gone or after unsubscribe().
    bool active() const noexcept;

private:
    Subscription(std::weak_ptr<detail::SubscriptionSource> source, std::uint64_t id) noexcept;

    friend Subscription detail::subscribeTo(std::weak_ptr<detail::SubscriptionSource> source,
                                             std::uint64_t id) noexcept;

    std::weak_ptr<detail::SubscriptionSource> source_;
    std::uint64_t id_ = 0;
};

} // namespace jewel
