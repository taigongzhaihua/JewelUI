#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <chrono>
#include <cstdint>
#include <mutex>

#include <jewel/core/export.hpp>

namespace jewel {

using FrameTimePoint = std::chrono::steady_clock::time_point;
using FrameDuration = std::chrono::steady_clock::duration;

struct FrameTime {
    std::uint64_t frameIndex = 0;
    FrameTimePoint presentationTime{};
    FrameDuration delta{};
};

/// Monotonic frame pacing shared by the UI and render threads.
///
/// The render thread calls tick() once per presented frame; both threads read
/// the same FrameTime so animations sample one time base.
class JEWEL_API FrameClock {
public:
    FrameClock() noexcept = default;

    /// The single monotonic time base used across threads.
    static FrameTimePoint now() noexcept { return std::chrono::steady_clock::now(); }

    FrameTime tick(FrameTimePoint presentationTime) noexcept;
    FrameTime tick() noexcept { return tick(now()); }

    FrameTime current() const noexcept;
    std::uint64_t frameIndex() const noexcept;

    /// Frames per second implied by the last delta; 0 before the second frame.
    double instantaneousFrameRate() const noexcept;

    void reset() noexcept;

private:
    mutable std::mutex mutex_;
    FrameTime current_{};
};

} // namespace jewel
