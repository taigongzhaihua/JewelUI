#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <jewel/core/export.hpp>
#include <jewel/core/log.hpp>
#include <jewel/core/subscription.hpp>

namespace jewel {

enum class AsyncState { Idle, Loading, Success, Error };

JEWEL_API std::string_view toString(AsyncState state) noexcept;

template <class T>
class AsyncValue;

namespace detail {

template <class T>
class AsyncValueCore final : public SubscriptionSource,
                             public std::enable_shared_from_this<AsyncValueCore<T>> {
public:
    using Handler = std::function<void(const AsyncValue<T>&)>;

    struct Snapshot {
        AsyncState state = AsyncState::Idle;
        std::optional<T> value;
        std::string error;
    };

    Snapshot snapshot() const {
        const std::lock_guard<std::mutex> lock(mutex_);
        return snapshot_;
    }

    void setLoading(const AsyncValue<T>& self) {
        update(self, [](Snapshot& snapshot) { snapshot.state = AsyncState::Loading; });
    }

    void setValue(const AsyncValue<T>& self, T value) {
        update(self, [&value](Snapshot& snapshot) {
            snapshot.state = AsyncState::Success;
            snapshot.value = std::move(value);
            snapshot.error.clear();
        });
    }

    void setError(const AsyncValue<T>& self, std::string message) {
        update(self, [&message](Snapshot& snapshot) {
            snapshot.state = AsyncState::Error;
            snapshot.value.reset();
            snapshot.error = std::move(message);
        });
    }

    void reset(const AsyncValue<T>& self) {
        update(self, [](Snapshot& snapshot) {
            snapshot.state = AsyncState::Idle;
            snapshot.value.reset();
            snapshot.error.clear();
        });
    }

    Subscription subscribe(const AsyncValue<T>& self, Handler handler) {
        // Deliver the current state first so a control renders before the next
        // change arrives.
        invoke(self, handler);

        const std::lock_guard<std::mutex> lock(mutex_);
        const std::uint64_t id = nextId_++;
        handlers_.emplace_back(id, std::move(handler));
        return subscribeTo(std::weak_ptr<SubscriptionSource>(this->weak_from_this()), id);
    }

    void removeSubscription(std::uint64_t id) noexcept override {
        const std::lock_guard<std::mutex> lock(mutex_);
        std::erase_if(handlers_, [id](const auto& entry) { return entry.first == id; });
    }

private:
    template <class Mutator>
    void update(const AsyncValue<T>& self, Mutator mutator) {
        std::vector<std::pair<std::uint64_t, Handler>> handlers;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            mutator(snapshot_);
            handlers = handlers_;
        }
        for (const auto& [id, handler] : handlers) {
            (void)id;
            invoke(self, handler);
        }
    }

    void invoke(const AsyncValue<T>& self, const Handler& handler) noexcept {
        try {
            handler(self);
        } catch (...) {
            reportUnhandledException(std::current_exception());
        }
    }

    mutable std::mutex mutex_;
    Snapshot snapshot_;
    std::vector<std::pair<std::uint64_t, Handler>> handlers_;
    std::uint64_t nextId_ = 1;
};

} // namespace detail

/// Observable asynchronous state: Idle -> Loading -> Success or Error.
template <class T>
class AsyncValue {
public:
    using value_type = T;

    AsyncValue() : core_(std::make_shared<detail::AsyncValueCore<T>>()) {}

    AsyncValue(const AsyncValue&) = default;
    AsyncValue& operator=(const AsyncValue&) = default;
    AsyncValue(AsyncValue&&) noexcept = default;
    AsyncValue& operator=(AsyncValue&&) noexcept = default;
    ~AsyncValue() = default;

    AsyncState state() const { return core_->snapshot().state; }
    std::optional<T> value() const { return core_->snapshot().value; }
    std::string error() const { return core_->snapshot().error; }

    void setLoading() const { core_->setLoading(*this); }
    void setValue(T value) const { core_->setValue(*this, std::move(value)); }
    void setError(std::string message) const { core_->setError(*this, std::move(message)); }
    void reset() const { core_->reset(*this); }

    /// Calls the handler with the current state immediately, then on changes.
    [[nodiscard]] Subscription subscribe(std::function<void(const AsyncValue&)> handler) const {
        return core_->subscribe(*this, std::move(handler));
    }

private:
    std::shared_ptr<detail::AsyncValueCore<T>> core_;
};

} // namespace jewel
