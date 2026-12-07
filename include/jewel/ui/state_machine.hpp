#pragma once

/// @file
/// @brief 控件内状态机 `StateMachine`（设计 05 §10）。
///
/// 把“状态 × 信号 → 新状态”声明成一张转移表：`send()` 送入信号，状态机按到达顺序逐条
/// 处理；命中转移时先执行旧状态的退出动作、写入新状态，再执行新状态的进入动作，最后通知
/// `onTransition` 观察者。一条信号处理期间产生的信号不会插队，而是排到队尾，因此同一次
/// `send()` 引发的级联顺序是确定的。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/animation/animation_handle.hpp>
#include <jewel/animation/group.hpp>
#include <jewel/animation/options.hpp>
#include <jewel/animation/scheduler.hpp>
#include <jewel/core/dispatcher.hpp>
#include <jewel/core/export.hpp>
#include <jewel/core/log.hpp>
#include <jewel/core/property.hpp>
#include <jewel/core/subscription.hpp>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace jewel {

/// @brief 未处理信号的处理策略。
enum class UnhandledPolicy : std::uint8_t {
    Ignore, ///< 静默忽略：只累加计数。
    Log,    ///< 记录一条 `Warning` 日志并累加计数（默认）。
    Assert, ///< 记录日志后触发断言；发布构建退化为只记录日志。
};

/// @brief 未处理信号策略的可读名称。
/// @param[in] policy 策略。
/// @return 策略名称，例如 `"Log"`；未知值返回 `"Unknown"`。
JEWEL_API std::string_view toString(UnhandledPolicy policy) noexcept;

/// @brief 一次状态转移的描述，传给 `onTransition` 观察者。
/// @tparam TState 状态类型。
/// @tparam TSignal 信号类型。
template <class TState, class TSignal>
struct Transition {
    TState from;    ///< 转移前的状态。
    TState to;      ///< 转移后的状态。
    TSignal signal; ///< 触发转移的信号。
};

/// @brief 一个状态连同它的进入/退出动作（设计 05 §10.1）。
///
/// 退出动作在写入新状态之前执行，此时 `currentState()` 仍是旧状态；进入动作在新状态
/// 写入之后执行，此时 `currentState()` 已经是新状态。同一状态可以重复声明，动作按
/// 声明顺序追加，不会覆盖。
///
/// @tparam TState 状态类型。
template <class TState>
class State {
public:
    /// @brief 以状态值建立声明。
    /// @param[in] value 状态值。
    explicit State(TState value) : value_(std::move(value)) {}

    /// @brief 追加一个进入动作。
    /// @param[in] action 进入该状态后执行的动作；为空时忽略。
    /// @return 声明自身，便于链式调用。
    State& onEnter(std::function<void()> action) {
        if (action) {
            enter_.push_back(std::move(action));
        }
        return *this;
    }

    /// @brief 追加一个退出动作。
    /// @param[in] action 离开该状态前执行的动作；为空时忽略。
    /// @return 声明自身，便于链式调用。
    State& onExit(std::function<void()> action) {
        if (action) {
            exit_.push_back(std::move(action));
        }
        return *this;
    }

    /// @brief 状态值。
    /// @return 声明携带的状态值。
    TState value() const noexcept { return value_; }

    /// @brief 进入动作列表。
    /// @return 按声明顺序排列的进入动作。
    const std::vector<std::function<void()>>& enterActions() const noexcept { return enter_; }

    /// @brief 退出动作列表。
    /// @return 按声明顺序排列的退出动作。
    const std::vector<std::function<void()>>& exitActions() const noexcept { return exit_; }

private:
    TState value_;
    std::vector<std::function<void()>> enter_;
    std::vector<std::function<void()>> exit_;
};

