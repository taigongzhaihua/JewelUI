#pragma once

/// @file
/// @brief 线程安全、可订阅结构变更的列表 `ObservableCollection<T>`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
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

/// @brief 集合结构变更的种类。
enum class CollectionChangeKind {
    Add,     ///< 在 `index` 处插入 `count` 个元素。
    Remove,  ///< 从 `index` 起移除 `count` 个元素。
    Replace, ///< 替换 `index` 处的元素。
    Move,    ///< 把 `index` 处的元素移动到 `newIndex`。
    Reset    ///< 清空全部元素。
};

/// @brief 一次结构变更的描述。
struct CollectionChange {
    CollectionChangeKind kind = CollectionChangeKind::Reset; ///< 变更种类。
    std::size_t index = 0;                                   ///< 起始下标。
    std::size_t count = 0;                                   ///< 受影响的元素数量。
    std::size_t newIndex = 0;                                ///< `Move` 的目标下标。
};

/// @brief 集合状态与订阅分发的内部实现。
namespace detail {

/// @brief 集合的共享状态：存储元素并向订阅者与依赖方广播变更。
///
/// 所有状态由一把互斥量保护；通知在释放锁之后派发，避免回调重入死锁。
/// 回调抛出的异常通过未处理异常钩子报告。
///
/// @tparam T 元素类型。
/// @par 线程安全
/// 所有公开成员线程安全。
/// @par 生命周期
/// 由 `ObservableCollection` 通过 `std::shared_ptr` 共享持有。
template <class T>
class CollectionCore final : public SubscriptionSource,
                             public DependencySource,
                             public std::enable_shared_from_this<CollectionCore<T>> {
public:
    /// @brief 结构变更处理函数。
    using ChangeHandler = std::function<void(const CollectionChange&)>;

    /// @brief 当前元素数量。
    /// @return 元素数量。
    std::size_t size() const noexcept {
        const std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

    /// @brief 取得一致的元素副本。
    ///
    /// 读取会登记一次依赖，供计算值追踪集合变化。
    /// @return 元素副本。
    std::vector<T> snapshot() const {
        recordDependency(dependencyHandle());
        const std::lock_guard<std::mutex> lock(mutex_);
        return items_;
    }

    /// @brief 在末尾追加一个元素。
    /// @param[in] value 新元素。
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

    /// @brief 在指定位置插入一个元素。
    /// @param[in] index 插入位置，取值范围 `[0, size()]`。
    /// @param[in] value 新元素。
    /// @throws LogicError `index` 超出范围时。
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

    /// @brief 从指定位置移除若干元素。
    /// @param[in] index 起始下标。
    /// @param[in] count 移除数量；为 0 时不做任何事。
    /// @throws LogicError 范围超出集合时。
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

    /// @brief 替换指定位置的元素。
    /// @param[in] index 目标下标。
    /// @param[in] value 新元素。
    /// @throws LogicError `index` 超出范围时。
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

    /// @brief 把一个元素移动到新位置。
    /// @param[in] from 源下标。
    /// @param[in] to 目标下标。
    /// @throws LogicError 任一下标超出范围时。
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

    /// @brief 清空集合；集合为空时不发通知。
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

    /// @brief 订阅结构变更。
    /// @param[in] handler 变更处理函数。
    /// @return 订阅句柄，销毁即取消订阅。
    Subscription subscribe(ChangeHandler handler) {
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

/// @brief 报告结构变更的线程安全列表。
///
/// @tparam T 元素类型。
/// @par 线程安全
/// 所有成员线程安全；变更通知在写入线程同步派发。
/// @par 生命周期
/// 集合拥有自己的存储；订阅在集合销毁时自动失效。
template <class T>
class ObservableCollection {
public:
    /// @brief 构造空集合。
    ObservableCollection() = default;

    /// @brief 禁止复制：集合身份与订阅不可复制。
    ObservableCollection(const ObservableCollection&) = delete;

    /// @brief 禁止复制赋值：集合身份与订阅不可复制。
    ObservableCollection& operator=(const ObservableCollection&) = delete;

    /// @brief 禁止移动：订阅者持有原地址。
    ObservableCollection(ObservableCollection&&) = delete;

    /// @brief 禁止移动赋值：订阅者持有原地址。
    ObservableCollection& operator=(ObservableCollection&&) = delete;

    /// @brief 销毁集合并结束全部订阅。
    ~ObservableCollection() = default;

    /// @brief 在末尾追加一个元素。
    /// @param[in] value 新元素。
    void add(T value) { core_->add(std::move(value)); }

    /// @brief 在指定位置插入一个元素。
    /// @param[in] index 插入位置，取值范围 `[0, size()]`。
    /// @param[in] value 新元素。
    /// @throws LogicError 插入位置大于 `size()` 时。
    void insert(std::size_t index, T value) { core_->insert(index, std::move(value)); }

    /// @brief 从指定位置移除若干元素。
    /// @param[in] index 起始下标。
    /// @param[in] count 移除数量；为 0 时不检查下标，也不发送通知。
    /// @throws LogicError 非空移除范围超出集合时。
    void removeAt(std::size_t index, std::size_t count = 1) { core_->removeAt(index, count); }

    /// @brief 替换指定位置的元素。
    /// @param[in] index 目标下标。
    /// @param[in] value 新元素。
    /// @throws LogicError 下标不小于 `size()` 时。
    void replace(std::size_t index, T value) { core_->replace(index, std::move(value)); }

    /// @brief 把元素移动到新位置。
    /// @param[in] from 源下标。
    /// @param[in] to 移动完成后的下标；与源下标相同时直接返回。
    /// @throws LogicError 两下标不同且任一下标不小于 `size()` 时。
    void move(std::size_t from, std::size_t to) { core_->move(from, to); }

    /// @brief 清空集合；仅在原集合非空时发送一次 `Reset` 通知。
    void clear() { core_->clear(); }

    /// @brief 当前元素数量。
    ///
    /// 单独调用不会登记计算依赖。需跟踪数量变化时，在计算函数中读取 `snapshot()`。
    /// @return 元素数量。
    std::size_t size() const noexcept { return core_->size(); }

    /// @brief 取得一致的元素副本。
    /// @return 元素副本。
    /// @par 线程安全
    /// 可在任意线程调用。
    std::vector<T> snapshot() const { return core_->snapshot(); }

    /// @brief 订阅结构变更。
    /// @param[in] handler 变更处理函数。
    /// @return 订阅句柄，销毁即取消订阅。
    [[nodiscard]] Subscription subscribe(std::function<void(const CollectionChange&)> handler) {
        return core_->subscribe(std::move(handler));
    }

private:
    std::shared_ptr<detail::CollectionCore<T>> core_ =
        std::make_shared<detail::CollectionCore<T>>();
};

} // namespace jewel
