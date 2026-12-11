#include <jewel/animation/scheduler.hpp>

#include <algorithm>
#include <utility>
#include <vector>

#include "animation/playback.hpp"

namespace jewel::anim {

namespace {

// 同一属性上的整属性动画与任意子通道动画互相冲突；不同子通道互不影响。
bool conflicts(const ChannelId& left, const ChannelId& right) noexcept {
    return left.owner == right.owner && left.property == right.property &&
           (left.sub == right.sub || left.sub == 0 || right.sub == 0);
}

bool overlaps(const detail::Playback& playback, const std::vector<ChannelId>& channels) {
    for (const ChannelId& existing : playback.channels) {
        for (const ChannelId& incoming : channels) {
            if (conflicts(existing, incoming)) {
                return true;
            }
        }
    }
    return false;
}

} // namespace

class AnimationScheduler::Impl {
public:
    // 只保留弱引用：句柄是播放状态的唯一所有者，用户丢弃句柄后播放随之停止。
    std::vector<std::weak_ptr<detail::Playback>> entries;
    // 有动画开始播放时通知宿主，由它把下一帧排上。
    std::function<void()> onAnimationStarted;
};

AnimationScheduler::AnimationScheduler() : impl_(std::make_unique<Impl>()) {}

AnimationScheduler::~AnimationScheduler() = default;

AnimationHandle AnimationScheduler::start(Animation animation, AnimationOptions options) {
    auto playback = std::make_shared<detail::Playback>();
    playback->animation = std::move(animation);
    playback->options = options;
    playback->rate = options.playbackRate;
    playback->duration = playback->animation.duration();
    playback->channels = playback->animation.channels();

    // 替换：先让旧播放停下（不回退取值），再登记新播放。
    for (std::size_t index = 0; index < impl_->entries.size();) {
        const std::shared_ptr<detail::Playback> existing = impl_->entries[index].lock();
        if (existing == nullptr) {
            impl_->entries.erase(impl_->entries.begin() + static_cast<std::ptrdiff_t>(index));
            continue;
        }
        if (overlaps(*existing, playback->channels)) {
            detail::suspend(*existing, StopReason::Replaced);
            impl_->entries.erase(impl_->entries.begin() + static_cast<std::ptrdiff_t>(index));
            continue;
        }
        ++index;
    }

    impl_->entries.push_back(playback);
    AnimationHandle handle;
    handle.playback_ = playback;
    if (options.autoStart) {
        handle.play();
        // 帧由宿主驱动：先把它叫醒，它才会来 `advance()`。
        if (impl_->onAnimationStarted) {
            impl_->onAnimationStarted();
        }
    }
    return handle;
}

void AnimationScheduler::onAnimationStarted(std::function<void()> handler) {
    impl_->onAnimationStarted = std::move(handler);
}

void AnimationScheduler::advance(Duration delta) {
    std::vector<std::shared_ptr<detail::Playback>> alive;
    alive.reserve(impl_->entries.size());
    for (const std::weak_ptr<detail::Playback>& entry : impl_->entries) {
        if (std::shared_ptr<detail::Playback> playback = entry.lock()) {
            alive.push_back(std::move(playback));
        }
    }
    // 先清理过期条目，再推进：推进过程中可能触发回调启动新动画，那属于下一帧的事。
    impl_->entries.erase(
        std::remove_if(impl_->entries.begin(), impl_->entries.end(),
                       [](const std::weak_ptr<detail::Playback>& entry) {
                           return entry.expired();
                       }),
        impl_->entries.end());
    for (const std::shared_ptr<detail::Playback>& playback : alive) {
        detail::advance(*playback, delta);
    }
}

void AnimationScheduler::stopAll(StopReason reason) {
    std::vector<std::shared_ptr<detail::Playback>> alive;
    alive.reserve(impl_->entries.size());
    for (const std::weak_ptr<detail::Playback>& entry : impl_->entries) {
        if (std::shared_ptr<detail::Playback> playback = entry.lock()) {
            alive.push_back(std::move(playback));
        }
    }
    for (const std::shared_ptr<detail::Playback>& playback : alive) {
        detail::suspend(*playback, reason);
    }
    impl_->entries.clear();
}

std::size_t AnimationScheduler::activeCount() const noexcept {
    std::size_t total = 0;
    for (const std::weak_ptr<detail::Playback>& entry : impl_->entries) {
        const std::shared_ptr<detail::Playback> playback = entry.lock();
        if (playback != nullptr && playback->state == PlayState::Running) {
            ++total;
        }
    }
    return total;
}

std::size_t AnimationScheduler::handleCount() const noexcept {
    std::size_t total = 0;
    for (const std::weak_ptr<detail::Playback>& entry : impl_->entries) {
        if (!entry.expired()) {
            ++total;
        }
    }
    return total;
}

} // namespace jewel::anim
