#pragma once

/// @file
/// @brief 可观察的异步状态 `AsyncValue<T>`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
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

/// @brief 异步值的状态。
enum class AsyncState {
    Idle,    ///< 尚未开始，或已被重置。
    Loading, ///< 正在加载。
    Success, ///< 加载成功，值可用。
    Error    ///< 加载失败，错误信息可用。
};

/// @brief 异步状态的可读名称。
/// @param[in] state 目标状态。
/// @return 状态名称，例如 `"Loading"`；未知值返回 `"Unknown"`。
JEWEL_API std::string_view toString(AsyncState state) noexcept;

/// @brief 异步值的前向声明。
/// @tparam T 值类型。
template <class T>
class AsyncValue;

/// @brief 异步值的共享状态与订阅分发的内部实现。
namespace detail {

/// @brief 异步值的共享状态：保存快照并向订阅者广播。
///
/// 状态由一把互斥量保护；通知在释放锁后派发，避免回调重入死锁。
///
/// @tparam T 值类型。
/// @par 线程安全
/// 所有公开成员线程安全。
/// @par 生命周期
/// 由 `AsyncValue` 通过 `std::shared_ptr` 共享持有。
template <class T>
class AsyncValueCore final : public SubscriptionSource,
                             public std::enable_shared_from_this<AsyncValueCore<T>> {
public:
    /// @brief 状态变更处理函数。
    using Handler = std::function<void(const AsyncValue<T>&)>;

    /// @brief 一次状态快照。
    struct Snapshot {
        AsyncState state = AsyncState::Idle; ///< 当前状态。
        std::optional<T> value;              ///< 成功时的值。
        std::string error;                   ///< 失败时的错误描述。
    };

    /// @brief 取得当前状态快照。
    /// @return 状态、值与错误的副本。
    Snapshot snapshot() const {
        const std::lock_guard<std::mutex> lock(mutex_);
        return snapshot_;
    }

    /// @brief 切换到加载中状态。
    /// @param[in] self 对外句柄，用于回调。
    void setLoading(const AsyncValue<T>& self) {
        update(self, [](Snapshot& snapshot) { snapshot.state = AsyncState::Loading; });
    }

    /// @brief 切换到成功状态并保存值。
    /// @param[in] self 对外句柄，用于回调。
    /// @param[in] value 成功值。
    void setValue(const AsyncValue<T>& self, T value) {
        update(self, [&value](Snapshot& snapshot) {
            snapshot.state = AsyncState::Success;
            snapshot.value = std::move(value);
            snapshot.error.clear();
        });
    }

    /// @brief 切换到失败状态并保存错误。
    /// @param[in] self 对外句柄，用于回调。
    /// @param[in] message 错误描述。
    void setError(const AsyncValue<T>& self, std::string message) {
        update(self, [&message](Snapshot& snapshot) {
            snapshot.state = AsyncState::Error;
            snapshot.value.reset();
            snapshot.error = std::move(message);
        });
    }

    /// @brief 重置为空闲状态并清除值与错误。
    /// @param[in] self 对外句柄，用于回调。
    void reset(const AsyncValue<T>& self) {
        update(self, [](Snapshot& snapshot) {
            snapshot.state = AsyncState::Idle;
            snapshot.value.reset();
            snapshot.error.clear();
        });
    }

    /// @brief 订阅状态变更，并立即收到一次当前状态。
    /// @param[in] self 对外句柄，传给处理函数。
    /// @param[in] handler 状态处理函数。
    /// @return 订阅句柄，销毁即取消订阅。
    Subscription subscribe(const AsyncValue<T>& self, Handler handler) {
        // 先派发当前状态，让控件在下一次变更到来之前完成首次渲染。
        invoke(self, handler);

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

/// @brief 可观察的异步状态：Idle → Loading → Success 或 Error。
///
/// 句柄按值复制并共享同一份状态；任意副本上的写入都会通知全部订阅者。
///
/// @tparam T 成功值的类型。
/// @par 线程安全
/// 所有成员线程安全；通知在写入线程同步派发。
/// @par 生命周期
/// 最后一个句柄销毁时释放共享状态。
template <class T>
class AsyncValue {
public:
    /// @brief 成功值的类型。
    using value_type = T;

    /// @brief 构造空闲状态的异步值。
    AsyncValue() : core_(std::make_shared<detail::AsyncValueCore<T>>()) {}

    /// @brief 复制句柄，共享同一份状态。
    AsyncValue(const AsyncValue&) = default;

    /// @brief 复制赋值，共享同一份状态。
    /// @return 自身引用。
    AsyncValue& operator=(const AsyncValue&) = default;

    /// @brief 移动句柄。
    AsyncValue(AsyncValue&&) noexcept = default;

    /// @brief 移动赋值句柄。
    /// @return 自身引用。
    AsyncValue& operator=(AsyncValue&&) noexcept = default;

    /// @brief 销毁句柄；最后一个句柄销毁时释放状态。
    ~AsyncValue() = default;

    /// @brief 当前状态。
    /// @return 状态快照。
    AsyncState state() const { return core_->snapshot().state; }

    /// @brief 当前成功值。
    /// @return 成功值的副本；重新加载期间保留上次成功值，失败或重置时为空。
    std::optional<T> value() const { return core_->snapshot().value; }

    /// @brief 当前错误描述。
    /// @return 失败时的错误；重新加载期间保留上次错误，成功或重置时清空。
    std::string error() const { return core_->snapshot().error; }

    /// @brief 切换到加载中状态，不清除已有值或错误。
    void setLoading() const { core_->setLoading(*this); }

    /// @brief 切换到成功状态。
    /// @param[in] value 成功值。
    void setValue(T value) const { core_->setValue(*this, std::move(value)); }

    /// @brief 切换到失败状态。
    /// @param[in] message 错误描述。
    void setError(std::string message) const { core_->setError(*this, std::move(message)); }

    /// @brief 重置为空闲状态。
    void reset() const { core_->reset(*this); }

    /// @brief 订阅状态变更，并立即收到一次当前状态。
    ///
    /// 首次回调在登记订阅之前同步执行，此时调用方还未收到订阅句柄。
    /// @param[in] handler 状态处理函数。
    /// @return 订阅句柄，销毁即取消订阅。
    [[nodiscard]] Subscription subscribe(std::function<void(const AsyncValue&)> handler) const {
        return core_->subscribe(*this, std::move(handler));
    }

private:
    std::shared_ptr<detail::AsyncValueCore<T>> core_;
};

} // namespace jewel
