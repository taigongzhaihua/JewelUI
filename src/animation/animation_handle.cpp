#include <jewel/animation/animation_handle.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <utility>

#include "animation/playback.hpp"

namespace jewel::anim {

namespace {

// 无限重复用一个很大的位置表示：夹取与取模都不需要额外的分支。
constexpr double kInfinitePosition = 1.0e18;
// 一次推进里最多报告这么多次周期边界，避免长时间挂起后回调刷屏。
constexpr int kMaxIterationReports = 64;

bool coversBackwards(FillMode fill) noexcept {
    return fill == FillMode::Backwards || fill == FillMode::Both;
}

double periodOf(const detail::Playback& playback) noexcept {
    return detail::secondsOf(playback.duration);
}

double totalPosition(const detail::Playback& playback) noexcept {
    const double period = periodOf(playback);
    if (!(period > 0.0)) {
        return 0.0;
    }
    const int iterations = playback.options.repeat.times();
    if (iterations < 0) {
        return kInfinitePosition;
    }
    return period * static_cast<double>(iterations);
}

int clampIteration(double index) noexcept {
    constexpr double kMax = 2147483647.0;
    if (!(index > 0.0)) {
        return 0;
    }
    return index > kMax ? 2147483647 : static_cast<int>(index);
}

// 当前周期内的线性比例。
float ratioOf(const detail::Playback& playback) noexcept {
    const double period = periodOf(playback);
    if (!(period > 0.0)) {
        return 1.0f;
    }
    return static_cast<float>(std::clamp(detail::secondsOf(playback.elapsed) / period, 0.0, 1.0));
}

// 当前周期内的呈现时间：按方向与周期序号折返。
Duration presentationTime(const detail::Playback& playback) noexcept {
    const float ratio = ratioOf(playback);
    float folded = ratio;
    switch (playback.options.direction) {
    case PlaybackDirection::Forward:
        break;
    case PlaybackDirection::Reverse:
        folded = 1.0f - ratio;
        break;
    case PlaybackDirection::Alternate:
        folded = playback.iteration % 2 == 0 ? ratio : 1.0f - ratio;
        break;
    case PlaybackDirection::AlternateReverse:
        folded = playback.iteration % 2 == 0 ? 1.0f - ratio : ratio;
        break;
    }
    return detail::durationOf(periodOf(playback) * static_cast<double>(folded));
}

void reportIteration(detail::Playback& playback, int previous, int current) {
    if (!playback.onIteration || previous == current) {
        return;
    }
    const bool forward = current > previous;
    int index = forward ? previous + 1 : previous - 1;
    const int step = forward ? 1 : -1;
    for (int count = 0; count < kMaxIterationReports && index != current + step; ++count) {
        playback.onIteration(index);
        index += step;
    }
}

void complete(detail::Playback& playback, bool pushToEnd) {
    playback.state = PlayState::Completed;
    if (pushToEnd) {
        // 结束时把目标精确推到终点：中途的采样最多差一帧。
        playback.animation.sampleFinal(playback.duration);
    }
    if (playback.onStopped) {
        const auto handler = playback.onStopped;
        handler(StopReason::Completed);
    }
    if (playback.onCompleted) {
        const auto handler = playback.onCompleted;
        handler();
    }
}

} // namespace

namespace detail {

double secondsOf(Duration value) noexcept {
    return std::chrono::duration<double>(value).count();
}

Duration durationOf(double seconds) noexcept {
    const double nanoseconds = seconds * 1.0e9;
    const double limit = static_cast<double>(Duration::max().count());
    if (!(nanoseconds < limit)) {
        return Duration::max();
    }
    if (!(nanoseconds > -limit)) {
        return Duration::min();
    }
    return Duration{static_cast<std::int64_t>(std::llround(nanoseconds))};
}

void apply(Playback& playback) {
    playback.animation.sample(presentationTime(playback));
}

void start(Playback& playback) {
    playback.elapsed = Duration{0};
    playback.iteration = 0;
    playback.state = PlayState::Running;
    apply(playback);
}

void seekTo(Playback& playback, Duration position) {
    const double period = periodOf(playback);
    if (!(period > 0.0)) {
        complete(playback, false);
        return;
    }
    const double total = totalPosition(playback);
    const double target = std::clamp(secondsOf(position), 0.0, total);
    int next = clampIteration(std::floor(target / period));
    // 落在终点时不要报出新的周期：有限重复的最后一个周期就是终点所在的那一个。
    const int iterations = playback.options.repeat.times();
    if (iterations > 0 && next >= iterations) {
        next = iterations - 1;
    }
    const int previous = playback.iteration;
    playback.iteration = next;
    playback.elapsed = durationOf(target - static_cast<double>(next) * period);
    apply(playback);
    reportIteration(playback, previous, next);
    if (target >= total) {
        complete(playback, true);
    }
}

void advance(Playback& playback, Duration delta) {
    if (playback.state != PlayState::Running) {
        return;
    }
    const double period = periodOf(playback);
    if (!(period > 0.0)) {
        complete(playback, true);
        return;
    }
    const double step = secondsOf(delta) * static_cast<double>(playback.rate);
    const double position = secondsOf(playback.elapsed) +
                            static_cast<double>(playback.iteration) * period + step;
    if (step < 0.0 && position <= 0.0) {
        // 反向播放回到起点：算作完成，但不要跳回终点。
        seekTo(playback, Duration{0});
        complete(playback, false);
        return;
    }
    seekTo(playback, durationOf(position));
}

void finishNow(Playback& playback) {
    const double total = totalPosition(playback);
    if (!(total > 0.0)) {
        complete(playback, true);
        return;
    }
    seekTo(playback, durationOf(total));
}

void suspend(Playback& playback, StopReason reason) {
    if (playback.state == PlayState::Stopped || playback.state == PlayState::Completed) {
        return;
    }
    playback.state = PlayState::Stopped;
    if (playback.onStopped) {
        const auto handler = playback.onStopped;
        handler(reason);
    }
}

void stopAndRestore(Playback& playback) {
    if (playback.state == PlayState::Idle) {
        playback.state = PlayState::Stopped;
        return;
    }
    playback.state = PlayState::Stopped;
    if (coversBackwards(playback.options.fill)) {
        playback.animation.sample(Duration{0});
    } else {
        playback.animation.restore();
    }
    if (playback.onStopped) {
        const auto handler = playback.onStopped;
        handler(StopReason::User);
    }
}

Duration totalDuration(const Playback& playback) noexcept {
    const std::int64_t period = playback.duration.count();
    if (!(period > 0)) {
        return Duration{0};
    }
    const int iterations = playback.options.repeat.times();
    if (iterations < 0) {
        return Duration::max();
    }
    const std::int64_t limit = Duration::max().count();
    if (period > limit / (iterations > 0 ? iterations : 1)) {
        return Duration::max();
    }
    return Duration{period * static_cast<std::int64_t>(iterations)};
}

} // namespace detail

bool AnimationHandle::isValid() const noexcept {
    return playback_ != nullptr;
}

void AnimationHandle::play() {
    if (playback_ == nullptr) {
        return;
    }
    if (playback_->state == PlayState::Paused) {
        playback_->state = PlayState::Running;
        return;
    }
    detail::start(*playback_);
}

void AnimationHandle::pause() {
    if (playback_ != nullptr && playback_->state == PlayState::Running) {
        playback_->state = PlayState::Paused;
    }
}

void AnimationHandle::resume() {
    if (playback_ != nullptr && playback_->state == PlayState::Paused) {
        playback_->state = PlayState::Running;
    }
}

void AnimationHandle::stop() {
    if (playback_ != nullptr) {
        detail::stopAndRestore(*playback_);
    }
}

void AnimationHandle::cancel() {
    if (playback_ != nullptr) {
        detail::suspend(*playback_, StopReason::User);
    }
}

void AnimationHandle::finish() {
    if (playback_ != nullptr) {
        detail::finishNow(*playback_);
    }
}

void AnimationHandle::reverse() {
    if (playback_ == nullptr) {
        return;
    }
    switch (playback_->options.direction) {
    case PlaybackDirection::Forward:
        playback_->options.direction = PlaybackDirection::Reverse;
        break;
    case PlaybackDirection::Reverse:
        playback_->options.direction = PlaybackDirection::Forward;
        break;
    case PlaybackDirection::Alternate:
        playback_->options.direction = PlaybackDirection::AlternateReverse;
        break;
    case PlaybackDirection::AlternateReverse:
        playback_->options.direction = PlaybackDirection::Alternate;
        break;
    }
    detail::apply(*playback_);
}

void AnimationHandle::seek(Duration position) {
    if (playback_ != nullptr) {
        detail::seekTo(*playback_, position);
    }
}

void AnimationHandle::setPlaybackRate(float rate) {
    if (playback_ != nullptr) {
        playback_->rate = rate;
    }
}

void AnimationHandle::setRepeat(Repeat repeat) {
    if (playback_ != nullptr) {
        playback_->options.repeat = repeat;
    }
}

void AnimationHandle::setDirection(PlaybackDirection direction) {
    if (playback_ != nullptr && playback_->options.direction != direction) {
        playback_->options.direction = direction;
        detail::apply(*playback_);
    }
}

PlayState AnimationHandle::state() const noexcept {
    return playback_ != nullptr ? playback_->state : PlayState::Idle;
}

bool AnimationHandle::isFinished() const noexcept {
    const PlayState current = state();
    return current == PlayState::Completed || current == PlayState::Stopped;
}

Duration AnimationHandle::duration() const noexcept {
    return playback_ != nullptr ? playback_->duration : Duration{0};
}

Duration AnimationHandle::currentTime() const noexcept {
    if (playback_ == nullptr) {
        return Duration{0};
    }
    return detail::durationOf(detail::secondsOf(playback_->elapsed) +
                              detail::secondsOf(playback_->duration) *
                                  static_cast<double>(playback_->iteration));
}

int AnimationHandle::currentIteration() const noexcept {
    return playback_ != nullptr ? playback_->iteration : 0;
}

const AnimationOptions& AnimationHandle::options() const noexcept {
    static const AnimationOptions kDefault{};
    return playback_ != nullptr ? playback_->options : kDefault;
}

std::vector<ChannelId> AnimationHandle::channels() const {
    return playback_ != nullptr ? playback_->channels : std::vector<ChannelId>{};
}

void AnimationHandle::onCompleted(std::function<void()> handler) {
    if (playback_ != nullptr) {
        playback_->onCompleted = std::move(handler);
    }
}

void AnimationHandle::onStopped(std::function<void(StopReason)> handler) {
    if (playback_ != nullptr) {
        playback_->onStopped = std::move(handler);
    }
}

void AnimationHandle::onIteration(std::function<void(int)> handler) {
    if (playback_ != nullptr) {
        playback_->onIteration = std::move(handler);
    }
}

} // namespace jewel::anim
