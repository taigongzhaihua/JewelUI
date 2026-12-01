#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <chrono>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <thread>
#include <type_traits>
#include <utility>

#include <jewel/core/detail/async_call.hpp>
#include <jewel/core/export.hpp>
#include <jewel/core/task.hpp>

namespace jewel {

/// Owns the thread affiliation of UI objects and its work queue.
///
/// A dispatcher belongs to the thread that constructs it and registers itself
/// as that thread's current dispatcher. Work queued with post()/invokeAsync()
/// runs only while that thread calls runPending(), which is what the message
/// loop does every frame.
class JEWEL_API Dispatcher {
public:
    Dispatcher() noexcept;
    ~Dispatcher();

    Dispatcher(const Dispatcher&) = delete;
    Dispatcher& operator=(const Dispatcher&) = delete;
    Dispatcher(Dispatcher&&) = delete;
    Dispatcher& operator=(Dispatcher&&) = delete;

    /// Current thread's dispatcher. Throws LogicError when there is none.
    static Dispatcher& current();

    /// Current thread's dispatcher, or nullptr when the thread has none.
    static Dispatcher* tryCurrent() noexcept;

    bool checkAccess() const noexcept;
    void verifyAccess() const;

    std::thread::id threadId() const noexcept;

    /// Queues work for the owning thread; callable from any thread.
    void post(std::function<void()> fn);

    /// Runs work on the owning thread and waits for it to finish. Calls from
    /// the owning thread run inline. A cross-thread wait that exceeds the
    /// timeout is reported as a deadlock and then throws LogicError.
    void invoke(std::function<void()> fn);
    void invoke(std::function<void()> fn, std::chrono::milliseconds timeout);

    /// Queues work for the owning thread and returns a task that completes
    /// with its result.
    template <class F>
    auto invokeAsync(F&& fn) -> Task<std::invoke_result_t<F>>;

    /// Executes queued work on the owning thread; returns how many items ran.
    std::size_t runPending(std::size_t maxCount = (std::numeric_limits<std::size_t>::max)());

    std::size_t pendingCount() const noexcept;

private:
    struct Impl;

    std::shared_ptr<Impl> impl_;
    std::thread::id threadId_;
};

template <class F>
auto Dispatcher::invokeAsync(F&& fn) -> Task<std::invoke_result_t<F>> {
    using Result = std::invoke_result_t<F>;

    if (checkAccess()) {
        if constexpr (std::is_void_v<Result>) {
            std::forward<F>(fn)();
            co_return;
        } else {
            co_return std::forward<F>(fn)();
        }
    }

    auto state = std::make_shared<detail::AsyncCallState<Result>>();
    post([state, fn = std::forward<F>(fn)]() mutable {
        try {
            if constexpr (std::is_void_v<Result>) {
                fn();
            } else {
                state->setValue(fn());
            }
        } catch (...) {
            state->setError(std::current_exception());
        }
        state->complete();
    });

    if constexpr (std::is_void_v<Result>) {
        co_await detail::AsyncCallAwaiter<Result>{state};
        co_return;
    } else {
        co_return co_await detail::AsyncCallAwaiter<Result>{state};
    }
}

} // namespace jewel
