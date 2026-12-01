#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

#include <jewel/core/detail/dependency.hpp>
#include <jewel/core/log.hpp>
#include <jewel/core/result.hpp>
#include <jewel/core/subscription.hpp>

namespace jewel {

enum class CollectionChangeKind { Add, Remove, Replace, Move, Reset };

/// One structural change. `count` is the number of affected items and
/// `newIndex` is the destination of a Move; Reset clears everything.
struct CollectionChange {
    CollectionChangeKind kind = CollectionChangeKind::Reset;
    std::size_t index = 0;
    std::size_t count = 0;
    std::size_t newIndex = 0;
};

namespace detail {

template <class T>
class CollectionCore final : public SubscriptionSource,
                             public DependencySource,
                             public std::enable_shared_from_this<CollectionCore<T>> {
public:
    using ChangeHandler = std::function<void(const CollectionChange&)>;

    std::size_t size() const noexcept {
        const std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

    std::vector<T> snapshot() const {
        recordDependency(dependencyHandle());
        const std::lock_guard<std::mutex> lock(mutex_);
        return items_;
    }

    void add(T value) {
        CollectionChange change{CollectionChangeKind::Add, 0, 1, 0};
        std::vector<std::pair<std::uint64_t, ChangeHandler>> handlers;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            items_.push_back(std::move(value));
            change.index = items_.size() - 1;
            handlers = handlers_;
        }
        publish(change, handlers);
    }

    void insert(std::size_t index, T value) {
        CollectionChange change{CollectionChangeKind::Add, index, 1, 0};
        std::vector<std::pair<std::uint64_t, ChangeHandler>> handlers;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            requireIndex(index, items_.size());
            items_.insert(items_.begin() + static_cast<std::ptrdiff_t>(index), std::move(value));
            handlers = handlers_;
        }
        publish(change, handlers);
    }

    void removeAt(std::size_t index, std::size_t count = 1) {
        if (count == 0) {
            return;
        }
        CollectionChange change{CollectionChangeKind::Remove, index, count, 0};
        std::vector<std::pair<std::uint64_t, ChangeHandler>> handlers;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            if (index >= items_.size() || count > items_.size() - index) {
                throw LogicError("ObservableCollection::removeAt range is out of bounds");
            }
            items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(index),
                         items_.begin() + static_cast<std::ptrdiff_t>(index + count));
            handlers = handlers_;
        }
        publish(change, handlers);
    }

    void replace(std::size_t index, T value) {
        CollectionChange change{CollectionChangeKind::Replace, index, 1, 0};
        std::vector<std::pair<std::uint64_t, ChangeHandler>> handlers;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            if (index >= items_.size()) {
                throw LogicError("ObservableCollection::replace index is out of bounds");
            }
            items_[index] = std::move(value);
            handlers = handlers_;
        }
        publish(change, handlers);
    }

    void move(std::size_t from, std::size_t to) {
        if (from == to) {
            return;
        }
        CollectionChange change{CollectionChangeKind::Move, from, 1, to};
        std::vector<std::pair<std::uint64_t, ChangeHandler>> handlers;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            if (from >= items_.size() || to >= items_.size()) {
                throw LogicError("ObservableCollection::move index is out of bounds");
            }
            T item = std::move(items_[from]);
            items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(from));
            items_.insert(items_.begin() + static_cast<std::ptrdiff_t>(to), std::move(item));
            handlers = handlers_;
        }
        publish(change, handlers);
    }

    void clear() {
        CollectionChange change{CollectionChangeKind::Reset, 0, 0, 0};
        std::vector<std::pair<std::uint64_t, ChangeHandler>> handlers;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            change.count = items_.size();
            items_.clear();
            handlers = handlers_;
        }
        if (change.count == 0) {
            return;
        }
        publish(change, handlers);
    }

    Subscription subscribe(ChangeHandler handler) {
        const std::lock_guard<std::mutex> lock(mutex_);
        const std::uint64_t id = nextId_++;
        handlers_.emplace_back(id, std::move(handler));
        return subscribeTo(std::weak_ptr<SubscriptionSource>(this->weak_from_this()), id);
    }

    void removeSubscription(std::uint64_t id) noexcept override {
        const std::lock_guard<std::mutex> lock(mutex_);
        std::erase_if(handlers_, [id](const auto& entry) { return entry.first == id; });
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
        return std::weak_ptr<DependencySource>(const_cast<CollectionCore*>(this)->weak_from_this());
    }

    static void requireIndex(std::size_t index, std::size_t maximum) {
        if (index > maximum) {
            throw LogicError("ObservableCollection index is out of bounds");
        }
    }

    void publish(const CollectionChange& change,
                 const std::vector<std::pair<std::uint64_t, ChangeHandler>>& handlers) noexcept {
        std::vector<std::shared_ptr<DependencySink>> dependents;
        {
            const std::lock_guard<std::mutex> lock(dependentsMutex_);
            std::erase_if(dependents_, [](const std::weak_ptr<DependencySink>& sink) {
                return sink.expired();
            });
            for (const std::weak_ptr<DependencySink>& sink : dependents_) {
                if (std::shared_ptr<DependencySink> locked = sink.lock()) {
                    dependents.push_back(std::move(locked));
                }
            }
        }
        for (const std::shared_ptr<DependencySink>& sink : dependents) {
            sink->onDependencyChanged();
        }

        for (const auto& [id, handler] : handlers) {
            (void)id;
            try {
                handler(change);
            } catch (...) {
                reportUnhandledException(std::current_exception());
            }
        }
    }

    mutable std::mutex mutex_;
    std::vector<T> items_;
    std::vector<std::pair<std::uint64_t, ChangeHandler>> handlers_;
    std::uint64_t nextId_ = 1;

    std::mutex dependentsMutex_;
    std::vector<std::weak_ptr<DependencySink>> dependents_;
};

} // namespace detail

/// Thread-safe list that reports structural changes.
template <class T>
class ObservableCollection {
public:
    ObservableCollection() = default;
    ObservableCollection(const ObservableCollection&) = delete;
    ObservableCollection& operator=(const ObservableCollection&) = delete;
    ObservableCollection(ObservableCollection&&) = delete;
    ObservableCollection& operator=(ObservableCollection&&) = delete;
    ~ObservableCollection() = default;

    void add(T value) { core_->add(std::move(value)); }
    void insert(std::size_t index, T value) { core_->insert(index, std::move(value)); }
    void removeAt(std::size_t index, std::size_t count = 1) { core_->removeAt(index, count); }
    void replace(std::size_t index, T value) { core_->replace(index, std::move(value)); }
    void move(std::size_t from, std::size_t to) { core_->move(from, to); }
    void clear() { core_->clear(); }

    std::size_t size() const noexcept { return core_->size(); }

    /// Consistent copy; callable from any thread.
    std::vector<T> snapshot() const { return core_->snapshot(); }

    [[nodiscard]] Subscription subscribe(std::function<void(const CollectionChange&)> handler) {
        return core_->subscribe(std::move(handler));
    }

private:
    std::shared_ptr<detail::CollectionCore<T>> core_ =
        std::make_shared<detail::CollectionCore<T>>();
};

} // namespace jewel
