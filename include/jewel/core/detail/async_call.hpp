#pragma once

/// @file
/// @brief 协程异步调用的完成槽与等待器。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <coroutine>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

namespace jewel::detail {

/// @brief 等待器与工作线程共享的完成槽。
///
/// @tparam T 成功值类型。
/// @par 线程安全
/// 所有成员线程安全；完成与挂起由同一把互斥量协调。
template <class T>
class AsyncCallState {
public:
    /// @brief 保存成功值；应在 `complete()` 之前调用。
    /// @param[in] value 成功值。
    void setValue(T value) {
        const std::lock_guard<std::mutex> lock(mutex_);
        value_.emplace(std::move(value));
    }

    /// @brief 保存错误；应在 `complete()` 之前调用。
    /// @param[in] error 捕获到的异常。
    void setError(std::exception_ptr error) noexcept {
        const std::lock_guard<std::mutex> lock(mutex_);
        error_ = std::move(error);
    }

    /// @brief 标记完成并恢复等待中的协程（如果有）。
    void complete() noexcept {
        std::function<void()> continuation;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            completed_ = true;
            continuation = std::move(continuation_);
        }
        if (continuation) {
            continuation();
        }
    }

    /// @brief 取出结果；有错误时重新抛出。
    /// @return 成功值的副本。
    /// @throws 工作线程保存的异常。
    T take() {
        std::exception_ptr error;
        std::optional<T> value;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            error = error_;
            value = std::move(value_);
        }
        if (error != nullptr) {
            std::rethrow_exception(error);
        }
        return std::move(*value);
    }

    /// @brief 等待器查询是否已经完成。
    /// @return 已完成时为 `true`。
    bool awaitReady() const noexcept {
        const std::lock_guard<std::mutex> lock(mutex_);
        return completed_;
    }

    /// @brief 等待器尝试挂起协程。
    /// @param[in] handle 待恢复的协程句柄。
    /// @return 需要挂起时为 `true`；已完成时返回 `false`。
    bool awaitSuspend(std::coroutine_handle<> handle) noexcept {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (completed_) {
            return false;
        }
        continuation_ = [handle] { handle.resume(); };
        return true;
    }

private:
    mutable std::mutex mutex_;
    std::optional<T> value_;
    std::exception_ptr error_;
    bool completed_ = false;
    std::function<void()> continuation_;
};

/// @brief 无成功值的完成槽特化。
template <>
class AsyncCallState<void> {
public:
    /// @brief 保存错误；应在 `complete()` 之前调用。
    /// @param[in] error 捕获到的异常。
    void setError(std::exception_ptr error) noexcept {
        const std::lock_guard<std::mutex> lock(mutex_);
        error_ = std::move(error);
    }

    /// @brief 标记完成并恢复等待中的协程（如果有）。
    void complete() noexcept {
        std::function<void()> continuation;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            completed_ = true;
            continuation = std::move(continuation_);
        }
        if (continuation) {
            continuation();
        }
    }

    /// @brief 确认完成；有错误时重新抛出。
    /// @throws 工作线程保存的异常。
    void take() {
        std::exception_ptr error;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            error = error_;
        }
        if (error != nullptr) {
            std::rethrow_exception(error);
        }
    }

    /// @brief 等待器查询是否已经完成。
    /// @return 已完成时为 `true`。
    bool awaitReady() const noexcept {
        const std::lock_guard<std::mutex> lock(mutex_);
        return completed_;
    }

    /// @brief 等待器尝试挂起协程。
    /// @param[in] handle 待恢复的协程句柄。
    /// @return 需要挂起时为 `true`；已完成时返回 `false`。
    bool awaitSuspend(std::coroutine_handle<> handle) noexcept {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (completed_) {
            return false;
        }
        continuation_ = [handle] { handle.resume(); };
        return true;
    }

private:
    mutable std::mutex mutex_;
    std::exception_ptr error_;
    bool completed_ = false;
    std::function<void()> continuation_;
};

/// @brief 挂起调用方，直到完成槽被填写。
/// @tparam T 成功值类型。
template <class T>
class AsyncCallAwaiter {
public:
    /// @brief 以完成槽构造等待器。
    /// @param[in] state 共享完成槽。
    explicit AsyncCallAwaiter(std::shared_ptr<AsyncCallState<T>> state) noexcept
        : state_(std::move(state)) {}

    /// @brief 查询是否已可恢复。
    /// @return 已完成时为 `true`。
    bool await_ready() const noexcept { return state_->awaitReady(); }

    /// @brief 注册恢复回调。
    /// @param[in] handle 待恢复的协程句柄。
    /// @return 需要挂起时为 `true`。
    bool await_suspend(std::coroutine_handle<> handle) noexcept {
        return state_->awaitSuspend(handle);
    }

    /// @brief 取出结果。
    /// @return 成功值。
    /// @throws 工作线程保存的异常。
    T await_resume() { return state_->take(); }

private:
    std::shared_ptr<AsyncCallState<T>> state_;
};

/// @brief 无成功值的等待器特化。
template <>
class AsyncCallAwaiter<void> {
public:
    /// @brief 以完成槽构造等待器。
    /// @param[in] state 共享完成槽。
    explicit AsyncCallAwaiter(std::shared_ptr<AsyncCallState<void>> state) noexcept
        : state_(std::move(state)) {}

    /// @brief 查询是否已可恢复。
    /// @return 已完成时为 `true`。
    bool await_ready() const noexcept { return state_->awaitReady(); }

    /// @brief 注册恢复回调。
    /// @param[in] handle 待恢复的协程句柄。
    /// @return 需要挂起时为 `true`。
    bool await_suspend(std::coroutine_handle<> handle) noexcept {
        return state_->awaitSuspend(handle);
    }

    /// @brief 确认完成。
    /// @throws 工作线程保存的异常。
    void await_resume() { state_->take(); }

private:
    std::shared_ptr<AsyncCallState<void>> state_;
};

} // namespace jewel::detail