/// @brief 状态机内部实现。
namespace detail {

/// @brief 状态机的非模板内核：信号队列、线程归属、动画与销毁。
///
/// 模板部分只负责转移表与回调，与线程和生命周期相关的工作都在这里，所以能放进
/// `.cpp`，不必每个状态/信号组合都编译一份。
///
/// @warning 内部接口，不属于公开 ABI；应用代码请使用 `StateMachine`。
/// @par 线程安全
/// `enqueue()`、`close()`、`pendingCount()` 可在任意线程调用；抽取队列的
/// `drain()` 只在归属线程执行，队列本身由互斥量串行化。
class JEWEL_API StateMachineCore : public std::enable_shared_from_this<StateMachineCore> {
public:
    /// @brief 建立内核。
    /// @param[in] dispatcher 归属调度器；为空时在当前线程同步处理。
    /// @param[in] label 诊断名称，写进未处理信号的日志。
    StateMachineCore(Dispatcher* dispatcher, std::string label);

    /// @brief 销毁内核；不会执行销毁钩子，需要清理时先调用 `close()`。
    ~StateMachineCore();

    /// @brief 禁止复制：内核持有队列与动画登记表。
    StateMachineCore(const StateMachineCore&) = delete;

    /// @brief 禁止复制赋值。
    StateMachineCore& operator=(const StateMachineCore&) = delete;

    /// @brief 禁止移动：内核被 `shared_ptr` 持有。
    StateMachineCore(StateMachineCore&&) = delete;

    /// @brief 禁止移动赋值。
    StateMachineCore& operator=(StateMachineCore&&) = delete;

    /// @brief 入队一个待执行的动作。
    ///
    /// 没有正在进行的抽取时立即开始抽取（有调度器且不在归属线程时改为投递给调度器）；
    /// 已有抽取在跑时只入队，由那次抽取按到达顺序继续处理。
    /// @param[in] job 要执行的动作；为空时忽略。
    /// @return 已入队时为 `true`；内核已关闭时返回 `false`。
    bool enqueue(std::function<void()> job);

    /// @brief 关闭内核：丢弃待处理动作、取消动画、执行销毁钩子。
    ///
    /// 重复调用只有第一次生效；钩子按注册的逆序执行。
    /// @par 线程安全
    /// 可在任意线程调用。
    void close();

    /// @brief 是否已关闭。
    /// @return 已关闭时为 `true`。
    bool isClosed() const noexcept;

    /// @brief 诊断名称。
    /// @return 构造时传入的名称。
    const std::string& label() const noexcept { return label_; }

    /// @brief 待处理的动作数。
    /// @return 尚未抽取的动作数。
    std::size_t pendingCount() const noexcept;

    /// @brief 关联动画调度器。
    /// @param[in] scheduler 调度器；为空表示解除关联。
    void attachScheduler(anim::AnimationScheduler* scheduler) noexcept;

    /// @brief 当前关联的动画调度器。
    /// @return 关联的调度器；没有时为 `nullptr`。
    anim::AnimationScheduler* scheduler() const noexcept;

    /// @brief 在关联的调度器上启动动画并登记，供 `close()` 取消。
    /// @param[in] animation 动画。
    /// @param[in] options 播放选项。
    /// @return 播放句柄；没有关联调度器或内核已关闭时返回空句柄。
    anim::AnimationHandle play(anim::Animation animation, anim::AnimationOptions options);

    /// @brief 取消登记的全部动画，保留当前取值。
    void stopAnimations();

    /// @brief 仍在跟踪的动画数。
    /// @return 尚未结束的动画数。
    std::size_t animationCount() const noexcept;

    /// @brief 登记销毁钩子。
    /// @param[in] hook 关闭时执行的动作；内核已关闭时立即执行。
    void onClose(std::function<void()> hook);

private:
    void schedule();
    void drain();

