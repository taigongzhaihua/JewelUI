#pragma once

/// @file
/// @brief 属性存储、依赖追踪与订阅分发的内部接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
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

/// @brief `Property::set` 在自身通知中重入的最大深度。
///
/// 超过该深度视为依赖环，丢弃本次通知并记录严重日志。
inline constexpr int kMaxPropertyReentrancy = 16;

/// @brief 进入一次属性通知。
/// @param[in] owner 属性核心地址，用于识别重入。
/// @return 未超过重入上限时为 `true`；超过时返回 `false` 且不记录。
JEWEL_API bool enterPropertyNotification(const void* owner) noexcept;

/// @brief 离开一次属性通知。
/// @param[in] owner 属性核心地址。
JEWEL_API void leavePropertyNotification(const void* owner) noexcept;

/// @brief 属性句柄与订阅共享的状态。
///
/// 值与订阅表由一把互斥量保护；通知在释放锁后派发，避免回调重入死锁。
///
/// @tparam T 值类型。
/// @par 线程安全
/// 所有公开成员线程安全。
/// @par 生命周期
/// 由 `Property` 通过 `std::shared_ptr` 共享持有。
template <class T>
class PropertyCore final : public SubscriptionSource,
                           public DependencySource,
                           public std::enable_shared_from_this<PropertyCore<T>> {
public:
    /// @brief 值变更处理函数。
    using ValueHandler = std::function<void(const T&)>;

    /// @brief 带旧值的变更处理函数。
    using ChangedHandler = std::function<void(const T&, const T&)>;

    /// @brief 以初值构造属性核心。
    /// @param[in] initial 属性初值。
    explicit PropertyCore(T initial) : value_(std::move(initial)) {}

    /// @brief 读取当前值并登记依赖。
    /// @return 当前值的副本。
    T get() const {
        recordDependency(dependencyHandle());
        const std::lock_guard<std::mutex> lock(mutex_);
        return value_;
    }

    /// @brief 比较当前值与候选值。
    /// @param[in] candidate 待比较的值。
    /// @return 相等时为 `true`；没有相等比较时始终为 `false`。
    bool equals(const T& candidate) const {
        const std::lock_guard<std::mutex> lock(mutex_);
        return valuesEqual(value_, candidate);
    }

    /// @brief 写入新值并按需通知。
    /// @param[in] value 新值。
    /// @param[in] force 为 `true` 时即使值未变化也通知。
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

        // 失控的更新链在再次进入用户代码之前被截断。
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

    /// @brief 订阅值变更。
    /// @param[in] handler 收到新值的处理函数。
    /// @return 订阅句柄，销毁即取消订阅。
    Subscription subscribe(ValueHandler handler) {
        const std::lock_guard<std::mutex> lock(mutex_);
        const std::uint64_t id = nextId_++;
        valueHandlers_.emplace_back(id, std::move(handler));
        return makeSubscription(id);
    }

    /// @brief 订阅值变更并同时收到旧值。
    /// @param[in] handler 收到旧值与新值的处理函数。
    /// @return 订阅句柄，销毁即取消订阅。
    Subscription subscribeChanged(ChangedHandler handler) {
        const std::lock_guard<std::mutex> lock(mutex_);
        const std::uint64_t id = nextId_++;
        changedHandlers_.emplace_back(id, std::move(handler));
        return makeSubscription(id);
    }

    /// @brief 移除一个订阅。
    /// @param[in] id 订阅标识。
    void removeSubscription(std::uint64_t id) noexcept override {
        const std::lock_guard<std::mutex> lock(mutex_);
        std::erase_if(valueHandlers_, [id](const auto& entry) { return entry.first == id; });
        std::erase_if(changedHandlers_, [id](const auto& entry) { return entry.first == id; });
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
