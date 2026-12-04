#include <jewel/animation/group.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

#include "animation/animation_node.hpp"

namespace jewel::anim {

namespace {

bool allEmpty(const std::vector<Animation>& children) noexcept {
    return std::all_of(children.begin(), children.end(),
                       [](const Animation& child) { return child.isEmpty(); });
}

Duration secondsToDuration(double seconds) noexcept {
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

double durationToSeconds(Duration value) noexcept {
    return std::chrono::duration<double>(value).count();
}

// 偏移加跨度，溢出时饱和到 `Duration::max()`：串行组里出现循环子动画时，后续子动画
// 事实上永远不会开始，用饱和值表达比回绕成负数更安全。
Duration saturatedAdd(Duration left, Duration right) noexcept {
    if (left == Duration::max() || right == Duration::max()) {
        return Duration::max();
    }
    const std::int64_t limit = Duration::max().count();
    if (right.count() > 0 && left.count() > limit - right.count()) {
        return Duration::max();
    }
    if (right.count() < 0 && left.count() < Duration::min().count() - right.count()) {
        return Duration::min();
    }
    return left + right;
}

Duration saturatedMultiply(Duration value, std::int64_t factor) noexcept {
    if (factor <= 0) {
        return Duration{0};
    }
    if (value.count() <= 0) {
        return Duration{0};
    }
    const std::int64_t limit = Duration::max().count();
    if (value.count() > limit / factor) {
        return Duration::max();
    }
    return value * factor;
}

} // namespace

namespace detail {

LeafNode::LeafNode(Timeline timeline, Easing easing, std::function<void(float)> apply)
    : timeline_(timeline), easing_(easing), apply_(std::move(apply)) {}

void LeafNode::sample(Duration elapsed) const {
    if (!apply_) {
        return;
    }
    const TimelineSample time = timeline_.sample(elapsed);
    if (!time.apply) {
        return;
    }
    apply_(easing_.isLinear() ? time.progress : easing_(time.progress));
}

GroupNode::GroupNode(std::vector<Animation> children, std::vector<Duration> offsets)
    : children_(std::move(children)), offsets_(std::move(offsets)) {
    if (offsets_.size() != children_.size()) {
        offsets_.resize(children_.size(), Duration{0});
    }
    for (std::size_t index = 0; index < children_.size(); ++index) {
        duration_ = (std::max)(duration_, saturatedAdd(offsets_[index], children_[index].duration()));
    }
}

std::size_t GroupNode::leafCount() const noexcept {
    std::size_t total = 0;
    for (const Animation& child : children_) {
        total += child.leafCount();
    }
    return total;
}

void GroupNode::sample(Duration elapsed) const {
    for (std::size_t index = 0; index < children_.size(); ++index) {
        children_[index].sample(elapsed - offsets_[index]);
    }
}

RepeatNode::RepeatNode(Animation child) : child_(std::move(child)), period_(child_.duration()) {}

Duration RepeatNode::duration() const noexcept {
    return child_.isEmpty() || !(period_.count() > 0) ? Duration{0} : Duration::max();
}

std::size_t RepeatNode::leafCount() const noexcept {
    return child_.leafCount();
}

void RepeatNode::sample(Duration elapsed) const {
    const double period = durationToSeconds(period_);
    if (!(period > 0.0)) {
        child_.sample(elapsed);
        return;
    }
    // `fmod` 对负数返回负余数，补一个周期回到 [0, period)。
    double local = std::fmod(durationToSeconds(elapsed), period);
    if (local < 0.0) {
        local += period;
    }
    child_.sample(secondsToDuration(local));
}

} // namespace detail

std::size_t Animation::leafCount() const noexcept {
    return node_ != nullptr ? node_->leafCount() : 0;
}

Duration Animation::duration() const noexcept {
    return node_ != nullptr ? node_->duration() : Duration{0};
}

bool Animation::finished(Duration elapsed) const noexcept {
    const Duration span = duration();
    if (span == Duration::max()) {
        return false;
    }
    return elapsed >= span;
}

void Animation::sample(Duration elapsed) const {
    if (node_ != nullptr) {
        node_->sample(elapsed);
    }
}

Animation Animation::parallel(std::vector<Animation> children) {
    if (allEmpty(children)) {
        return Animation{};
    }
    std::vector<Duration> offsets(children.size(), Duration{0});
    return Animation{std::make_shared<detail::GroupNode>(std::move(children), std::move(offsets))};
}

Animation Animation::sequence(std::vector<Animation> children) {
    if (allEmpty(children)) {
        return Animation{};
    }
    std::vector<Duration> offsets;
    offsets.reserve(children.size());
    Duration cursor{0};
    for (const Animation& child : children) {
        offsets.push_back(cursor);
        cursor = saturatedAdd(cursor, child.duration());
    }
    return Animation{std::make_shared<detail::GroupNode>(std::move(children), std::move(offsets))};
}

Animation Animation::stagger(Duration interval, std::vector<Animation> children) {
    if (allEmpty(children)) {
        return Animation{};
    }
    if (interval.count() < 0) {
        interval = Duration{0};
    }
    std::vector<Duration> offsets;
    offsets.reserve(children.size());
    for (std::size_t index = 0; index < children.size(); ++index) {
        offsets.push_back(
            saturatedMultiply(interval, static_cast<std::int64_t>(index)));
    }
    return Animation{std::make_shared<detail::GroupNode>(std::move(children), std::move(offsets))};
}

Animation Animation::forever() const {
    if (node_ == nullptr) {
        return Animation{};
    }
    return Animation{std::make_shared<detail::RepeatNode>(*this)};
}

Animation animate(Timeline timeline, Easing easing, std::function<void(float)> apply) {
    return Animation{std::make_shared<detail::LeafNode>(timeline, easing, std::move(apply))};
}

} // namespace jewel::anim
