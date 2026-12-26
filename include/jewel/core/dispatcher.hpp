#pragma once

/// @file
/// @brief 线程归属与任务队列 `Dispatcher`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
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

/// @brief 管理 UI 对象的线程归属与工作队列。
///
/// 调度器属于构造它的线程，并把自身注册为该线程的当前调度器。
/// `post()` 与跨线程调用的 `invokeAsync()` 由所属线程的 `runPending()` 执行。
/// 在所属线程调用 `invoke()` 或 `invokeAsync()` 时直接执行，不等待下一帧。
///
/// @par 线程安全
/// `post()`、`invoke()`、`invokeAsync()` 可在任意线程调用；其余成员仅限
/// 所属线程。
/// @par 生命周期
/// 调度器必须比它创建的全部对象存活更久。
class JEWEL_API Dispatcher {
public:
    /// @brief 构造调度器并注册为当前线程的调度器。
    Dispatcher() noexcept;

    /// @brief 销毁调度器。
    ~Dispatcher();

    /// @brief 禁止复制：调度器与线程一一对应。
    Dispatcher(const Dispatcher&) = delete;

    /// @brief 禁止复制赋值：调度器与线程一一对应。
    Dispatcher& operator=(const Dispatcher&) = delete;

    /// @brief 禁止移动：调度器地址是其线程标识的一部分。
    Dispatcher(Dispatcher&&) = delete;

    /// @brief 禁止移动赋值：调度器地址是其线程标识的一部分。
    Dispatcher& operator=(Dispatcher&&) = delete;

    /// @brief 当前线程的调度器。
    /// @return 当前线程注册的调度器。
    /// @throws LogicError 当前线程没有调度器时。
    static Dispatcher& current();

    /// @brief 尝试取得当前线程的调度器。
    /// @return 当前线程的调度器；没有时返回 `nullptr`。
    static Dispatcher* tryCurrent() noexcept;

    /// @brief 判断当前线程是否为所属线程。
    /// @return 是所属线程时为 `true`。
    bool checkAccess() const noexcept;

    /// @brief 校验当前线程是否为所属线程。
    ///
    /// 调试构建在跨线程调用时终止；发布构建为空操作。
    void verifyAccess() const;

    /// @brief 所属线程的标识。
    /// @return 构造调度器的线程 ID。
    std::thread::id threadId() const noexcept;

    /// @brief 把工作排入所属线程的队列。
    ///
    /// 队列由空变为非空且注册了唤醒回调时，会在返回前调用它。
    /// @param[in] fn 要执行的工作；不得为空。
    /// @par 线程安全
    /// 可在任意线程调用。
    void post(std::function<void()> fn);

    /// @brief 设置队列需要处理时唤醒所属线程的回调。
    ///
    /// 宿主（例如平台消息循环）注册一个可从任意线程调用、可重复调用的唤醒函数；
    /// `post()` 与 `runPending()` 只在没有尚未消费的唤醒时调用它一次，直到下一轮
    /// `runPending()` 抽取队列。没有唤醒回调时宿主需要自行轮询 `runPending()`。
    /// @param[in] handler 唤醒回调；空函数表示清除。
    /// @par 线程安全
    /// 可在任意线程调用。
    void setWakeHandler(std::function<void()> handler);

    /// @brief 在所属线程执行工作并等待完成。
    ///
    /// 从所属线程调用时内联执行；跨线程默认最长等待 5 秒。超时不撤销已排队工作。
    /// @param[in] fn 要执行的工作；不得为空。
    /// @throws LogicError 跨线程等待超时且断言处理返回时。工作自身的异常原样传播。
    void invoke(std::function<void()> fn);

    /// @brief 在所属线程执行工作并等待完成。
    /// @param[in] fn 要执行的工作；不得为空。
    /// @param[in] timeout 跨线程等待的最长时间。
    /// @throws LogicError 跨线程等待超时且断言处理返回时。超时不会撤销已排队工作。
    void invoke(std::function<void()> fn, std::chrono::milliseconds timeout);

    /// @brief 在所属线程执行工作并返回其结果任务；同线程调用时立即执行。
    /// @tparam F 可调用对象类型。
    /// @param[in] fn 要执行的工作。
    /// @return 在所属线程执行完成后就绪的任务；工作异常通过任务传播。
    template <class F>
    auto invokeAsync(F&& fn) -> Task<std::invoke_result_t<F>>;

    /// @brief 在所属线程执行已排队的工作。
    /// @param[in] maxCount 本次最多执行的工作数。
    /// @return 实际执行的工作数。
    std::size_t runPending(std::size_t maxCount = (std::numeric_limits<std::size_t>::max)());

    /// @brief 队列中尚未执行的工作数。
    /// @return 待执行工作数。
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
