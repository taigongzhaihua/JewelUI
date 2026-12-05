#pragma once

/// @file
/// @brief 动画组合 `Animation`：把时间上互不相同的若干通道合成一个可播放的整体。
///
/// `Animation` 是一棵时间树：叶子记住时间线、缓动与“进度写到哪里”，组只负责把时间分给
/// 子节点。采样是纯函数且不分配内存，同一时间点永远得到同一结果，因此 UI 线程与渲染线程
/// 可以用同一个 `elapsed` 各自采样。

// MSVC 未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstddef>
#include <functional>
#include <memory>
#include <utility>
#include <vector>
#include <jewel/animation/channel.hpp>
#include <jewel/animation/easing.hpp>
#include <jewel/animation/keyframes.hpp>
#include <jewel/animation/timeline.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/core/export.hpp>

namespace jewel::anim {

namespace detail {

/// @brief 内部：时间树节点。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。
struct AnimationNode;

} // namespace detail

/// @brief 一段可播放的动画。
///
/// 通过 `animate()` 构造叶子，再用 `parallel()`/`sequence()`/`stagger()` 组合；空动画没有
/// 叶子，时长为零，采样无副作用。
///
/// @par 线程安全
/// 构造完成后不可变，可跨线程采样；构造方负责在此之前完成全部写入。
/// @par 生命周期
/// 拷贝即共享同一棵时间树，叶子的回调也只有一份。
class JEWEL_API Animation {
public:
    /// @brief 构造空动画。
    Animation() noexcept = default;

    /// @brief 是否没有任何叶子。
    /// @return 空动画为 `true`。
    bool isEmpty() const noexcept { return node_ == nullptr; }

    /// @brief 叶子数量。
    /// @return 直接与间接叶子的总数；空动画为 0。
    std::size_t leafCount() const noexcept;

    /// @brief 从自身起点到活动期结束的跨度。
    ///
    /// 已经包含叶子的起点延迟；循环动画返回 `Duration::max()`。
    /// @return 跨度。
    Duration duration() const noexcept;

    /// @brief 是否已经走完全部时间。
    /// @param[in] elapsed 从播放开始算起的时间。
    /// @return 循环动画永远为 `false`；其余在 `elapsed` 到达 `duration()` 时为 `true`。
    bool finished(Duration elapsed) const noexcept;

    /// @brief 采样：把每个叶子的进度交给它的回调。
    ///
    /// 只看时间不看历史，因此可以重复调用、可以任意跳转；不分配内存。
    /// @param[in] elapsed 从播放开始算起的时间，可以为负（表示尚未开始）。
    void sample(Duration elapsed) const;

    /// @brief 采样并强制落值：忽略叶子的填充设置，把进度写下去。
    ///
    /// 播放句柄在动画结束时用它把目标精确推到终点；尚未开始的叶子仍然不动。
    /// @param[in] elapsed 相对自身起点的时间。
    void sampleFinal(Duration elapsed) const;

    /// @brief 回退：让每个叶子把动画开始前的取值写回目标。
    ///
    /// 没有记录起始值的叶子（例如直接给进度回调的叶子）什么也不做。播放句柄的
    /// `stop()` 用它实现"回到起始值"。
    void restore() const;

    /// @brief 本次动画涉及的通道。
    ///
    /// 供调度器判断"同一通道上的旧动画"；没有通道的叶子不参与。结果按叶子顺序，
    /// 可能含重复项。
    /// @return 通道列表；空动画返回空列表。
    std::vector<ChannelId> channels() const;

    /// @brief 把本次动画涉及的通道追加到已有列表。
    ///
    /// 组合树内部逐层传递时用它避免每层都分配一个新容器。
    /// @param[in,out] out 追加目标。
    void channels(std::vector<ChannelId>& out) const;

    /// @brief 并行组：子动画各自从自己的起点开始。
    /// @param children 子动画；空列表得到空动画。
    /// @return 组合后的动画。
    static Animation parallel(std::vector<Animation> children);