    mutable std::mutex mutex_;
    std::deque<std::function<void()>> queue_;
    std::vector<anim::AnimationHandle> animations_;
    std::vector<std::function<void()>> closeHooks_;
    std::string label_;
    Dispatcher* dispatcher_ = nullptr;
    anim::AnimationScheduler* scheduler_ = nullptr;
    bool scheduled_ = false;
    bool closed_ = false;
};

/// @brief 一条转移：`(from, signal) → to`，可带守卫。
/// @tparam TState 状态类型。
/// @tparam TSignal 信号类型。
template <class TState, class TSignal>
struct StateTransition {
    TState from;                            ///< 来源状态。
    TSignal signal;                         ///< 触发信号。
    TState to;                              ///< 目标状态；与来源相同时是自转移。
    std::function<bool(const TSignal&)> guard; ///< 守卫；为空表示无条件。
};

/// @brief 一个状态的进入/退出动作。
/// @tparam TState 状态类型。
template <class TState>
struct StateActionSet {
    TState value;                          ///< 状态值。
    std::vector<std::function<void()>> enter; ///< 进入动作，按声明顺序执行。
    std::vector<std::function<void()>> exit;  ///< 退出动作，按声明顺序执行。
};

/// @brief 一组状态的转移表与动作表
///
/// 单个状态机与并行状态机的每个区域共用这张表：结构只描述"状态 × 信号 → 状态"，
/// 不持有当前状态，也不关心线程与生命周期。
///
/// @tparam TState 状态类型。
/// @tparam TSignal 信号类型。
template <class TState, class TSignal>
class StateTable {
public:
    /// @brief 一条转移。
    using entry_type = StateTransition<TState, TSignal>;

    /// @brief 一个状态的动作集合。
    using actions_type = StateActionSet<TState>;

    /// @brief 守卫。
    using guard_type = std::function<bool(const TSignal&)>;

    /// @brief 进入/退出动作。
    using action_type = std::function<void()>;

    /// @brief 找到从 `from` 出发、接受 `signal` 的第一条可用转移
    ///
    /// 守卫在处理时求值；守卫抛出的异常走未处理异常钩子，并视作拒绝。
    /// @param[in] from 来源状态。
    /// @param[in] signal 信号。
    /// @return 命中的转移；没有可用转移时为空指针。
    const entry_type* find(const TState& from, const TSignal& signal) const {
        for (const entry_type& entry : transitions_) {
            if (!(entry.from == from) || !(entry.signal == signal)) {
                continue;
            }
            if (entry.guard) {
                bool allowed = false;
                try {
                    allowed = entry.guard(signal);
                } catch (...) {
                    reportUnhandledException(std::current_exception());
                    continue;
                }
                if (!allowed) {
                    continue;
                }
            }
            return &entry;
        }
        return nullptr;
    }

    /// @brief 状态的动作集合。
    /// @param[in] value 状态值。
    /// @return 动作集合；该状态没有动作时为空指针。
    const actions_type* actionsOf(const TState& value) const {
        for (const actions_type& actions : states_) {
            if (actions.value == value) {
                return &actions;
            }
        }
        return nullptr;
    }

    /// @brief 追加一条转移。
    /// @param[in] from 来源状态。
    /// @param[in] signal 触发信号。
    /// @param[in] to 目标状态。
    /// @param[in] guard 守卫；为空表示无条件。
    void add(TState from, TSignal signal, TState to, guard_type guard = {}) {
        transitions_.push_back(
            entry_type{std::move(from), std::move(signal), std::move(to), std::move(guard)});
    }

    /// @brief 取某个状态的动作集合，没有时新建。
    /// @param[in] value 状态值。
    /// @return 可写的动作集合。
    actions_type& actionsFor(const TState& value) {
        for (actions_type& actions : states_) {
            if (actions.value == value) {
                return actions;
            }
        }
        states_.push_back(actions_type{value, {}, {}});
        return states_.back();
    }

    /// @brief 依次执行一组动作，异常走未处理异常钩子。
    /// @param[in] actions 要执行的动作。
    static void run(const std::vector<action_type>& actions) {
        for (const action_type& action : actions) {
            try {
                action();
            } catch (...) {
                reportUnhandledException(std::current_exception());
            }
        }
    }

    /// @brief 转移条数（诊断用）。
    /// @return 已声明的转移数。
    std::size_t transitionCount() const noexcept { return transitions_.size(); }

private:
    std::vector<entry_type> transitions_;
    std::vector<actions_type> states_;
};

} // namespace detail

