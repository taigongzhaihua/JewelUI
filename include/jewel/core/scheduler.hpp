#pragma once

/// @file
/// @brief UI 线程背后按通道划分的线程池 `Scheduler`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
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

/// @brief 工作通道，按用途隔离线程池。
enum class Lane {
    Compute,    ///< 布局、光栅化等计算工作。
    IO,         ///< 文件与网络等待。
    Background  ///< 低优先级后台工作。
};

/// @brief 当前线程正在执行的工作的停止令牌。
///
/// 线程没有执行调度器工作时返回空令牌。
/// @return 当前工作的停止令牌；无工作时为空。
JEWEL_API std::stop_token currentStopToken() noexcept;

/// @brief UI 线程背后的线程池。
///
/// 排入某条通道的工作由该通道的工作线程执行；返回的任务必须比其挂起点
/// 存活更久，因此在丢弃句柄前先等待任务完成。
///
/// @par 线程安全
/// 所有公开成员可在任意线程调用。
class JEWEL_API Scheduler {
public:
    /// @brief 进程级调度器单例。
    /// @return 唯一实例。
    static Scheduler& instance();

    /// @brief 在某条通道上执行工作并返回结果任务。
    ///
    /// 已经请求停止的令牌会跳过工作，并以 `OperationCancelled` 完成任务。
    /// @tparam F 接收 `std::stop_token` 的可调用对象类型。
    /// @param[in] lane 执行通道。
    /// @param[in] fn 要执行的工作。
    /// @param[in] token 取消令牌；默认不可取消。
    /// @return 工作完成后的任务；异常通过任务传播。
    template <class F>
    auto run(Lane lane, F&& fn, std::stop_token token = {})
        -> Task<std::invoke_result_t<F, std::stop_token>>;

    /// @brief 提交即忘的工作；异常会被报告而不会传播。
    /// @param[in] lane 执行通道。
    /// @param[in] fn 要执行的工作。
    void post(Lane lane, std::function<void()> fn);

    /// @brief 提交即忘的工作，并为其提供停止令牌。
    ///
    /// 工作运行期间 `currentStopToken()` 返回 `token`；令牌已停止不会跳过
    /// 工作，由工作自身决定是否退出。
    /// @param[in] lane 执行通道。
    /// @param[in] fn 要执行的工作。
    /// @param[in] token 工作运行期间可见的停止令牌。
    void post(Lane lane, std::function<void()> fn, std::stop_token token);

    /// @brief 停止全部工作线程并丢弃排队工作。
    ///
    /// 之后的提交会被忽略。丢弃排队工作不会完成对应的 `Task`，应先等待任务结束。
    /// 从线程池外调用，不要在工作线程中等待自身退出。
    void shutdown();

    /// @brief 某条通道的工作线程数。
    /// @param[in] lane 目标通道。
    /// @return 工作线程数量。
    std::size_t workerCount(Lane lane) const noexcept;

    /// @brief 禁止复制：调度器持有线程池。
    Scheduler(const Scheduler&) = delete;

    /// @brief 禁止复制赋值：调度器持有线程池。
    Scheduler& operator=(const Scheduler&) = delete;

    /// @brief 禁止移动：工作线程持有实例地址。
    Scheduler(Scheduler&&) = delete;

    /// @brief 禁止移动赋值：工作线程持有实例地址。
    Scheduler& operator=(Scheduler&&) = delete;

    /// @brief 停止线程池并销毁调度器。
    ~Scheduler();

private:
    /// @brief 构造进程级调度器。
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
