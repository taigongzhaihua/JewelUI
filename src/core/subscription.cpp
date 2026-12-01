#include <jewel/core/subscription.hpp>

#include <utility>

namespace jewel {

namespace detail {

SubscriptionSource::~SubscriptionSource() = default;

} // namespace detail

Subscription::Subscription(std::weak_ptr<detail::SubscriptionSource> source,
                           std::uint64_t id) noexcept
    : source_(std::move(source)), id_(id) {}

Subscription::Subscription(Subscription&& other) noexcept
    : source_(std::move(other.source_)), id_(std::exchange(other.id_, 0)) {}

Subscription& Subscription::operator=(Subscription&& other) noexcept {
    if (this != &other) {
        unsubscribe();
        source_ = std::move(other.source_);
        id_ = std::exchange(other.id_, 0);
    }
    return *this;
}

Subscription::~Subscription() {
    unsubscribe();
}

void Subscription::unsubscribe() noexcept {
    if (id_ == 0) {
        return;
    }
    if (const std::shared_ptr<detail::SubscriptionSource> source = source_.lock()) {
        source->removeSubscription(std::exchange(id_, 0));
    }
    id_ = 0;
}

bool Subscription::active() const noexcept {
    return id_ != 0 && !source_.expired();
}

namespace detail {

Subscription subscribeTo(std::weak_ptr<SubscriptionSource> source, std::uint64_t id) noexcept {
    return Subscription(std::move(source), id);
}

} // namespace detail

} // namespace jewel
