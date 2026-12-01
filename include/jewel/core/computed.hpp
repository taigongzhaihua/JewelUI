#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

#include <jewel/core/detail/dependency.hpp>
#include <jewel/core/log.hpp>
#include <jewel/core/result.hpp>
#include <jewel/core/subscription.hpp>

namespace jewel {

template <class T>
class Computed;

namespace detail {

inline std::vector<const void*>& evaluationStack() noexcept {
    thread_local std::vector<const void*> stack;
    return stack;
}

inline bool isEvaluating(const void* core) noexcept {
    const std::vector<const void*>& stack = evaluationStack();
    return std::find(stack.begin(), stack.end(), core) != stack.end();
}

inline bool enterEvaluation(const void* core) noexcept {
    if (isEvaluating(core)) {
        return false;
    }
    evaluationStack().push_back(core);
    return true;
}

inline void leaveEvaluation(const void* core) noexcept {
    std::vector<const void*>& stack = evaluationStack();
    if (!stack.empty() && stack.back() == core) {
        stack.pop_back();
    }
}

/// State shared by Computed handles; evaluates on demand and caches until a
/// tracked dependency changes.
template <class T>
class ComputedCore final : public SubscriptionSource,
                           public DependencySink,
                           public DependencySource,
                           public std::enable_shared_from_this<ComputedCore<T>> {
public:
    using ComputeFn = std::function<T()>;
    using ValueHandler = std::function<void(const T&)>;

    explicit ComputedCore(ComputeFn compute) : compute_(std::move(compute)) {}

    T get() const {
        recordDependency(dependencyHandle());
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            if (!dirty_ && cached_.has_value()) {
                return *cached_;
            }
        }
        return evaluate();
    }

    Subscription subscribe(ValueHandler handler) {
        // Evaluate once so dependencies are attached before the first change,
        // otherwise a subscriber created ahead of the first read would never
        // hear about updates.
        try {
            (void)get();
        } catch (...) {
            reportUnhandledException(std::current_exception());
        }

        const std::lock_guard<std::mutex> lock(mutex_);
        const std::uint64_t id = nextId_++;
        handlers_.emplace_back(id, std::move(handler));
        return subscribeTo(std::weak_ptr<SubscriptionSource>(this->weak_from_this()), id);
    }

    void removeSubscription(std::uint64_t id) noexcept override {
        const std::lock_guard<std::mutex> lock(mutex_);
        std::erase_if(handlers_, [id](const auto& entry) { return entry.first == id; });
    }

    void onDependencyChanged() noexcept override {
        bool hasHandlers = false;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            dirty_ = true;
            hasHandlers = !handlers_.empty();
        }

        // Computeds built on top of this one must recompute as well.
        notifyDependents();

        if (!hasHandlers || isEvaluating(this)) {
            return;
        }

        try {
            const T value = evaluate();

            std::vector<std::pair<std::uint64_t, ValueHandler>> handlers;
            {
                const std::lock_guard<std::mutex> lock(mutex_);
                if (published_.has_value() && valuesEqual(*published_, value)) {
                    return;
                }
                published_ = value;
                handlers = handlers_;
            }
            for (const auto& [id, handler] : handlers) {
                (void)id;
                try {
                    handler(value);
                } catch (...) {
                    reportUnhandledException(std::current_exception());
                }
            }
        } catch (...) {
            reportUnhandledException(std::current_exception());
        }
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
    T evaluate() const {
        if (isEvaluating(this)) {
            throw LogicError("Computed cycle detected: a computed depends on itself");
        }

        const std::lock_guard<std::mutex> computeLock(computeMutex_);
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            if (!dirty_ && cached_.has_value()) {
                return *cached_;
            }
        }

        if (!enterEvaluation(this)) {
            throw LogicError("Computed cycle detected: a computed depends on itself");
        }
        struct StackScope {
            const void* core;
            ~StackScope() { leaveEvaluation(core); }
        } stackScope{this};

        detachDependencies();

        DependencyTracker tracker;
        std::optional<T> result;
        try {
            const ScopedDependencyTracker scope(tracker);
            result.emplace(compute_());
        } catch (...) {
            // Stay dirty so the next read retries; sources are re-attached then.
            attachDependencies(tracker.take());
            throw;
        }
        attachDependencies(tracker.take());

        T value;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            cached_ = std::move(result);
            dirty_ = false;
            value = *cached_;
        }
        return value;
    }

    void attachDependencies(const std::vector<std::weak_ptr<DependencySource>>& sources) const {
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            dependencies_ = sources;
        }
        const std::weak_ptr<DependencySink> self = dependencySink();
        for (const std::weak_ptr<DependencySource>& source : sources) {
            if (const std::shared_ptr<DependencySource> locked = source.lock()) {
                locked->addDependent(self);
            }
        }
    }

    void detachDependencies() const {
        std::vector<std::weak_ptr<DependencySource>> previous;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            previous.swap(dependencies_);
        }
        const std::weak_ptr<DependencySink> self = dependencySink();
        for (const std::weak_ptr<DependencySource>& source : previous) {
            if (const std::shared_ptr<DependencySource> locked = source.lock()) {
                locked->removeDependent(self);
            }
        }
    }

    std::weak_ptr<DependencySource> dependencyHandle() const noexcept {
        return std::weak_ptr<DependencySource>(const_cast<ComputedCore*>(this)->weak_from_this());
    }

    std::weak_ptr<DependencySink> dependencySink() const noexcept {
        return std::weak_ptr<DependencySink>(const_cast<ComputedCore*>(this)->weak_from_this());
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
    mutable std::mutex computeMutex_;
    ComputeFn compute_;
    mutable std::optional<T> cached_;
    mutable std::optional<T> published_;
    mutable bool dirty_ = true;
    std::vector<std::pair<std::uint64_t, ValueHandler>> handlers_;
    std::uint64_t nextId_ = 1;

    mutable std::mutex dependentsMutex_;
    mutable std::vector<std::weak_ptr<DependencySource>> dependencies_;
    std::vector<std::weak_ptr<DependencySink>> dependents_;
};

struct ComputedAccess {
    template <class T>
    static std::weak_ptr<ComputedCore<T>> core(const Computed<T>& computed) noexcept {
        return computed.core_;
    }
};

} // namespace detail

/// Lazily evaluated value derived from properties and other computeds.
///
/// Reads inside the callable are tracked; a dependency change marks the value
/// dirty and notifies subscribers with the recomputed value. Evaluation
/// happens on the thread that reads or is notifying, guarded per instance.
template <class T>
class Computed {
public:
    using value_type = T;

    Computed(const Computed&) = delete;
    Computed& operator=(const Computed&) = delete;
    Computed(Computed&&) noexcept = default;
    Computed& operator=(Computed&&) noexcept = default;
    ~Computed() = default;

    /// Recomputes when a dependency changed since the last read.
    T get() const { return core_->get(); }

    [[nodiscard]] Subscription subscribe(std::function<void(const T&)> handler) {
        return core_->subscribe(std::move(handler));
    }

private:
    explicit Computed(std::shared_ptr<detail::ComputedCore<T>> core) noexcept
        : core_(std::move(core)) {}

    std::shared_ptr<detail::ComputedCore<T>> core_;

    friend struct detail::ComputedAccess;

    template <class F>
    friend auto computed(F&& fn);
};

/// Creates a computed value from a callable.
template <class F>
auto computed(F&& fn) {
    using T = std::invoke_result_t<F>;
    return Computed<T>(
        std::make_shared<detail::ComputedCore<T>>(std::forward<F>(fn)));
}

} // namespace jewel
