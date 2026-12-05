#include <jewel/ui/state_machine.hpp>

#include <algorithm>
#include <exception>
#include <memory>
#include <mutex>
#include <string_view>
#include <utility>
#include <vector>

namespace jewel {

std::string_view toString(UnhandledPolicy policy) noexcept {
    switch (policy) {
    case UnhandledPolicy::Ignore:
        return "Ignore";
    case UnhandledPolicy::Log:
        return "Log";
    case UnhandledPolicy::Assert:
        return "Assert";
    }
    return "Unknown";
}

namespace detail {

StateMachineCore::StateMachineCore(Dispatcher* dispatcher, std::string label)
    : label_(std::move(label)), dispatcher_(dispatcher) {}

StateMachineCore::~StateMachineCore() = default;

bool StateMachineCore::enqueue(std::function<void()> job) {
    if (!job) {
        return false;
    }
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (closed_) {
            return false;
        }
        queue_.push_back(std::move(job));
        if (scheduled_) {
            // 已有抽取在跑：它会在处理完当前动作后看到这条新条目，顺序自然保持。
            return true;
        }
        scheduled_ = true;
    }
    schedule();
    return true;
}

void StateMachineCore::schedule() {
    Dispatcher* dispatcher = nullptr;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (closed_) {
            scheduled_ = false;
            return;
        }
        dispatcher = dispatcher_;
    }
    if (dispatcher == nullptr || dispatcher->checkAccess()) {
        drain();
        return;
    }
    // 跨线程：交给归属线程抽取。只投递一次，后续入队由 scheduled_ 挡住。
    const std::weak_ptr<StateMachineCore> weak = weak_from_this();
    dispatcher->post([weak] {
        if (const std::shared_ptr<StateMachineCore> self = weak.lock()) {
            self->drain();
        }
    });
}

void StateMachineCore::drain() {
    for (;;) {
        std::function<void()> job;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            if (closed_ || queue_.empty()) {
                scheduled_ = false;
                return;
            }
            job = std::move(queue_.front());
            queue_.pop_front();
        }
        // 动作在锁外执行：它可以再次入队、关闭内核或读取待处理数量。
        job();
    }
}

void StateMachineCore::close() {
    std::vector<anim::AnimationHandle> animations;
    std::vector<std::function<void()>> hooks;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (closed_) {
            return;
        }
        closed_ = true;
        scheduled_ = false;
        queue_.clear();
        animations.swap(animations_);
        hooks.swap(closeHooks_);
        scheduler_ = nullptr;
    }
    for (anim::AnimationHandle& animation : animations) {
        animation.cancel();
    }
    for (auto hook = hooks.rbegin(); hook != hooks.rend(); ++hook) {
        try {
            (*hook)();
        } catch (...) {
            reportUnhandledException(std::current_exception());
        }
    }
}

bool StateMachineCore::isClosed() const noexcept {
    const std::lock_guard<std::mutex> lock(mutex_);
    return closed_;
}

std::size_t StateMachineCore::pendingCount() const noexcept {
    const std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size();
}

void StateMachineCore::attachScheduler(anim::AnimationScheduler* scheduler) noexcept {
    const std::lock_guard<std::mutex> lock(mutex_);
    scheduler_ = scheduler;
}

anim::AnimationScheduler* StateMachineCore::scheduler() const noexcept {
    const std::lock_guard<std::mutex> lock(mutex_);
    return scheduler_;
}

anim::AnimationHandle StateMachineCore::play(anim::Animation animation,
                                             anim::AnimationOptions options) {
    anim::AnimationScheduler* scheduler = nullptr;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (closed_ || scheduler_ == nullptr) {
            return {};
        }
        scheduler = scheduler_;
    }
    // 调度器不是线程安全的，启动动画必须在归属线程上做。
    anim::AnimationHandle handle = scheduler->start(std::move(animation), std::move(options));
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (closed_) {
            handle.cancel();
            return {};
        }
        // 已经结束的播放不会再被取消，登记表里只留还在跑的。
        animations_.erase(std::remove_if(animations_.begin(), animations_.end(),
                                         [](const anim::AnimationHandle& entry) {
                                             return entry.isFinished();
                                         }),
                          animations_.end());
        animations_.push_back(handle);
    }
    return handle;
}

void StateMachineCore::stopAnimations() {
    std::vector<anim::AnimationHandle> animations;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        animations.swap(animations_);
    }
    for (anim::AnimationHandle& animation : animations) {
        animation.cancel();
    }
}

std::size_t StateMachineCore::animationCount() const noexcept {
    const std::lock_guard<std::mutex> lock(mutex_);
    std::size_t total = 0;
    for (const anim::AnimationHandle& animation : animations_) {
        if (!animation.isFinished()) {
            ++total;
        }
    }
    return total;
}

void StateMachineCore::onClose(std::function<void()> hook) {
    if (!hook) {
        return;
    }
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (!closed_) {
            closeHooks_.push_back(std::move(hook));
            return;
        }
    }
    try {
        hook();
    } catch (...) {
        reportUnhandledException(std::current_exception());
    }
}

} // namespace detail

} // namespace jewel
