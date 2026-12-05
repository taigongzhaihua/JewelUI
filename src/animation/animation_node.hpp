#pragma once

/// @file
/// @brief 内部：动画时间树的节点类型。
///
/// 叶子记住时间线、缓动与进度回调；组只负责把时间分给子节点。节点在构造期分配、之后
/// 不可变，采样只做虚调用与回调，不分配内存。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <cstddef>
#include <functional>
#include <vector>

#include <jewel/animation/channel.hpp>
#include <jewel/animation/easing.hpp>
#include <jewel/animation/group.hpp>
#include <jewel/animation/timeline.hpp>

namespace jewel::anim::detail {

/// @brief 时间树节点。
struct AnimationNode {
    /// @brief 析构。
    virtual ~AnimationNode() = default;

    /// @brief 从自身起点到活动期结束的跨度。
    /// @return 跨度；循环节点返回 `Duration::max()`。
    virtual Duration duration() const noexcept = 0;

    /// @brief 叶子数量。
    /// @return 直接与间接叶子总数。
    virtual std::size_t leafCount() const noexcept = 0;

    /// @brief 采样。
    /// @param[in] elapsed 相对自身起点的时间，可以为负。
    virtual void sample(Duration elapsed) const = 0;

    /// @brief 采样并强制落值：忽略叶子的填充设置，把进度写下去。
    ///
    /// 播放句柄在动画结束时用它把目标精确推到终点；尚未开始的叶子仍然不动。
    /// @param[in] elapsed 相对自身起点的时间。
    virtual void sampleFinal(Duration elapsed) const = 0;

    /// @brief 回退：把动画开始前的取值写回目标。
    virtual void restore() const = 0;

    /// @brief 收集本次动画涉及的通道。
    /// @param[in,out] out 追加目标；叶子的通道重复添加。
    virtual void collectChannels(std::vector<ChannelId>& out) const = 0;
};

/// @brief 叶子：时间线 + 缓动 + 进度回调。
class LeafNode final : public AnimationNode {
public:
    /// @brief 构造叶子。
    /// @param timeline 时间线。
    /// @param easing 缓动曲线。
    /// @param apply 进度回调。
    /// @param restore 回退回调。
    /// @param channel 通道身份。
    LeafNode(Timeline timeline, Easing easing, std::function<void(float)> apply,
             std::function<void()> restore, ChannelId channel);

    /// @brief 跨度：起点延迟加全部迭代。
    /// @return 跨度。
    Duration duration() const noexcept override { return timeline_.totalDuration(); }

    /// @brief 叶子数量。
    /// @return 恒为 1。
    std::size_t leafCount() const noexcept override { return 1; }

    /// @brief 采样并把进度交给回调。
    ///
    /// 时间线判定为填充（`TimelineSample::apply`）时才回调，因此“不填充”的时间线在活动期
    /// 之外不写目标。
    /// @param[in] elapsed 相对自身起点的时间。
    void sample(Duration elapsed) const override;

    /// @brief 采样并强制落值。
    ///
    /// 忽略时间线的填充判断；时间线仍处于起点之前时不写目标。
    /// @param[in] elapsed 相对自身起点的时间。
    void sampleFinal(Duration elapsed) const override;

    /// @brief 回退到动画开始前的取值。
    void restore() const override;

    /// @brief 收集通道。
    /// @param[in,out] out 可行的通道非空时追加一次。
    void collectChannels(std::vector<ChannelId>& out) const override;

private:
    Timeline timeline_;
    Easing easing_;
    std::function<void(float)> apply_;
    std::function<void()> restore_;
    ChannelId channel_;
};

/// @brief 组：每个子节点带一个起点偏移。
class GroupNode final : public AnimationNode {
public:
    /// @brief 构造组。
    ///
    /// `offsets` 与 `children` 必须等长；长度不一致时按较短的一方截断。
    /// @param children 子动画。
    /// @param offsets 子动画的起点偏移。
    GroupNode(std::vector<Animation> children, std::vector<Duration> offsets);

    /// @brief 跨度：各子节点偏移加跨度之后的最大值。
    /// @return 跨度；空组为零。
    Duration duration() const noexcept override { return duration_; }

    /// @brief 叶子数量。
    /// @return 子节点叶子数量之和。
    std::size_t leafCount() const noexcept override;

    /// @brief 采样：把 `elapsed` 减去偏移后交给每个子节点。
    /// @param[in] elapsed 相对组起点的时间。
    void sample(Duration elapsed) const override;

    /// @brief 采样并强制落值：转给每个子节点。
    /// @param[in] elapsed 相对组起点的时间。
    void sampleFinal(Duration elapsed) const override;

    /// @brief 回退：让每个子节点回退。
    void restore() const override;

    /// @brief 收集各子节点的通道。
    /// @param[in,out] out 追加目标。
    void collectChannels(std::vector<ChannelId>& out) const override;

private:
    std::vector<Animation> children_;
    std::vector<Duration> offsets_;
    Duration duration_{};
};

/// @brief 循环：把子动画按整段周期反复播放。
class RepeatNode final : public AnimationNode {
public:
    /// @brief 构造循环节点。
    ///
    /// 周期为子动画的跨度；周期为零时退化成只采样一次。
    /// @param child 子动画。
    explicit RepeatNode(Animation child);

    /// @brief 跨度。
    /// @return 恒为 `Duration::max()`（除非子动画为空）。
    Duration duration() const noexcept override;

    /// @brief 叶子数量。
    /// @return 子动画的叶子数量。
    std::size_t leafCount() const noexcept override;

    /// @brief 采样：把时间折回到一个周期之内。
    /// @param[in] elapsed 相对循环起点的时间。
    void sample(Duration elapsed) const override;

    /// @brief 采样并强制落值：折回一个周期后转给子动画。
    /// @param[in] elapsed 相对循环起点的时间。
    void sampleFinal(Duration elapsed) const override;

    /// @brief 回退：让子动画回退。
    void restore() const override;

    /// @brief 收集子动画的通道。
    /// @param[in,out] out 追加目标。
    void collectChannels(std::vector<ChannelId>& out) const override;

private:
    Animation child_;
    Duration period_{};
};

} // namespace jewel::anim::detail
