#pragma once

/// @file
/// @brief 视觉状态组 `VisualStateManager`（设计 05 §10.5）。
///
/// 一个控件把外观拆成几组**命名状态组**：`CommonStates`（Normal / PointerOver /
/// Pressed / Disabled）、`FocusStates`（Unfocused / Focused）、`CheckStates`（Off / On /
/// Indeterminate）……**每组自带一个枚举类型**，组内状态互斥且数量固定，因此在编译期就能
/// 查错；组与组并行，各自持有当前状态。
///
/// 控件在交互发生时**主动**调用 `goToState()` 切换，不需要维护转移表。完整链条是：
/// `goToState()` 入队 → 旧状态退出动作 → 写入新状态 → 新状态进入动作 → 订阅者收到变化。
/// 退出/进入动作与订阅都可以启动动画、修正布局、通知外部；状态本身不是可绑定属性。
///
/// 与 `StateMachine` 的分工：`StateMachine` 是"信号 × 转移表"的逻辑状态机（有守卫、有非法
/// 转移的概念），适合加载流程这类业务状态；`VisualStateManager` 是外观状态组，控件自己决定
/// 什么时候切到哪一组状态，框架只保证顺序、通知与生命周期。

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
#include <jewel/core/subscription.hpp>
#include <jewel/ui/state_machine.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <vector>

namespace jewel {

/// @brief 一个状态组的声明：组名、初始状态、诊断名与逐状态的进入/退出动作。
///
/// 状态用组自己的枚举表示，枚举本身就是全部状态——没有一份重复的状态表，也不可能写出拼错的
/// 状态名。诊断名（`names()`）可选，只用于日志与外部工具；缺省用枚举的数值。
///
/// @tparam TState 该组的状态枚举。
template <class TState>
class StateGroupDecl {
public:
    static_assert(std::is_enum_v<TState>, "StateGroupDecl requires an enum state type");

    /// @brief 进入/退出动作。
    using action_type = std::function<void()>;

    /// @brief 声明一个组。
    /// @param[in] name 组名，例如 `"CommonStates"`。
    /// @param[in] initial 初始状态；不会被写入进入动作。
    StateGroupDecl(std::string name, TState initial)
        : name_(std::move(name)), initial_(initial) {}

    /// @brief 为一个状态追加进入动作。
    /// @param[in] state 状态值。
    /// @param[in] action 进入该状态后执行的动作；为空时忽略。
    /// @return 声明自身，便于链式调用。
    StateGroupDecl& onEnter(TState state, action_type action) {
        if (action) {
            enter_.emplace_back(state, std::move(action));
        }
        return *this;
    }

    /// @brief 为一个状态追加退出动作。
    /// @param[in] state 状态值。
    /// @param[in] action 离开该状态前执行的动作；为空时忽略。
    /// @return 声明自身，便于链式调用。
    StateGroupDecl& onExit(TState state, action_type action) {
        if (action) {
            exit_.emplace_back(state, std::move(action));
        }
        return *this;
    }

    /// @brief 设置诊断名的取法，用于日志与外部工具。
    /// @param[in] namer 把状态值转成名字的函数；为空表示用数值。
    /// @return 声明自身，便于链式调用。
    StateGroupDecl& names(std::function<std::string(TState)> namer) {
        namer_ = std::move(namer);
        return *this;
    }

    /// @brief 组名。
    /// @return 组名。
    const std::string& name() const noexcept { return name_; }

    /// @brief 初始状态。
    /// @return 初始状态值。
    TState initial() const noexcept { return initial_; }

    /// @brief 诊断名函数。
    /// @return 诊断名函数；没有设置时为空。
    const std::function<std::string(TState)>& namer() const noexcept { return namer_; }

    /// @brief 进入动作。
    /// @return 逐状态的进入动作，按声明顺序。
    const std::vector<std::pair<TState, action_type>>& enterActions() const noexcept {
        return enter_;
    }

