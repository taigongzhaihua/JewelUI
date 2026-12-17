#pragma once

/// @file
/// @brief UI 线程与渲染线程共享的单调帧时钟。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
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

/// @brief 单调时钟的时间点。
using FrameTimePoint = std::chrono::steady_clock::time_point;

/// @brief 单调时钟的时长。
using FrameDuration = std::chrono::steady_clock::duration;

/// @brief 一帧的时间快照。
struct FrameTime {
    std::uint64_t frameIndex = 0;              ///< 尚未推进时为 0，首帧为 1。
    FrameTimePoint presentationTime{};         ///< 帧呈现时间点。
    FrameDuration delta{};                     ///< 与上一帧的间隔；首帧为 0。
};

/// @brief UI 线程与渲染线程共享的单调帧时钟。
///
/// 渲染线程每呈现一帧调用一次 `tick()`；两个线程读取同一个 `FrameTime`，
/// 动画因此采样同一时间基准。
///
/// @par 线程安全
/// 所有成员线程安全；内部互斥保护当前快照。
class JEWEL_API FrameClock {
public:
    /// @brief 构造未启动的时钟。
    FrameClock() noexcept = default;

    /// @brief 跨线程共享的单调时间基准。
    /// @return 当前单调时间点。
    static FrameTimePoint now() noexcept { return std::chrono::steady_clock::now(); }

    /// @brief 推进一帧。
    /// @param[in] presentationTime 本帧的呈现时间点。
    /// @return 推进后的帧快照。若时间倒退，间隔按零处理，但保留传入的时间点。
    FrameTime tick(FrameTimePoint presentationTime) noexcept;

    /// @brief 以当前时间推进一帧。
    /// @return 推进后的帧快照。
    FrameTime tick() noexcept { return tick(now()); }

    /// @brief 读取当前帧快照。
    /// @return 最近一次 `tick()` 的结果；尚未推进时为零值。
    FrameTime current() const noexcept;

    /// @brief 读取当前帧序号。
    /// @return 已呈现的帧序号。
    std::uint64_t frameIndex() const noexcept;

    /// @brief 由最近一帧间隔换算的瞬时帧率。
    /// @return 帧率；第二帧之前返回 0。
    double instantaneousFrameRate() const noexcept;

    /// @brief 复位时钟与帧序号。
    void reset() noexcept;

private:
    mutable std::mutex mutex_;
    FrameTime current_{};
};

} // namespace jewel
