#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

#include <jewel/core/detail/dependency.hpp>
#include <jewel/core/log.hpp>
#include <jewel/core/subscription.hpp>

namespace jewel::detail {

/// Maximum nesting of Property::set inside its own notifications; beyond it the
/// change is treated as a dependency cycle and reported.
inline constexpr int kMaxPropertyReentrancy = 16;

JEWEL_API bool enterPropertyNotification(const void* owner) noexcept;
JEWEL_API void leavePropertyNotification(const void* owner) noexcept;

/// State shared by Property handles and their subscriptions.
template <class T>
class PropertyCore final : public SubscriptionSource,
                           public DependencySource,
                           public std::enable_shared_from_this<PropertyCore<T>> {
public:
    using ValueHandler = std::function<void(const T&)>;
    using ChangedHandler = std::function<void(const T&, const T&)>;

    explicit PropertyCore(T initial) : value_(std::move(initial)) {}

    T get() const {
        recordDependency(dependencyHandle());
        const std::lock_guard<std::mutex> lock(mutex_);
        return value_;
    }

    bool equals(const T& candidate) const {
        const std::lock_guard<std::mutex> lock(mutex_);
        return valuesEqual(value_, candidate);
    }

    void set(T value, bool force) {
        std::optional<T> previous;
        std::optional<T> current;
        std::vector<std::pair<std::uint64_t, ValueHandler>> valueHandlers;
        std::vector<std::pair<std::uint64_t, ChangedHandler>> changedHandlers;

        {
            const std::lock_guard<std::mutex> lock(mutex_);
            if (!force && valuesEqual(value_, value)) {
                return;
            }
            previous.emplace(std::move(value_));
            value_ = std::move(value);
            current.emplace(value_);
            valueHandlers = valueHandlers_;
            changedHandlers = changedHandlers_;
        }

        // A runaway update chain is cut off before it reaches user code again.
        if (!enterPropertyNotification(this)) {
            log(LogLevel::Critical,
                "Property update cycle detected; notifications were dropped");
            return;
        }

        notifyDependents();

        for (const auto& [id, handler] : valueHandlers) {
            (void)id;
            invokeGuarded(handler, *current);
        }
        for (const auto& [id, handler] : changedHandlers) {
            (void)id;
            invokeGuarded(handler, *previous, *current);
        }

        leavePropertyNotification(this);
    }

    Subscription subscribe(ValueHandler handler) {
        const std::lock_guard<std::mutex> lock(mutex_);
        const std::uint64_t id = nextId_++;
        valueHandlers_.emplace_back(id, std::move(handler));
        return makeSubscription(id);
    }

    Subscription subscribeChanged(ChangedHandler handler) {
        const std::lock_guard<std::mutex> lock(mutex_);
        const std::uint64_t id = nextId_++;
        changedHandlers_.emplace_back(id, std::move(handler));
        return makeSubscription(id);
    }

    void removeSubscription(std::uint64_t id) noexcept override {
        const std::lock_guard<std::mutex> lock(mutex_);
        std::erase_if(valueHandlers_, [id](const auto& entry) { return entry.first == id; });
        std::erase_if(changedHandlers_, [id](const auto& entry) { return entry.first == id; });
    }

    void addDependent(const std::weak_ptr<DependencySink>& sink) override {
        const std::lock_guard<std::mutex> lock(dependentsMutex_);
        for (const std::weak_ptr<DependencySink>& existing : dependents_) {
            if (sameOwner(existing, sink)) {
                return;
            }
        }
        dependents_.push_back(sink);
    }

    void removeDependent(const std::weak_ptr<DependencySink>& sink) override {
        const std::lock_guard<std::mutex> lock(dependentsMutex_);
        std::erase_if(dependents_, [&sink](const std::weak_ptr<DependencySink>& existing) {
            return sameOwner(existing, sink);
        });
    }

private:
    std::weak_ptr<DependencySource> dependencyHandle() const noexcept {
        return std::weak_ptr<DependencySource>(const_cast<PropertyCore*>(this)->weak_from_this());
    }

    template <class Handler, class... Args>
    void invokeGuarded(const Handler& handler, Args&&... args) const noexcept {
        try {
            handler(std::forward<Args>(args)...);
        } catch (...) {
            reportUnhandledException(std::current_exception());
        }
    }

    Subscription makeSubscription(std::uint64_t id) {
        return subscribeTo(std::weak_ptr<SubscriptionSource>(this->weak_from_this()), id);
    }

    void notifyDependents() noexcept {
        std::vector<std::shared_ptr<DependencySink>> live;
        {
            const std::lock_guard<std::mutex> lock(dependentsMutex_);
            std::erase_if(dependents_, [](const std::weak_ptr<DependencySink>& sink) {
                return sink.expired();
            });
            live.reserve(dependents_.size());
            for (const std::weak_ptr<DependencySink>& sink : dependents_) {
                if (std::shared_ptr<DependencySink> locked = sink.lock()) {
                    live.push_back(std::move(locked));
                }
            }
        }
        for (const std::shared_ptr<DependencySink>& sink : live) {
            sink->onDependencyChanged();
        }
    }

    mutable std::mutex mutex_;
    T value_;
    std::vector<std::pair<std::uint64_t, ValueHandler>> valueHandlers_;
    std::vector<std::pair<std::uint64_t, ChangedHandler>> changedHandlers_;
    std::uint64_t nextId_ = 1;

    std::mutex dependentsMutex_;
    std::vector<std::weak_ptr<DependencySink>> dependents_;
};

} // namespace jewel::detail