    /// @brief 退出动作。
    /// @return 逐状态的退出动作，按声明顺序。
    const std::vector<std::pair<TState, action_type>>& exitActions() const noexcept {
        return exit_;
    }

private:
    std::string name_;
    TState initial_;
    std::function<std::string(TState)> namer_;
    std::vector<std::pair<TState, action_type>> enter_;
    std::vector<std::pair<TState, action_type>> exit_;
};

/// @brief 视觉状态管理器：多个命名状态组，主动触发，变化通过订阅传播（设计 05 §10.5）。
///
/// 组按枚举类型定位（`goToState<CommonState>(...)`），组名用于诊断与外部工具。一个枚举类型
/// 只对应一个组：一个组内的状态本来就是互斥的一整套。
///
/// @par 线程安全
/// `goToState()` 可在任意线程调用：绑定了 `Dispatcher` 时由该线程处理，否则在调用线程就地
/// 处理（多个线程的调用由内部队列串行化）。`currentState()`、`hasGroup()`、`pendingCount()`
/// 与 `isDisposed()` 可在任意线程调用；其余方法仅限归属线程。
/// @par 生命周期
/// 必须在归属线程销毁；析构等价于 `dispose()`，会丢弃待处理切换、取消本机启动的动画并执行
/// 销毁钩子。
class JEWEL_API VisualStateManager {
public:
    /// @brief 一次状态变化，传给不关心具体枚举的订阅者（日志、工具、调试面板）。
    struct StateChange {
        std::string_view group; ///< 组名，指向管理器内部的字符串。
        std::string from;       ///< 旧状态的诊断名。
        std::string to;         ///< 新状态的诊断名。
    };

    /// @brief 不关心枚举的观察者。
    using observer_type = std::function<void(const StateChange&)>;

    /// @brief 进入/退出动作。
    using action_type = std::function<void()>;

    /// @brief 声明构建器。
    class Builder;

    /// @brief 开始声明状态组。
    /// @param[in] label 诊断名称，写进日志。
    /// @return 构建器，链式声明完成后 `build()` 得到管理器。
    static Builder builder(std::string label = {});

    /// @brief 构造未配置的空管理器。
    ///
    /// 所有操作都是空操作：`currentState()` 返回 `TState{}`，`goToState()` 返回 `false`。
    VisualStateManager() noexcept = default;

    /// @brief 禁止复制：管理器持有队列、订阅与动画登记。
    VisualStateManager(const VisualStateManager&) = delete;

    /// @brief 禁止复制赋值。
    VisualStateManager& operator=(const VisualStateManager&) = delete;

    /// @brief 移动构造：源管理器变为空。
    /// @param[in] other 被移动的管理器。
    VisualStateManager(VisualStateManager&& other) noexcept;

    /// @brief 移动赋值：先销毁自身配置，再接管源管理器。
    /// @param[in] other 被移动的管理器。
    /// @return 自身引用。
    VisualStateManager& operator=(VisualStateManager&& other) noexcept;

    /// @brief 销毁管理器；等价于 `dispose()`。
    ~VisualStateManager();

    /// @brief 组数量。
    /// @return 已声明的组数；空管理器返回 0。
    std::size_t groupCount() const noexcept;

    /// @brief 按下标取组名。
    /// @param[in] index 组下标，必须小于 `groupCount()`。
    /// @return 组名；下标越界或空管理器返回空视图。
    std::string_view groupName(std::size_t index) const noexcept;

    /// @brief 按组名判断组是否存在。
    /// @param[in] group 组名。
    /// @return 存在时为 `true`。
    bool hasGroup(std::string_view group) const;

    /// @brief 按枚举类型判断组是否存在。
    /// @tparam TState 组的状态枚举。
    /// @return 存在时为 `true`。
    template <class TState>
    bool hasGroup() const {
        return hasGroupRaw(typeid(TState));
    }

    /// @brief 某个组当前状态的诊断名。
    /// @param[in] group 组名。
    /// @return 诊断名；组不存在时为空。
    std::string currentStateName(std::string_view group) const;

    /// @brief 某个组当前的枚举状态。
    /// @tparam TState 组的状态枚举。
    /// @return 当前状态；没有这个组时返回 `TState{}`。
    template <class TState>
    TState currentState() const {
        static_assert(std::is_enum_v<TState>, "currentState requires an enum state type");
        return static_cast<TState>(currentRaw(typeid(TState)));
    }