/// @brief 状态机：状态、信号与转移表（设计 05 §10.1）。
///
/// 用 `Builder` 声明转移、守卫与进入/退出动作，`build()` 之后转移表不再变化；运行时
/// 只需 `send()` 送信号，当前状态通过 `stateProperty()` 暴露成可观察值，可以直接绑定到
/// 界面上。
///
/// @tparam TState 状态类型；必须是枚举。
/// @tparam TSignal 信号类型；必须是枚举。
/// @par 线程安全
/// `send()` 可在任意线程调用：绑定了 `Dispatcher` 时由该调度器的线程处理，否则在调用
/// 线程就地处理（多个线程的 `send()` 由内部队列串行化）。`currentState()`、
/// `stateProperty()`、`pendingCount()` 与 `isDisposed()` 可在任意线程调用；其余方法
/// 仅限归属线程。
/// @par 生命周期
/// 必须在归属线程销毁；析构等价于 `dispose()`，会丢弃待处理信号、取消本机启动的动画
/// 并执行销毁钩子。
template <class TState, class TSignal>
class StateMachine {
public:
    /// @brief 状态类型。
    using state_type = TState;

    /// @brief 信号类型。
    using signal_type = TSignal;

    /// @brief 转移描述类型。
    using transition_type = Transition<TState, TSignal>;

    /// @brief 守卫：返回 `true` 时允许这条转移。
    using guard_type = std::function<bool(const TSignal&)>;

    /// @brief 进入/退出动作。
    using action_type = std::function<void()>;

    /// @brief 转移观察者。
    using observer_type = std::function<void(const transition_type&)>;

    static_assert(std::is_enum_v<TState>, "StateMachine requires an enum state type");
    static_assert(std::is_enum_v<TSignal>, "StateMachine requires an enum signal type");

    /// @brief 转移表构建器。
    class Builder;

    /// @brief 开始声明转移表。
    /// @param[in] initial 初始状态；不会被写入进入动作。
    /// @return 构建器，用链式调用声明完成后 `build()` 得到状态机。
    static Builder builder(TState initial);

    /// @brief 构造未配置的空状态机。
    ///
    /// 所有操作都是空操作：`currentState()` 返回默认值，`send()` 返回 `false`。只用于
    /// 成员默认初始化与移动后的占位。
    StateMachine() noexcept = default;

    /// @brief 禁止复制：状态机持有队列、动画登记与订阅。
    StateMachine(const StateMachine&) = delete;

    /// @brief 禁止复制赋值。
    StateMachine& operator=(const StateMachine&) = delete;

    /// @brief 移动构造：源状态机变为空状态机。
    /// @param[in] other 被移动的状态机。
    StateMachine(StateMachine&& other) noexcept : impl_(std::move(other.impl_)) {}

    /// @brief 移动赋值：先销毁自身配置，再接管源状态机。
    /// @param[in] other 被移动的状态机。
    /// @return 自身引用。
    StateMachine& operator=(StateMachine&& other) noexcept {
        if (this != &other) {
            if (impl_) {
                impl_->core->close();
            }
            impl_ = std::move(other.impl_);
        }
        return *this;
    }

    /// @brief 销毁状态机；等价于 `dispose()`。
    ~StateMachine() {
        if (impl_) {
            impl_->core->close();
        }
    }

    /// @brief 当前状态。
    /// @return 当前状态；空状态机返回默认值。
    state_type currentState() const { return impl_ ? impl_->state.get() : TState{}; }

    /// @brief 当前状态的可观察属性，可直接绑定到界面。
    /// @return 状态属性；空状态机返回一个永不变化的占位属性。
    Property<state_type>& stateProperty() { return stateStorage(); }

    /// @brief 当前状态的可观察属性（只读访问）。
    /// @return 状态属性；空状态机返回一个永不变化的占位属性。
    const Property<state_type>& stateProperty() const { return stateStorage(); }

    /// @brief 订阅状态变更。
    /// @param[in] handler 收到新状态的函数。
    /// @return 订阅句柄，销毁即取消订阅。
    [[nodiscard]] Subscription subscribe(std::function<void(const state_type&)> handler) const {
        return stateStorage().subscribe(std::move(handler));
    }

