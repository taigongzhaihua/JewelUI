#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <coroutine>
#include <exception>
#include <mutex>
#include <optional>
#include <type_traits>
#include <utility>

namespace jewel {

template <class T>
class Task;

namespace detail {

/// Shared promise machinery: eager start, single continuation, exception
/// capture.
template <class Promise>
struct TaskPromiseBase {
    std::mutex mutex;
    std::coroutine_handle<> continuation;
    std::exception_ptr exception;

    std::suspend_never initial_suspend() noexcept { return {}; }

    struct FinalSuspend {
        bool await_ready() noexcept { return false; }

        std::coroutine_handle<> await_suspend(std::coroutine_handle<Promise> handle) noexcept {
            Promise& promise = handle.promise();
            const std::lock_guard<std::mutex> lock(promise.mutex);
            return promise.continuation ? promise.continuation : std::noop_coroutine();
        }

        void await_resume() noexcept {}
    };

    FinalSuspend final_suspend() noexcept { return {}; }

    void unhandled_exception() noexcept { exception = std::current_exception(); }

    void setContinuation(std::coroutine_handle<> handle) {
        const std::lock_guard<std::mutex> lock(mutex);
        continuation = handle;
    }
};

template <class T>
struct TaskPromise : TaskPromiseBase<TaskPromise<T>> {
    std::optional<T> value;

    void return_value(T result) { value.emplace(std::move(result)); }

    Task<T> get_return_object();
};

template <>
struct TaskPromise<void> : TaskPromiseBase<TaskPromise<void>> {
    void return_void() noexcept {}

    Task<void> get_return_object();
};

} // namespace detail

/// Coroutine task that starts on the calling thread and reports completion to
/// the awaiting coroutine.
///
/// The task must outlive every suspension point it is parked on; destroying a
/// task that another thread may still resume is a programming error. Fire and
/// forget work belongs on Scheduler::post instead.
template <class T>
class Task {
public:
    using value_type = T;
    using promise_type = detail::TaskPromise<T>;

    Task(const Task&) = delete;
    Task& operator=(const Task&) = delete;

    Task(Task&& other) noexcept : handle_(std::exchange(other.handle_, nullptr)) {}

    Task& operator=(Task&& other) noexcept {
        if (this != &other) {
            destroy();
            handle_ = std::exchange(other.handle_, nullptr);
        }
        return *this;
    }

    ~Task() { destroy(); }

    bool done() const noexcept { return handle_ == nullptr || handle_.done(); }

    bool await_ready() const noexcept { return done(); }

    bool await_suspend(std::coroutine_handle<> awaiting) {
        handle_.promise().setContinuation(awaiting);
        // Returns false when the task finished before the handshake, so the
        // awaiting coroutine resumes immediately.
        return !handle_.done();
    }

    T await_resume() {
        promise_type& promise = handle_.promise();
        if (promise.exception != nullptr) {
            std::rethrow_exception(promise.exception);
        }
        return std::move(*promise.value);
    }

private:
    explicit Task(std::coroutine_handle<promise_type> handle) noexcept : handle_(handle) {}

    void destroy() noexcept {
        if (handle_) {
            handle_.destroy();
            handle_ = nullptr;
        }
    }

    std::coroutine_handle<promise_type> handle_;

    friend struct detail::TaskPromise<T>;
};

template <>
class Task<void> {
public:
    using value_type = void;
    using promise_type = detail::TaskPromise<void>;

    Task(const Task&) = delete;
    Task& operator=(const Task&) = delete;

    Task(Task&& other) noexcept : handle_(std::exchange(other.handle_, nullptr)) {}

    Task& operator=(Task&& other) noexcept {
        if (this != &other) {
            destroy();
            handle_ = std::exchange(other.handle_, nullptr);
        }
        return *this;
    }

    ~Task() { destroy(); }

    bool done() const noexcept { return handle_ == nullptr || handle_.done(); }

    bool await_ready() const noexcept { return done(); }

    bool await_suspend(std::coroutine_handle<> awaiting) {
        handle_.promise().setContinuation(awaiting);
        return !handle_.done();
    }

    void await_resume() {
        if (handle_.promise().exception != nullptr) {
            std::rethrow_exception(handle_.promise().exception);
        }
    }

private:
    explicit Task(std::coroutine_handle<promise_type> handle) noexcept : handle_(handle) {}

    void destroy() noexcept {
        if (handle_) {
            handle_.destroy();
            handle_ = nullptr;
        }
    }

    std::coroutine_handle<promise_type> handle_;

    friend struct detail::TaskPromise<void>;
};

namespace detail {

template <class T>
Task<T> TaskPromise<T>::get_return_object() {
    return Task<T>(std::coroutine_handle<TaskPromise>::from_promise(*this));
}

inline Task<void> TaskPromise<void>::get_return_object() {
    return Task<void>(std::coroutine_handle<TaskPromise>::from_promise(*this));
}

} // namespace detail

} // namespace jewel
