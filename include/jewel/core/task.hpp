#pragma once

/// @file
/// @brief 协程任务 `Task` 与 promise 支撑。

// MSVC 未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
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

/// @brief 前向声明单次等待的协程任务。
/// @tparam T 协程返回值的类型。
template <class T>
class Task;

/// @brief 协程 promise 与任务创建的内部支撑。
namespace detail {

/// @brief 协程 promise 的公共部分。
///
/// 提供立即启动、单继续者登记与异常捕获；派生类只补充返回值的存放方式。
/// 继续者在互斥量保护下交接，因此完成与等待可以发生在不同线程。
/// @tparam Promise 派生 promise 的类型，用于在结束挂起点取回自身。
template <class Promise>
struct TaskPromiseBase {
    /// @brief 保护继续者登记与交接的互斥量。
    std::mutex mutex;

    /// @brief 任务结束时需要恢复的协程；为空表示没有等待方。
    std::coroutine_handle<> continuation;

    /// @brief 协程体捕获的异常；为空表示正常结束。
    std::exception_ptr exception;

    /// @brief 创建后立即开始执行，不在初始挂起点挂起。
    /// @return 不挂起的等待器，协程体在创建线程上立即运行。
    std::suspend_never initial_suspend() noexcept { return {}; }

    /// @brief 结束挂起点：把控制权交还等待方或结束执行链。
    struct FinalSuspend {
        /// @brief 结束挂起点总是挂起，由 `await_suspend` 决定恢复目标。
        /// @return 恒为 `false`。
        bool await_ready() noexcept { return false; }

        /// @brief 取回已登记的继续者。
        ///
        /// 没有等待方时返回 `std::noop_coroutine()`，执行链在此终止。
        /// @param[in] handle 正在结束的协程句柄。
        /// @return 需要恢复的协程；没有等待方时为空协程。
        std::coroutine_handle<> await_suspend(std::coroutine_handle<Promise> handle) noexcept {
            Promise& promise = handle.promise();
            const std::lock_guard<std::mutex> lock(promise.mutex);
            return promise.continuation ? promise.continuation : std::noop_coroutine();
        }

        /// @brief 结束挂起点恢复后不做任何事。
        void await_resume() noexcept {}
    };

    /// @brief 取结束挂点，协程帧此后只能由任务析构释放。
    /// @return 结束挂起点的等待器。
    FinalSuspend final_suspend() noexcept { return {}; }

    /// @brief 捕获协程体抛出的异常，延后到 `await_resume()` 重新抛出。
    void unhandled_exception() noexcept { exception = std::current_exception(); }

    /// @brief 登记任务完成时要恢复的协程。
    /// @param[in] handle 等待方协程的句柄。
    void setContinuation(std::coroutine_handle<> handle) {
        const std::lock_guard<std::mutex> lock(mutex);
        continuation = handle;
    }
};

/// @brief 有返回值协程的 promise。
/// @tparam T 协程 `co_return` 的值类型。
template <class T>
struct TaskPromise : TaskPromiseBase<TaskPromise<T>> {
    /// @brief 协程结果；协程结束前为空。
    std::optional<T> value;

    /// @brief 保存 `co_return` 的值。
    /// @param[in] result 协程返回值，被移入内部存储。
    void return_value(T result) { value.emplace(std::move(result)); }

    /// @brief 由编译器调用，把当前协程帧包装成任务。
    /// @return 接管当前协程帧的任务对象。
    Task<T> get_return_object();
};

/// @brief 无返回值协程的 promise 特化。
template <>
struct TaskPromise<void> : TaskPromiseBase<TaskPromise<void>> {
    /// @brief 接受 `co_return;`，不保存任何值。
    void return_void() noexcept {}

    /// @brief 由编译器调用，把当前协程帧包装成任务。
    /// @return 接管当前协程帧的任务对象。
    Task<void> get_return_object();
};

} // namespace detail

/// @brief 单次等待的协程任务。
///
/// 协程体在调用线程上立即开始执行（初始挂起点不挂起），结束时唤醒正在等待
/// 它的协程；等待前任务已经结束时不会挂起，而是直接取结果。任务只应被等待
/// 一次，`await_resume()` 会移动取出结果。
///
/// @tparam T 协程 `co_return` 的值类型。
///
/// @par 线程安全
/// 等待与恢复可以跨线程发生；任务被挂起期间，任何线程都不得销毁它。
/// @par 生命周期
/// 任务必须比它停留的每个挂起点存活更久。即发即弃的工作应交给
/// `Scheduler::post`，而不是直接丢弃任务。
template <class T>
class Task {
public:
    /// @brief 协程返回值的类型。
    using value_type = T;

    /// @brief 协程 promise 的类型，由编译器按协程约定使用。
    using promise_type = detail::TaskPromise<T>;

    /// @brief 禁止复制：协程帧只能有一个所有者。
    Task(const Task&) = delete;

    /// @brief 禁止复制赋值：协程帧只能有一个所有者。
    Task& operator=(const Task&) = delete;

    /// @brief 接管另一个任务的协程帧。
    ///
    /// 源任务在移动后为空，`done()` 返回 `true`。
    /// @param[in,out] other 被移动的任务。
    Task(Task&& other) noexcept : handle_(std::exchange(other.handle_, nullptr)) {}