    /// @brief 主动切换某个组的状态。
    ///
    /// 切换入队后按到达顺序处理：旧状态的退出动作 → 写入新状态 → 新状态的进入动作 →
    /// 订阅者。切到当前状态是空操作（不触发任何动作与订阅）。
    /// @tparam TState 组的状态枚举。
    /// @param[in] state 目标状态。
    /// @return 已入队时为 `true`；没有这个枚举对应的组、或管理器已销毁时返回 `false`。
    template <class TState>
    bool goToState(TState state) {
        static_assert(std::is_enum_v<TState>, "goToState requires an enum state type");
        return goToRaw(typeid(TState), rawOf(state));
    }

    /// @brief 订阅某个组的状态变化，收到的是该组枚举的旧值与新值。
    /// @tparam TState 组的状态枚举。
    /// @param[in] observer 收到 `(from, to)` 的函数。
    /// @return 订阅句柄，销毁即取消订阅。
    template <class TState>
    [[nodiscard]] Subscription subscribe(std::function<void(TState, TState)> observer) {
        static_assert(std::is_enum_v<TState>, "subscribe requires an enum state type");
        if (!observer) {
            return {};
        }
        return subscribeRaw(typeid(TState),
                            [callback = std::move(observer)](std::uint64_t from,
                                                             std::uint64_t to) {
                                callback(static_cast<TState>(from), static_cast<TState>(to));
                            });
    }

    /// @brief 订阅任何组的状态变化，收到的是诊断名。
    /// @param[in] observer 收到 `StateChange` 的函数。
    /// @return 订阅句柄，销毁即取消订阅。
    [[nodiscard]] Subscription subscribe(observer_type observer);

    /// @brief 尚未处理的切换数。
    /// @return 队列中的切换数。
    std::size_t pendingCount() const noexcept;

    /// @brief 未处理组名的处理策略。
    /// @return 构建时指定的策略。
    UnhandledPolicy unhandledPolicy() const noexcept;

    /// @brief 至今因没有对应组而被拒绝的 `goToState()` 次数。
    /// @return 计数。
    std::size_t unhandledCount() const noexcept;

    /// @brief 是否已销毁。
    /// @return 已销毁时为 `true`。
    bool isDisposed() const noexcept;

    /// @brief 销毁管理器：丢弃待处理切换、取消动画、执行销毁钩子。
    void dispose();

    /// @brief 登记销毁钩子。
    /// @param[in] hook 销毁时执行的动作；已销毁时立即执行。
    void onDispose(std::function<void()> hook);

    /// @brief 关联动画调度器，之后用 `play()` 启动的动画都归本管理器管理。
    /// @param[in] scheduler 调度器；必须比管理器活得久。
    void attachScheduler(anim::AnimationScheduler& scheduler) noexcept;

    /// @brief 当前关联的动画调度器。
    /// @return 关联的调度器；没有时为 `nullptr`。
    anim::AnimationScheduler* scheduler() const noexcept;

    /// @brief 在关联的调度器上启动动画并登记，销毁时自动取消。
    /// @param[in] animation 动画。
    /// @param[in] options 播放选项。
    /// @return 播放句柄；没有关联调度器或已销毁时返回空句柄。
    anim::AnimationHandle play(anim::Animation animation, anim::AnimationOptions options = {});

    /// @brief 取消本管理器启动的全部动画，保留当前取值。
    void stopAnimations();

    /// @brief 本管理器仍在跟踪的动画数。
    /// @return 尚未结束的动画数。
    std::size_t animationCount() const noexcept;

private:
    struct Impl;

    /// @brief 把枚举值转成底层整数。
    /// @tparam TState 枚举类型。
    /// @param[in] state 状态值。
    /// @return 底层整数。
    template <class TState>
    static std::uint64_t rawOf(TState state) noexcept {
        return static_cast<std::uint64_t>(static_cast<std::underlying_type_t<TState>>(state));
    }