    /// @brief 串行组：子动画依次衔接，前一个结束后一个才开始。
    /// @param children 子动画；空列表得到空动画。
    /// @return 组合后的动画。
    static Animation sequence(std::vector<Animation> children);

    /// @brief 错峰组：第 i 个子动画延后 `interval * i`。
    /// @param interval 相邻两个子动画的起点间隔，负值按 0 处理。
    /// @param children 子动画；空列表得到空动画。
    /// @return 组合后的动画。
    static Animation stagger(Duration interval, std::vector<Animation> children);

    /// @brief 无条件循环自身。
    ///
    /// 循环周期是自身跨度；叶子的填充与方向在每一次循环里照常生效。
    /// @return 循环动画；空动画原样返回。
    Animation forever() const;

private:
    explicit Animation(std::shared_ptr<const detail::AnimationNode> node) noexcept
        : node_(std::move(node)) {}

    std::shared_ptr<const detail::AnimationNode> node_;

    friend Animation animate(Timeline timeline, Easing easing, std::function<void(float)> apply,
                             std::function<void()> restore, ChannelId channel);
};

/// @brief 用进度回调构造叶子动画。
///
/// 进度已经过缓动求值，回调只需把它落到目标上（`0` 是起点值，`1` 是终点值）。
/// @param timeline 时间线：延迟、时长、重复、方向与填充。
/// @param easing 缓动曲线。
/// @param apply 进度回调；为空时叶子存在但不产生任何写入。
/// @param restore 回退回调：把动画开始前的取值写回目标；为空表示不可回退。
/// @param channel 通道身份；空表示这个叶子不参与替换。
/// @return 叶子动画。
Animation animate(Timeline timeline, Easing easing, std::function<void(float)> apply,
                  std::function<void()> restore = {}, ChannelId channel = {});

/// @brief 把值级时间函数接到写值回调上。
///
/// 时间函数（`Tween`/`Keyframes`）自己带缓动，因此叶子按线性进度把 `valueAt()` 的结果交给
/// 回调，不会二次求值。
/// @tparam Sampler 值级时间函数类型，需提供 `value_type`、`timeline()` 与 `valueAt()`。
/// @param[in] sampler 时间函数。
/// @param[in] sink 写值回调；为空时叶子存在但不产生任何写入。
/// @param[in] restore 回退回调；为空表示不可回退。
/// @param[in] channel 通道身份；空表示这个叶子不参与替换。
/// @return 叶子动画。
template <class Sampler>
Animation animate(const Sampler& sampler,
                  std::function<void(const typename Sampler::value_type&)> sink,
                  std::function<void()> restore = {}, ChannelId channel = {}) {
    using value_type = typename Sampler::value_type;
    const Sampler copy = sampler;
    return animate(
        sampler.timeline(), Easing{},
        [copy, sink = std::move(sink)](float progress) {
            if (sink) {
                sink(copy.valueAt(progress));
            }
        },
        std::move(restore), channel);
}

/// @brief 并行组合。
/// @tparam A 动画类型，需可转换为 `Animation`。
/// @param[in] animations 子动画。
/// @return 组合后的动画。
template <class... A>
Animation parallel(A&&... animations) {
    return Animation::parallel({Animation(std::forward<A>(animations))...});
}

/// @brief 串行组合。
/// @tparam A 动画类型，需可转换为 `Animation`。
/// @param[in] animations 子动画。
/// @return 组合后的动画。
template <class... A>
Animation sequence(A&&... animations) {
    return Animation::sequence({Animation(std::forward<A>(animations))...});
}

/// @brief 错峰组合。
/// @tparam A 动画类型，需可转换为 `Animation`。
/// @param[in] interval 相邻两个子动画的起点间隔。
/// @param[in] animations 子动画。
/// @return 组合后的动画。
template <class... A>
Animation stagger(Duration interval, A&&... animations) {
    return Animation::stagger(interval, {Animation(std::forward<A>(animations))...});
}

/// @brief 无条件循环。
/// @param[in] animation 待循环的动画。
/// @return 循环动画。
inline Animation forever(const Animation& animation) { return animation.forever(); }

} // namespace jewel::anim
