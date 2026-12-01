#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstddef>
#include <functional>
#include <memory>
#include <stop_token>
#include <type_traits>
#include <utility>

#include <jewel/core/detail/async_call.hpp>
#include <jewel/core/export.hpp>
#include <jewel/core/result.hpp>
#include <jewel/core/task.hpp>

namespace jewel {

enum class Lane { Compute, IO, Background };

/// Stop token of the job running on this thread, or an empty token when the
/// thread is not running scheduler work.
JEWEL_API std::stop_token currentStopToken() noexcept;

/// Worker pools behind the UI thread.
///
/// Jobs queued on a lane run on that lane's workers; the returned tasks must
/// outlive their suspension points, so await them before dropping the handle.
class JEWEL_API Scheduler {
public:
    static Scheduler& instance();

    /// Runs fn on a lane worker and returns a task with its result. A token
    /// that is already stopped skips the work and completes with
    /// OperationCancelled.
    template <class F>
    auto run(Lane lane, F&& fn, std::stop_token token = {})
        -> Task<std::invoke_result_t<F, std::stop_token>>;

    /// Fire-and-forget variant; exceptions are reported, not propagated.
    void post(Lane lane, std::function<void()> fn);

    /// Fire-and-forget job whose currentStopToken() reports `token` while it
    /// runs. A stopped token does not skip the job; the job decides.
    void post(Lane lane, std::function<void()> fn, std::stop_token token);

    /// Stops every worker and discards queued work; later submissions are
    /// ignored.
    void shutdown();

    std::size_t workerCount(Lane lane) const noexcept;

    Scheduler(const Scheduler&) = delete;
    Scheduler& operator=(const Scheduler&) = delete;
    Scheduler(Scheduler&&) = delete;
    Scheduler& operator=(Scheduler&&) = delete;
    ~Scheduler();

private:
    Scheduler();

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

template <class F>
auto Scheduler::run(Lane lane, F&& fn, std::stop_token token)
    -> Task<std::invoke_result_t<F, std::stop_token>> {
    using Result = std::invoke_result_t<F, std::stop_token>;

    auto state = std::make_shared<detail::AsyncCallState<Result>>();
    post(
        lane,
        [state, fn = std::forward<F>(fn), token]() mutable {
            if (token.stop_requested()) {
                state->setError(std::make_exception_ptr(OperationCancelled{}));
                state->complete();
                return;
            }
            try {
                if constexpr (std::is_void_v<Result>) {
                    fn(token);
                } else {
                    state->setValue(fn(token));
                }
            } catch (...) {
                state->setError(std::current_exception());
            }
            state->complete();
        },
        token);

    if constexpr (std::is_void_v<Result>) {
        co_await detail::AsyncCallAwaiter<Result>{state};
        co_return;
    } else {
        co_return co_await detail::AsyncCallAwaiter<Result>{state};
    }
}

} // namespace jewel
