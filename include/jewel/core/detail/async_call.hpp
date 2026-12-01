#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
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

/// Completion slot shared by an awaiter and the thread that runs the work.
template <class T>
class AsyncCallState {
public:
    void setValue(T value) {
        const std::lock_guard<std::mutex> lock(mutex_);
        value_.emplace(std::move(value));
    }

    void setError(std::exception_ptr error) noexcept {
        const std::lock_guard<std::mutex> lock(mutex_);
        error_ = std::move(error);
    }

    /// Completes the call and resumes the awaiting coroutine, if any.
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

    bool awaitReady() const noexcept {
        const std::lock_guard<std::mutex> lock(mutex_);
        return completed_;
    }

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

template <>
class AsyncCallState<void> {
public:
    void setError(std::exception_ptr error) noexcept {
        const std::lock_guard<std::mutex> lock(mutex_);
        error_ = std::move(error);
    }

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

    bool awaitReady() const noexcept {
        const std::lock_guard<std::mutex> lock(mutex_);
        return completed_;
    }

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

/// Suspends the caller until the completion slot is filled.
template <class T>
class AsyncCallAwaiter {
public:
    explicit AsyncCallAwaiter(std::shared_ptr<AsyncCallState<T>> state) noexcept
        : state_(std::move(state)) {}

    bool await_ready() const noexcept { return state_->awaitReady(); }

    bool await_suspend(std::coroutine_handle<> handle) noexcept {
        return state_->awaitSuspend(handle);
    }

    T await_resume() { return state_->take(); }

private:
    std::shared_ptr<AsyncCallState<T>> state_;
};

template <>
class AsyncCallAwaiter<void> {
public:
    explicit AsyncCallAwaiter(std::shared_ptr<AsyncCallState<void>> state) noexcept
        : state_(std::move(state)) {}

    bool await_ready() const noexcept { return state_->awaitReady(); }

    bool await_suspend(std::coroutine_handle<> handle) noexcept {
        return state_->awaitSuspend(handle);
    }

    void await_resume() { state_->take(); }

private:
    std::shared_ptr<AsyncCallState<void>> state_;
};

} // namespace jewel::detail