    /// @brief 送入一条信号。
    ///
    /// 信号入队后按到达顺序处理；守卫在处理时求值，因此排队期间状态发生过变化时，
    /// 后面的信号看到的是最新状态。绑定了 `Dispatcher` 时，其他线程送入的信号交给该
    /// 调度器线程处理。
    /// @param[in] signal 信号。
    /// @return 已入队时为 `true`；状态机已销毁时返回 `false`。
    bool send(signal_type signal) {
        if (!impl_) {
            return false;
        }
        const std::weak_ptr<Impl> weak = impl_;
        return impl_->core->enqueue([weak, signal] {
            if (const std::shared_ptr<Impl> target = weak.lock()) {
                target->apply(signal);
            }
        });
    }

    /// @brief 判断某条信号能否被接受。
    ///
    /// 与 `send()` 一样在查询时求值守卫，但不排队、不改变状态。
    /// @param[in] signal 信号。
    /// @return 存在从当前状态出发、守卫可通过的转移时为 `true`。
    bool canSend(signal_type signal) const {
        return impl_ ? impl_->find(impl_->state.get(), signal) != nullptr : false;
    }

    /// @brief 尚未处理的信号数。
    /// @return 队列中的信号数。
    std::size_t pendingCount() const noexcept {
        return impl_ ? impl_->core->pendingCount() : 0;
    }

    /// @brief 未处理信号的处理策略。
    /// @return 构建时指定的策略。
    UnhandledPolicy unhandledPolicy() const noexcept {
        return impl_ ? impl_->policy : UnhandledPolicy::Log;
    }

    /// @brief 至今未被处理的信号数。
    /// @return 未命中任何转移的信号累计数。
    std::size_t unhandledCount() const noexcept {
        return impl_ ? impl_->unhandled.load(std::memory_order_relaxed) : 0;
    }

    /// @brief 是否已销毁。
    /// @return 已销毁时为 `true`。
    bool isDisposed() const noexcept { return impl_ ? impl_->core->isClosed() : true; }

    /// @brief 销毁状态机：丢弃待处理信号、取消动画、执行销毁钩子。
    ///
    /// 只标记状态机本身，不会回滚已经写入的状态与属性取值；重复调用只有第一次生效。
    void dispose() {
        if (impl_) {
            impl_->core->close();
        }
    }

    /// @brief 登记销毁钩子。
    ///
    /// 用于让持有方在状态机销毁时释放绑定、计时器等伴生资源；钩子按注册的逆序执行。
    /// @param[in] hook 销毁时执行的动作；状态机已销毁时立即执行。
    void onDispose(std::function<void()> hook) {
        if (impl_) {
            impl_->core->onClose(std::move(hook));
        }
    }

    /// @brief 关联动画调度器，之后用 `play()` 启动的动画都归本状态机管理。
    /// @param[in] scheduler 调度器；必须比状态机活得久。
    void attachScheduler(anim::AnimationScheduler& scheduler) noexcept {
        if (impl_) {
            impl_->core->attachScheduler(&scheduler);
        }
    }

    /// @brief 当前关联的动画调度器。
    /// @return 关联的调度器；没有时为 `nullptr`。
    anim::AnimationScheduler* scheduler() const noexcept {
        return impl_ ? impl_->core->scheduler() : nullptr;
    }

    /// @brief 在关联的调度器上启动动画并登记，销毁时自动取消。
    /// @param[in] animation 动画。
    /// @param[in] options 播放选项。
    /// @return 播放句柄；没有关联调度器或状态机已销毁时返回空句柄。
    anim::AnimationHandle play(anim::Animation animation, anim::AnimationOptions options = {}) {
        if (!impl_) {
            return {};
        }
        return impl_->core->play(std::move(animation), std::move(options));
    }

    /// @brief 取消本状态机启动的全部动画，保留当前取值。
    void stopAnimations() {
        if (impl_) {
            impl_->core->stopAnimations();
        }
    }

    /// @brief 本状态机仍在跟踪的动画数。
    /// @return 尚未结束的动画数。
    std::size_t animationCount() const noexcept {
        return impl_ ? impl_->core->animationCount() : 0;
    }

private:
    /// @brief 状态机的可变配置与运行时状态。
    struct Impl {
        Impl(Dispatcher* dispatcher, std::string label, TState initial, UnhandledPolicy policyValue)
            : core(std::make_shared<detail::StateMachineCore>(dispatcher, std::move(label))),
              state(std::move(initial)),
              policy(policyValue) {}

