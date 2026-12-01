#include <jewel/core/observable_object.hpp>

#include <cstdint>
#include <exception>
#include <mutex>
#include <utility>
#include <vector>

#include <jewel/core/log.hpp>

namespace jewel {

struct ObservableObject::Core final : detail::SubscriptionSource {
    using Handler = std::function<void(std::string_view)>;

    void removeSubscription(std::uint64_t id) noexcept override {
        const std::lock_guard<std::mutex> lock(mutex);
        std::erase_if(handlers, [id](const auto& entry) { return entry.first == id; });
    }

    std::mutex mutex;
    std::vector<std::pair<std::uint64_t, Handler>> handlers;
    std::uint64_t nextId = 1;
};

ObservableObject::ObservableObject() : core_(std::make_shared<Core>()) {}

ObservableObject::~ObservableObject() = default;

Subscription ObservableObject::subscribePropertyChanged(std::function<void(std::string_view)> handler) {
    const std::lock_guard<std::mutex> lock(core_->mutex);
    const std::uint64_t id = core_->nextId++;
    core_->handlers.emplace_back(id, std::move(handler));
    return detail::subscribeTo(std::weak_ptr<detail::SubscriptionSource>(core_), id);
}

void ObservableObject::notifyPropertyChanged(std::string_view propertyName) {
    std::vector<std::pair<std::uint64_t, Core::Handler>> handlers;
    {
        const std::lock_guard<std::mutex> lock(core_->mutex);
        handlers = core_->handlers;
    }
    for (const auto& [id, handler] : handlers) {
        (void)id;
        try {
            handler(propertyName);
        } catch (...) {
            detail::reportUnhandledException(std::current_exception());
        }
    }
}

} // namespace jewel