    std::uint64_t currentRaw(const std::type_info& type) const;
    bool hasGroupRaw(const std::type_info& type) const;
    bool goToRaw(const std::type_info& type, std::uint64_t raw);
    Subscription subscribeRaw(const std::type_info& type,
                              std::function<void(std::uint64_t, std::uint64_t)> observer);

    std::shared_ptr<Impl> impl_;
};

/// @brief 视觉状态管理器的构建器（设计 05 §10.5）。
///
/// 每组声明一个 `StateGroupDecl<TState>`；一个枚举类型只能有一个组。`onTransition()`、
/// `onChange()`、`unhandled()` 与 `label()` 作用于整台管理器。
class JEWEL_API VisualStateManager::Builder {
public:
    /// @brief 不关心枚举的观察者。
    using observer_type = std::function<void(const StateChange&)>;

    /// @brief 进入/退出动作。
    using action_type = std::function<void()>;

    /// @brief 从没有组的空表开始声明。
    /// @param[in] label 诊断名称。
    explicit Builder(std::string label);

    /// @brief 声明一个状态组。
    /// @tparam TState 组的状态枚举。
    /// @param[in] declaration 组声明。
    /// @return 构建器自身，便于链式调用。
    template <class TState>
    Builder& group(StateGroupDecl<TState> declaration) {
        PendingGroup pending;
        pending.name = declaration.name();
        pending.type = std::type_index(typeid(TState));
        pending.initial = VisualStateManager::rawOf(declaration.initial());
        if (const auto& namer = declaration.namer(); namer) {
            pending.namer = [namer](std::uint64_t raw) { return namer(static_cast<TState>(raw)); };
        } else {
            pending.namer = [](std::uint64_t raw) { return std::to_string(raw); };
        }
        for (const auto& [state, action] : declaration.enterActions()) {
            pending.enter.emplace_back(VisualStateManager::rawOf(state), action);
        }
        for (const auto& [state, action] : declaration.exitActions()) {
            pending.exit.emplace_back(VisualStateManager::rawOf(state), action);
        }
        groups_.push_back(std::move(pending));
        return *this;
    }

    /// @brief 登记任何组的状态变化观察者（全局）。
    /// @param[in] observer 收到 `StateChange` 的函数。
    /// @return 构建器自身，便于链式调用。
    Builder& onTransition(observer_type observer);

    /// @brief 登记一次状态变化之后的内部通知。
    ///
    /// 用于宿主（例如控件）在状态切换后让自己失效；在进入动作之后、订阅者之前调用。
    /// @param[in] hook 每次变化后执行的函数。
    /// @return 构建器自身，便于链式调用。
    Builder& onChange(action_type hook);

    /// @brief 设置组名未知时的处理策略。
    /// @param[in] policy 策略；默认 `Log`。
    /// @return 构建器自身，便于链式调用。
    Builder& unhandled(UnhandledPolicy policy) noexcept;

    /// @brief 设置诊断名称，写进日志。
    /// @param[in] label 名称，例如 `"Button"`。
    /// @return 构建器自身，便于链式调用。
    Builder& label(std::string label);

    /// @brief 构建管理器，切换在调用 `goToState()` 的线程上就地处理。
    /// @return 新的管理器。
    VisualStateManager build();

    /// @brief 构建管理器，其他线程的切换交给 `dispatcher` 的线程处理。
    /// @param[in] dispatcher 归属调度器；必须比管理器活得久。
    /// @return 新的管理器。
    VisualStateManager build(Dispatcher& dispatcher);

private:
    /// @brief 声明期的组：类型、名字、初始值、诊断名与逐状态动作。
    struct PendingGroup {
        std::string name;
        std::type_index type = std::type_index(typeid(void));
        std::uint64_t initial = 0;
        std::function<std::string(std::uint64_t)> namer;
        std::vector<std::pair<std::uint64_t, action_type>> enter;
        std::vector<std::pair<std::uint64_t, action_type>> exit;
    };

    VisualStateManager assemble(Dispatcher* dispatcher);

    std::string label_;
    std::vector<PendingGroup> groups_;
    std::vector<observer_type> observers_;
    action_type changeHook_;
    UnhandledPolicy policy_ = UnhandledPolicy::Log;
};

} // namespace jewel