        /// @brief 找到从 `from` 出发、接受 `signal` 的第一条可用转移。
        const detail::StateTransition<TState, TSignal>* find(const TState& from,
                                                             const TSignal& signal) const {
            return table.find(from, signal);
        }

        /// @brief 记录一条未处理信号。
        void report(const TState& from, const TSignal& signal) {
            unhandled.fetch_add(1, std::memory_order_relaxed);
            if (policy == UnhandledPolicy::Ignore) {
                return;
            }
            std::string message =
                core->label().empty() ? std::string("StateMachine") : core->label();
            message += ": 没有从状态 ";
            message += std::to_string(static_cast<long long>(from));
            message += " 出发、接受信号 ";
            message += std::to_string(static_cast<long long>(signal));
            message += " 的转移，信号被忽略";
            log(LogLevel::Warning, message);
            if (policy == UnhandledPolicy::Assert) {
                JEWEL_ASSERT(false && "state machine received an unhandled signal");
            }
        }

        /// @brief 应用一条信号。
        void apply(TSignal signal) {
            const TState from = state.get();
            const auto* entry = table.find(from, signal);
            if (entry == nullptr) {
                report(from, signal);
                return;
            }
            const TState to = entry->to;
            if (const auto* leaving = table.actionsOf(from)) {
                detail::StateTable<TState, TSignal>::run(leaving->exit);
            }
            state.set(to);
            if (const auto* entering = table.actionsOf(to)) {
                detail::StateTable<TState, TSignal>::run(entering->enter);
            }
            const transition_type info{from, to, signal};
            for (const observer_type& observer : observers) {
                try {
                    observer(info);
                } catch (...) {
                    detail::reportUnhandledException(std::current_exception());
                }
            }
        }

        std::shared_ptr<detail::StateMachineCore> core;
        Property<TState> state;
        detail::StateTable<TState, TSignal> table;
        std::vector<observer_type> observers;
        UnhandledPolicy policy = UnhandledPolicy::Log;
        std::atomic<std::size_t> unhandled{0};
    };

    /// @brief 状态属性的存储；空状态机退化为静态占位。
    Property<state_type>& stateStorage() const {
        if (impl_) {
            return impl_->state;
        }
        static Property<state_type> fallback{TState{}};
        return fallback;
    }

    std::shared_ptr<Impl> impl_;
};

/// @brief 状态机转移表的构建器（设计 05 §10.1）。
///
/// 逐个声明转移、守卫与动作，`build()` 之后把表交给状态机；构建器本身随即失效，
/// 状态机不再引用它。
///
/// @tparam TState 状态类型。
/// @tparam TSignal 信号类型。
template <class TState, class TSignal>
class StateMachine<TState, TSignal>::Builder {
public:
    /// @brief 状态类型。
    using state_type = TState;

    /// @brief 信号类型。
    using signal_type = TSignal;

    /// @brief 守卫：返回 `true` 时允许这条转移。
    using guard_type = std::function<bool(const TSignal&)>;

    /// @brief 进入/退出动作。
    using action_type = std::function<void()>;

    /// @brief 转移观察者。
    using observer_type = std::function<void(const Transition<TState, TSignal>&)>;

    /// @brief 从初始状态开始声明。
    /// @param[in] initial 初始状态；不会被写入进入动作。
    explicit Builder(TState initial) : initial_(std::move(initial)) {}

    /// @brief 声明一条无条件转移。
    /// @param[in] from 来源状态。
    /// @param[in] signal 触发信号。
    /// @param[in] to 目标状态；与来源相同时算一次自转移，退出/进入动作都会重跑。
    /// @return 构建器自身，便于链式调用。
    Builder& on(TState from, TSignal signal, TState to) {
        return add(std::move(from), std::move(signal), std::move(to), guard_type{});
    }

