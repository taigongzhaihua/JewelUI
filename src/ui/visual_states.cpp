// 视觉状态组的非模板内核：不可变的组表 + 每组的当前状态原始值 + 订阅表。
//
// 组与状态在构建后不再变化，因此"当前状态"可以用一个原子整数表示，任意线程都能安全读取；
// 切换本身走与 `StateMachine` 相同的队列内核，保证动作、订阅与级联切换的次序确定。

#include <jewel/ui/visual_states.hpp>

#include <jewel/core/log.hpp>

#include <algorithm>
#include <atomic>
#include <exception>
#include <optional>

namespace jewel {

namespace {

constexpr std::size_t kNoGroup = static_cast<std::size_t>(-1);

void runActions(const std::vector<std::function<void()>>& actions) {
    for (const std::function<void()>& action : actions) {
        try {
            action();
        } catch (...) {
            detail::reportUnhandledException(std::current_exception());
        }
    }
}

} // namespace

struct VisualStateManager::Impl : detail::SubscriptionSource {
    // @brief 一个构建完成的组。
    struct Group {
        std::string name;
        std::type_index type{typeid(void)};
        std::function<std::string(std::uint64_t)> namer; ///< 状态值 → 诊断名。
        // @brief 逐状态的进入动作，按状态原始值查找。
        std::vector<std::pair<std::uint64_t, std::vector<action_type>>> enter;
        // @brief 逐状态的退出动作，按状态原始值查找。
        std::vector<std::pair<std::uint64_t, std::vector<action_type>>> exit;
        std::atomic<std::uint64_t> current{0}; ///< 当前状态的原始值。

        // @brief 取某个状态的进入动作。
        // @param[in] raw 状态原始值。
        // @return 动作列表；没有时为空。
        const std::vector<action_type>& enterOf(std::uint64_t raw) const {
            for (const auto& [value, actions] : enter) {
                if (value == raw) {
                    return actions;
                }
            }
            static const std::vector<action_type> kEmpty;
            return kEmpty;
        }

        // @brief 取某个状态的退出动作。
        // @param[in] raw 状态原始值。
        // @return 动作列表；没有时为空。
        const std::vector<action_type>& exitOf(std::uint64_t raw) const {
            for (const auto& [value, actions] : exit) {
                if (value == raw) {
                    return actions;
                }
            }
            static const std::vector<action_type> kEmpty;
            return kEmpty;
        }

        // @brief 状态值的诊断名。
        // @param[in] raw 状态原始值。
        // @return 诊断名。
        std::string nameOf(std::uint64_t raw) const {
            return namer ? namer(raw) : std::to_string(raw);
        }
    };

    // @brief 订阅表的一项。
    struct ObserverEntry {
        std::uint64_t id = 0;
        // @brief 订阅的组类型；空表示订阅所有组。
        std::optional<std::type_index> type;
        // @brief 收到 (from, to) 原始值的回调。
        std::function<void(std::uint64_t, std::uint64_t)> typed;
        // @brief 收到诊断名的回调；与 `typed` 只有一个是有效的。
        observer_type named;
    };

    Impl(Dispatcher* dispatcher, std::string labelValue, UnhandledPolicy policyValue)
        : core(std::make_shared<detail::StateMachineCore>(dispatcher, std::move(labelValue))),
          policy(policyValue) {}

    // @brief 按下标取组。
    Group* groupAt(std::size_t index) const {
        return index < groups.size() ? groups[index].get() : nullptr;
    }

    // @brief 按类型找组。
    std::size_t indexOf(const std::type_index& type) const {
        for (std::size_t index = 0; index < groups.size(); ++index) {
            if (groups[index]->type == type) {
                return index;
            }
        }
        return kNoGroup;
    }

    // @brief 按名字找组。
    std::size_t indexOfName(std::string_view name) const {
        for (std::size_t index = 0; index < groups.size(); ++index) {
            if (groups[index]->name == name) {
                return index;
            }
        }
        return kNoGroup;
    }

    // @brief 记录一次没有对应组的切换请求。
    void report(const std::type_info& type) {
        unhandled.fetch_add(1, std::memory_order_relaxed);
        if (policy == UnhandledPolicy::Ignore) {
            return;
        }
        std::string message =
            core->label().empty() ? std::string("VisualStateManager") : core->label();
        message += ": 没有声明状态组 ";
        message += type.name();
        message += "，这一次切换被忽略";
        log(LogLevel::Warning, message);
        if (policy == UnhandledPolicy::Assert) {
            JEWEL_ASSERT(false && "visual state manager has no group for this state type");
        }
    }

