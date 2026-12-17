#pragma once

/// @file
/// @brief 惰性求值、自动追踪依赖的 `Computed<T>`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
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

/// @brief 计算值的前向声明。
/// @tparam T 值类型。
template <class T>
class Computed;

/// @brief 计算值求值与依赖追踪的内部支撑。
namespace detail {

/// @brief 当前线程的求值栈。
/// @return 线程局部的求值栈，用于检测循环依赖。
inline std::vector<const void*>& evaluationStack() noexcept {
    thread_local std::vector<const void*> stack;
    return stack;
}

/// @brief 判断某个计算值是否正在当前线程求值。
/// @param[in] core 计算值核心地址。
/// @return 正在求值时为 `true`。
inline bool isEvaluating(const void* core) noexcept {
    const std::vector<const void*>& stack = evaluationStack();
    return std::find(stack.begin(), stack.end(), core) != stack.end();
}

/// @brief 把计算值压入当前线程的求值栈。
/// @param[in] core 计算值核心地址。
/// @return 成功压栈时为 `true`；已在该栈中时返回 `false`。
inline bool enterEvaluation(const void* core) noexcept {
    if (isEvaluating(core)) {
        return false;
    }
    evaluationStack().push_back(core);
    return true;
}

/// @brief 从求值栈弹出计算值。
/// @param[in] core 计算值核心地址；必须位于栈顶。
inline void leaveEvaluation(const void* core) noexcept {
    std::vector<const void*>& stack = evaluationStack();
    if (!stack.empty() && stack.back() == core) {
        stack.pop_back();
    }
}

/// @brief 计算值句柄共享的状态：按需求值并缓存，直到被追踪的依赖变化。
///
/// @tparam T 值类型。
/// @par 线程安全
/// 状态与求值分别由互斥量保护；可在任意线程读取。
/// @par 生命周期
/// 由 `Computed` 通过 `std::shared_ptr` 共享持有。
template <class T>
class ComputedCore final : public SubscriptionSource,
                           public DependencySink,
                           public DependencySource,
                           public std::enable_shared_from_this<ComputedCore<T>> {
public:
    /// @brief 计算函数类型。
    using ComputeFn = std::function<T()>;

    /// @brief 值变更处理函数类型。
    using ValueHandler = std::function<void(const T&)>;

    /// @brief 以计算函数构造核心状态。
    /// @param[in] compute 计算函数；不得为空。
    explicit ComputedCore(ComputeFn compute) : compute_(std::move(compute)) {}

    /// @brief 读取当前值，必要时重新计算。
    /// @return 当前值。
    /// @throws LogicError 检测到循环依赖时。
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

    /// @brief 订阅值变更。
    ///
    /// 首次求值会立即执行，以便在第一次变更前建立依赖；否则先订阅后读取的
    /// 调用方会错过更新。
    /// @param[in] handler 值处理函数。
    /// @return 订阅句柄，销毁即取消订阅。
    Subscription subscribe(ValueHandler handler) {
        // 先求值一次，在第一次变更之前挂上依赖；否则先订阅、后读取的
        // 调用方将永远收不到更新。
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

    /// @brief 移除一个订阅。
    /// @param[in] id 订阅标识。
    void removeSubscription(std::uint64_t id) noexcept override {
        const std::lock_guard<std::mutex> lock(mutex_);
        std::erase_if(handlers_, [id](const auto& entry) { return entry.first == id; });
    }

    /// @brief 依赖变化时标记为脏并按需通知订阅者。
    ///
    /// 同时把变更传播给依赖本计算值的其他计算值。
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

    /// @brief 登记一个依赖方；同一所有者只登记一次。
    /// @param[in] sink 依赖方弱引用。
    void addDependent(const std::weak_ptr<DependencySink>& sink) override {
        const std::lock_guard<std::mutex> lock(dependentsMutex_);
        for (const std::weak_ptr<DependencySink>& existing : dependents_) {
            if (sameOwner(existing, sink)) {
                return;
            }
        }
        dependents_.push_back(sink);
    }

    /// @brief 移除一个依赖方。
    /// @param[in] sink 依赖方弱引用。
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

/// @brief 计算值内部访问入口。
struct ComputedAccess {
    /// @brief 取得计算值底层核心的弱引用。
    /// @tparam T 值类型。
    /// @param[in] computed 目标计算值。
    /// @return 核心状态的弱引用；计算值销毁后失效。
    template <class T>
    static std::weak_ptr<ComputedCore<T>> core(const Computed<T>& computed) noexcept {
        return computed.core_;
    }
};

} // namespace detail

/// @brief 由属性与其他计算值惰性求出的值。
///
/// 计算函数内部的读取会被追踪；依赖变化时把值标记为脏，并向订阅者通知
/// 重新计算后的值。求值发生在读取或通知的线程上，并按实例加锁。
///
/// @tparam T 值类型。
/// @par 线程安全
/// `get()` 与 `subscribe()` 可在任意线程调用。
/// @par 生命周期
/// 句柄共享核心状态；最后一个句柄销毁时释放。
template <class T>
class Computed {
public:
    /// @brief 值类型。
    using value_type = T;

    /// @brief 禁止复制：计算值身份与订阅不可复制。
    Computed(const Computed&) = delete;

    /// @brief 禁止复制赋值：计算值身份与订阅不可复制。
    Computed& operator=(const Computed&) = delete;

    /// @brief 移动计算值句柄。
    Computed(Computed&&) noexcept = default;

    /// @brief 移动赋值计算值句柄。
    /// @return 自身引用。
    Computed& operator=(Computed&&) noexcept = default;

    /// @brief 销毁句柄；最后一个句柄销毁时释放核心状态。
    ~Computed() = default;

    /// @brief 读取当前值；自上次读取后依赖变化时重新计算。
    /// @return 当前值。
    /// @throws LogicError 在当前求值链中检测到循环依赖时。
    T get() const { return core_->get(); }

    /// @brief 订阅值变更。
    ///
    /// 注册时读取一次以建立依赖，不向新订阅者推送初值。依赖变化后在通知线程求值。
    /// @param[in] handler 值处理函数。
    /// @return 订阅句柄，销毁即取消订阅。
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

/// @brief 由可调用对象创建计算值。
/// @tparam F 可调用对象类型，返回值即计算值类型。
/// @param[in] fn 计算函数。
/// @return 新的计算值句柄。
template <class F>
auto computed(F&& fn) {
    using T = std::invoke_result_t<F>;
    return Computed<T>(
        std::make_shared<detail::ComputedCore<T>>(std::forward<F>(fn)));
}

} // namespace jewel
