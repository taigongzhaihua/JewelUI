#include <jewel/core/frame_clock.hpp>

namespace jewel {

FrameTime FrameClock::tick(FrameTimePoint presentationTime) noexcept {
    const std::lock_guard<std::mutex> lock(mutex_);

    FrameTime next;
    next.frameIndex = current_.frameIndex + 1;
    next.presentationTime = presentationTime;
    if (current_.frameIndex != 0) {
        next.delta = presentationTime - current_.presentationTime;
        if (next.delta < FrameDuration::zero()) {
            next.delta = FrameDuration::zero();
        }
    }
    current_ = next;
    return next;
}

FrameTime FrameClock::current() const noexcept {
    const std::lock_guard<std::mutex> lock(mutex_);
    return current_;
}

std::uint64_t FrameClock::frameIndex() const noexcept {
    const std::lock_guard<std::mutex> lock(mutex_);
    return current_.frameIndex;
}

double FrameClock::instantaneousFrameRate() const noexcept {
    const std::lock_guard<std::mutex> lock(mutex_);
    if (current_.delta <= FrameDuration::zero()) {
        return 0.0;
    }
    const std::chrono::duration<double> seconds = current_.delta;
    return seconds.count() > 0.0 ? 1.0 / seconds.count() : 0.0;
}

void FrameClock::reset() noexcept {
    const std::lock_guard<std::mutex> lock(mutex_);
    current_ = FrameTime{};
}

} // namespace jewel