    // @brief 通知订阅者一次变化。
    // @param[in] group 发生变化的组。
    // @param[in] from 旧状态原始值。
    // @param[in] to 新状态原始值。
    void notify(const Group& group, std::uint64_t from, std::uint64_t to) {
        if (changeHook) {
            try {
                changeHook();
            } catch (...) {
                detail::reportUnhandledException(std::current_exception());
            }
        }
        // 诊断名只在真正需要时构造：没有全局订阅者时不做任何字符串工作。
        std::optional<StateChange> change;
        for (const ObserverEntry& entry : observers) {
            if (entry.typed) {
                if (!entry.type.has_value() || *entry.type == group.type) {
                    try {
                        entry.typed(from, to);
                    } catch (...) {
                        detail::reportUnhandledException(std::current_exception());
                    }
                }
                continue;
            }
            if (!change.has_value()) {
                change = StateChange{std::string_view(group.name), group.nameOf(from),
                                     group.nameOf(to)};
            }
            try {
                entry.named(*change);
            } catch (...) {
                detail::reportUnhandledException(std::current_exception());
            }
        }
    }

    // @brief 应用一次切换：退出 → 写入 → 进入 → 通知。
    // @param[in] groupIndex 组下标。
    // @param[in] raw 目标状态的原始值。
    void apply(std::size_t groupIndex, std::uint64_t raw) {
        Group& group = *groups[groupIndex];
        const std::uint64_t from = group.current.load(std::memory_order_relaxed);
        if (from == raw) {
            return;
        }
        runActions(group.exitOf(from));
        group.current.store(raw, std::memory_order_relaxed);
        runActions(group.enterOf(raw));
        notify(group, from, raw);
    }

    // @brief 撤销一个订阅。
    // @param[in] id 订阅编号。
    void removeSubscription(std::uint64_t id) noexcept override {
        const auto matches = [id](const ObserverEntry& entry) { return entry.id == id; };
        observers.erase(std::remove_if(observers.begin(), observers.end(), matches),
                        observers.end());
    }