    /// @brief 销毁当前协程帧并接管另一个任务的协程帧。
    /// @param[in,out] other 被移动的任务。
    /// @return 本任务的引用。
    Task& operator=(Task&& other) noexcept {
        if (this != &other) {
            destroy();
            handle_ = std::exchange(other.handle_, nullptr);
        }
        return *this;
    }

    /// @brief 销毁协程帧；必须先确保没有等待恢复的操作，析构不负责取消工作。
    ~Task() { destroy(); }

    /// @brief 任务是否已经结束。
    /// @return 已结束或处于移出状态时为 `true`；不得等待移出的任务。
    bool done() const noexcept { return handle_ == nullptr || handle_.done(); }

    /// @brief 等待前判断任务是否已经结束。
    /// @return 已结束时为 `true`，此时等待方不会被挂起。
    bool await_ready() const noexcept { return done(); }

    /// @brief 登记等待方，并在任务未结束时挂起它。
    ///
    /// 任务在登记前刚好结束时返回 `false`，让等待方立即恢复，避免错过完成
    /// 通知后永久挂起。
    /// @param[in] awaiting 等待该任务的协程句柄。
    /// @return 需要挂起等待方时为 `true`。
    bool await_suspend(std::coroutine_handle<> awaiting) {
        handle_.promise().setContinuation(awaiting);
        // 握手前任务已结束时返回 false，让等待方立即恢复。
        return !handle_.done();
    }

    /// @brief 取出结果；协程以异常结束时重新抛出该异常。
    ///
    /// 协程体抛出的异常由 promise 捕获，在这里重新抛出，等待方可以照常使用
    /// `try`/`catch`；重抛保持原始异常类型，不做包装。
    /// @return 协程通过 `co_return` 产生的值。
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

/// @brief 无返回值的单次等待协程任务。
///
/// 与 `Task<T>` 语义一致，只是协程以 `co_return;` 结束；协程体抛出的异常
/// 在 `await_resume()` 时重新抛出。
///
/// @par 线程安全
/// 等待与恢复可以跨线程发生；任务被挂起期间，任何线程都不得销毁它。
/// @par 生命周期
/// 任务必须比它停留的每个挂起点存活更久。即发即弃的工作应交给
/// `Scheduler::post`，而不是直接丢弃任务。
template <>
class Task<void> {
public:
    /// @brief 协程无返回值。
    using value_type = void;

    /// @brief 协程 promise 的类型，由编译器按协程约定使用。
    using promise_type = detail::TaskPromise<void>;

    /// @brief 禁止复制：协程帧只能有一个所有者。
    Task(const Task&) = delete;

    /// @brief 禁止复制赋值：协程帧只能有一个所有者。
    Task& operator=(const Task&) = delete;

    /// @brief 接管另一个任务的协程帧。
    ///
    /// 源任务在移动后为空，`done()` 返回 `true`。
    /// @param[in,out] other 被移动的任务。
    Task(Task&& other) noexcept : handle_(std::exchange(other.handle_, nullptr)) {}

    /// @brief 销毁当前协程帧并接管另一个任务的协程帧。
    /// @param[in,out] other 被移动的任务。
    /// @return 本任务的引用。
    Task& operator=(Task&& other) noexcept {
        if (this != &other) {
            destroy();
            handle_ = std::exchange(other.handle_, nullptr);
        }
        return *this;
    }

    /// @brief 销毁协程帧；必须先确保没有等待恢复的操作，析构不负责取消工作。
    ~Task() { destroy(); }

    /// @brief 任务是否已经结束。
    /// @return 已结束或处于移出状态时为 `true`；不得等待移出的任务。
    bool done() const noexcept { return handle_ == nullptr || handle_.done(); }

    /// @brief 等待前判断任务是否已经结束。
    /// @return 已结束时为 `true`，此时等待方不会被挂起。
    bool await_ready() const noexcept { return done(); }

    /// @brief 登记等待方，并在任务未结束时挂起它。
    ///
    /// 任务在登记前刚好结束时返回 `false`，让等待方立即恢复，避免错过完成
    /// 通知后永久挂起。
    /// @param[in] awaiting 等待该任务的协程句柄。
    /// @return 需要挂起等待方时为 `true`。
    bool await_suspend(std::coroutine_handle<> awaiting) {
        handle_.promise().setContinuation(awaiting);
        return !handle_.done();
    }

    /// @brief 协程以异常结束时重新抛出该异常。
    ///
    /// 重抛保持原始异常类型，因此等待方可以用与协程体相同的 `catch` 子句处理。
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

/// @brief `TaskPromise<T>` 创建任务的类外定义。
/// @tparam T 协程结果类型。
/// @return 接管当前协程帧的任务对象。
template <class T>
Task<T> TaskPromise<T>::get_return_object() {
    return Task<T>(std::coroutine_handle<TaskPromise>::from_promise(*this));
}

/// @brief `TaskPromise<void>` 创建任务的类外定义。
/// @return 接管当前协程帧的任务对象。
inline Task<void> TaskPromise<void>::get_return_object() {
    return Task<void>(std::coroutine_handle<TaskPromise>::from_promise(*this));
}

} // namespace detail

} // namespace jewel