    /// @brief 声明一条带守卫的转移。
    ///
    /// 同一（来源，信号）可以声明多条，处理时按声明顺序取第一条守卫通过的；守卫不通过
    /// 时继续找后面的条目，全都不可用才按未处理信号处理。
    /// @param[in] from 来源状态。
    /// @param[in] signal 触发信号。
    /// @param[in] to 目标状态。
    /// @param[in] guard 守卫，在处理该信号时求值。
    /// @return 构建器自身，便于链式调用。
    Builder& on(TState from, TSignal signal, TState to, guard_type guard) {
        return add(std::move(from), std::move(signal), std::move(to), std::move(guard));
    }

    /// @brief 为一个状态追加进入动作。
    /// @param[in] value 状态值。
    /// @param[in] action 进入该状态后执行的动作；为空时忽略。
    /// @return 构建器自身，便于链式调用。
    Builder& onEnter(TState value, action_type action) {
        if (action) {
            actionsFor(value).enter.push_back(std::move(action));
        }
        return *this;
    }

    /// @brief 为一个状态追加退出动作。
    /// @param[in] value 状态值。
    /// @param[in] action 离开该状态前执行的动作；为空时忽略。
    /// @return 构建器自身，便于链式调用。
    Builder& onExit(TState value, action_type action) {
        if (action) {
            actionsFor(value).exit.push_back(std::move(action));
        }
        return *this;
    }

    /// @brief 应用一份状态声明（值 + 进入/退出动作）。
    /// @param[in] declaration 状态声明。
    /// @return 构建器自身，便于链式调用。
    Builder& state(State<TState> declaration) {
        detail::StateActionSet<TState>& slot = actionsFor(declaration.value());
        const auto& enter = declaration.enterActions();
        const auto& exit = declaration.exitActions();
        slot.enter.insert(slot.enter.end(), enter.begin(), enter.end());
        slot.exit.insert(slot.exit.end(), exit.begin(), exit.end());
        return *this;
    }

    /// @brief 登记转移观察者。
    ///
    /// 观察者在进入动作之后按登记顺序被调用，可以用于日志与诊断。
    /// @param[in] observer 收到 `Transition` 的函数。
    /// @return 构建器自身，便于链式调用。
    Builder& onTransition(observer_type observer) {
        if (observer) {
            observers_.push_back(std::move(observer));
        }
        return *this;
    }

    /// @brief 设置未处理信号的处理策略。
    /// @param[in] policy 策略；默认 `Log`。
    /// @return 构建器自身，便于链式调用。
    Builder& unhandled(UnhandledPolicy policy) noexcept {
        policy_ = policy;
        return *this;
    }

    /// @brief 设置诊断名称，写进未处理信号的日志。
    /// @param[in] label 名称，例如 `"Loader"`。
    /// @return 构建器自身，便于链式调用。
    Builder& label(std::string label) {
        label_ = std::move(label);
        return *this;
    }

    /// @brief 构建状态机，信号在调用 `send()` 的线程上就地处理。
    /// @return 新的状态机。
    StateMachine build() { return assemble(nullptr); }

    /// @brief 构建状态机，其他线程送入的信号交给 `dispatcher` 的线程处理。
    /// @param[in] dispatcher 归属调度器；必须比状态机活得久。
    /// @return 新的状态机。
    StateMachine build(Dispatcher& dispatcher) { return assemble(&dispatcher); }

private:
    StateMachine assemble(Dispatcher* dispatcher) {
        StateMachine machine;
        machine.impl_ =
            std::make_shared<Impl>(dispatcher, std::move(label_), initial_, policy_);
        machine.impl_->table = std::move(table_);
        machine.impl_->observers = std::move(observers_);
        return machine;
    }

    Builder& add(TState from, TSignal signal, TState to, guard_type guard) {
        table_.add(std::move(from), std::move(signal), std::move(to), std::move(guard));
        return *this;
    }

    detail::StateActionSet<TState>& actionsFor(const TState& value) {
        return table_.actionsFor(value);
    }

    TState initial_;
    std::string label_;
    UnhandledPolicy policy_ = UnhandledPolicy::Log;
    detail::StateTable<TState, TSignal> table_;
    std::vector<observer_type> observers_;
};

template <class TState, class TSignal>
auto StateMachine<TState, TSignal>::builder(TState initial) -> Builder {
    return Builder(std::move(initial));
}

} // namespace jewel