    std::shared_ptr<detail::StateMachineCore> core;
    std::vector<std::unique_ptr<Group>> groups;
    std::vector<ObserverEntry> observers;
    action_type changeHook;
    UnhandledPolicy policy = UnhandledPolicy::Log;
    std::atomic<std::size_t> unhandled{0};
    std::uint64_t nextObserverId = 1;
};

VisualStateManager::VisualStateManager(VisualStateManager&& other) noexcept = default;

VisualStateManager& VisualStateManager::operator=(VisualStateManager&& other) noexcept {
    if (this != &other) {
        if (impl_) {
            impl_->core->close();
        }
        impl_ = std::move(other.impl_);
    }
    return *this;
}

VisualStateManager::~VisualStateManager() {
    if (impl_) {
        impl_->core->close();
    }
}

std::size_t VisualStateManager::groupCount() const noexcept {
    return impl_ ? impl_->groups.size() : 0;
}

std::string_view VisualStateManager::groupName(std::size_t index) const noexcept {
    if (!impl_ || index >= impl_->groups.size()) {
        return {};
    }
    return impl_->groups[index]->name;
}

bool VisualStateManager::hasGroup(std::string_view group) const {
    return impl_ ? impl_->indexOfName(group) != kNoGroup : false;
}

bool VisualStateManager::hasGroupRaw(const std::type_info& type) const {
    return impl_ ? impl_->indexOf(std::type_index(type)) != kNoGroup : false;
}

std::string VisualStateManager::currentStateName(std::string_view group) const {
    if (!impl_) {
        return {};
    }
    const std::size_t index = impl_->indexOfName(group);
    if (index == kNoGroup) {
        return {};
    }
    const Impl::Group& entry = *impl_->groups[index];
    return entry.nameOf(entry.current.load(std::memory_order_relaxed));
}

std::uint64_t VisualStateManager::currentRaw(const std::type_info& type) const {
    if (!impl_) {
        return 0;
    }
    const std::size_t index = impl_->indexOf(std::type_index(type));
    if (index == kNoGroup) {
        return 0;
    }
    return impl_->groups[index]->current.load(std::memory_order_relaxed);
}

bool VisualStateManager::goToRaw(const std::type_info& type, std::uint64_t raw) {
    if (!impl_) {
        return false;
    }
    const std::size_t index = impl_->indexOf(std::type_index(type));
    if (index == kNoGroup) {
        impl_->report(type);
        return false;
    }
    const std::weak_ptr<Impl> weak = impl_;
    return impl_->core->enqueue([weak, index, raw] {
        if (const std::shared_ptr<Impl> target = weak.lock()) {
            target->apply(index, raw);
        }
    });
}

Subscription VisualStateManager::subscribe(observer_type observer) {
    if (!impl_ || !observer) {
        return {};
    }
    const std::uint64_t id = impl_->nextObserverId++;
    Impl::ObserverEntry entry;
    entry.id = id;
    entry.named = std::move(observer);
    impl_->observers.push_back(std::move(entry));
    return detail::subscribeTo(std::weak_ptr<detail::SubscriptionSource>(impl_), id);
}

Subscription VisualStateManager::subscribeRaw(
    const std::type_info& type, std::function<void(std::uint64_t, std::uint64_t)> observer) {
    if (!impl_ || !observer) {
        return {};
    }
    const std::uint64_t id = impl_->nextObserverId++;
    Impl::ObserverEntry entry;
    entry.id = id;
    entry.type = std::type_index(type);
    entry.typed = std::move(observer);
    impl_->observers.push_back(std::move(entry));
    return detail::subscribeTo(std::weak_ptr<detail::SubscriptionSource>(impl_), id);
}

std::size_t VisualStateManager::pendingCount() const noexcept {
    return impl_ ? impl_->core->pendingCount() : 0;
}

UnhandledPolicy VisualStateManager::unhandledPolicy() const noexcept {
    return impl_ ? impl_->policy : UnhandledPolicy::Log;
}

std::size_t VisualStateManager::unhandledCount() const noexcept {
    return impl_ ? impl_->unhandled.load(std::memory_order_relaxed) : 0;
}

bool VisualStateManager::isDisposed() const noexcept {
    return impl_ ? impl_->core->isClosed() : true;
}

void VisualStateManager::dispose() {
    if (impl_) {
        impl_->core->close();
    }
}

void VisualStateManager::onDispose(std::function<void()> hook) {
    if (impl_) {
        impl_->core->onClose(std::move(hook));
    }
}

void VisualStateManager::attachScheduler(anim::AnimationScheduler& scheduler) noexcept {
    if (impl_) {
        impl_->core->attachScheduler(&scheduler);
    }
}

anim::AnimationScheduler* VisualStateManager::scheduler() const noexcept {
    return impl_ ? impl_->core->scheduler() : nullptr;
}

anim::AnimationHandle VisualStateManager::play(anim::Animation animation,
                                               anim::AnimationOptions options) {
    if (!impl_) {
        return {};
    }
    return impl_->core->play(std::move(animation), std::move(options));
}

void VisualStateManager::stopAnimations() {
    if (impl_) {
        impl_->core->stopAnimations();
    }
}

std::size_t VisualStateManager::animationCount() const noexcept {
    return impl_ ? impl_->core->animationCount() : 0;
}

VisualStateManager::Builder VisualStateManager::builder(std::string label) {
    return Builder(std::move(label));
}

VisualStateManager::Builder::Builder(std::string label) : label_(std::move(label)) {}

VisualStateManager::Builder& VisualStateManager::Builder::onTransition(observer_type observer) {
    if (observer) {
        observers_.push_back(std::move(observer));
    }
    return *this;
}

VisualStateManager::Builder& VisualStateManager::Builder::onChange(action_type hook) {
    if (hook) {
        changeHook_ = std::move(hook);
    }
    return *this;
}

VisualStateManager::Builder& VisualStateManager::Builder::unhandled(
    UnhandledPolicy policy) noexcept {
    policy_ = policy;
    return *this;
}

VisualStateManager::Builder& VisualStateManager::Builder::label(std::string label) {
    label_ = std::move(label);
    return *this;
}

VisualStateManager VisualStateManager::Builder::build() {
    return assemble(nullptr);
}

VisualStateManager VisualStateManager::Builder::build(Dispatcher& dispatcher) {
    return assemble(&dispatcher);
}

VisualStateManager VisualStateManager::Builder::assemble(Dispatcher* dispatcher) {
    VisualStateManager manager;
    manager.impl_ = std::make_shared<Impl>(dispatcher, std::move(label_), policy_);
    manager.impl_->changeHook = std::move(changeHook_);
    for (observer_type& observer : observers_) {
        Impl::ObserverEntry entry;
        entry.id = manager.impl_->nextObserverId++;
        entry.named = std::move(observer);
        manager.impl_->observers.push_back(std::move(entry));
    }
    observers_.clear();

    manager.impl_->groups.reserve(groups_.size());
    for (PendingGroup& pending : groups_) {
        // 一个枚举类型对应一个组：组内状态本来就是互斥的一整套。
        if (manager.impl_->indexOf(pending.type) != kNoGroup) {
            JEWEL_ASSERT(false && "one visual state group per state enum type");
            continue;
        }
        if (pending.name.empty()) {
            JEWEL_ASSERT(false && "visual state group needs a name");
            continue;
        }
        auto group = std::make_unique<Impl::Group>();
        group->name = pending.name;
        group->type = pending.type;
        group->namer = std::move(pending.namer);
        // 逐状态动作按状态值归并：同一状态可以有多条动作，按声明顺序执行。
        const auto attach = [](const std::vector<std::pair<std::uint64_t, action_type>>& hooks,
                               std::vector<std::pair<std::uint64_t, std::vector<action_type>>>&
                                   target) {
            for (const auto& [value, hook] : hooks) {
                auto found = std::find_if(target.begin(), target.end(),
                                          [value](const auto& entry) {
                                              return entry.first == value;
                                          });
                if (found == target.end()) {
                    target.emplace_back(value, std::vector<action_type>{hook});
                } else {
                    found->second.push_back(hook);
                }
            }
        };
        attach(pending.enter, group->enter);
        attach(pending.exit, group->exit);
        group->current.store(pending.initial, std::memory_order_relaxed);
        manager.impl_->groups.push_back(std::move(group));
    }
    return manager;
}

} // namespace jewel
