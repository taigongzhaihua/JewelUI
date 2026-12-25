#pragma once

/// @file
/// @brief 滚动视口的正文容器 `ScrollContentPresenter`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/animation_handle.hpp>
#include <jewel/core/export.hpp>
#include <jewel/core/geometry.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <cstdint>

namespace jewel {

/// @brief 滚动视口的正文容器：偏移的唯一持有者。
///
/// 它自己的边界就是视口：内容按 `-scrollOffset()` 摆在里面，多出来的部分被
/// `clipToBounds()` 同时挡在绘制和命中之外。因此滚动条只要画在它旁边，就不会被溢出的
/// 内容盖住，也不需要额外的裁剪 API。
///
/// @par 偏移是核心状态
/// `scrollTo()`/`scrollBy()` 写入的偏移会被夹到 `[0, extent - viewport]`，然后
/// `invalidateArrange()`：内容要挪位置，这是一次排列变化，不是重绘。
///
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API ScrollContentPresenter : public ContentControl {
public:
    /// @brief 构造正文容器，两个轴都可滚。
    ScrollContentPresenter();

    /// @brief 在指定调度器上构造正文容器。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit ScrollContentPresenter(Dispatcher& dispatcher);

    /// @brief 销毁正文容器。
    ~ScrollContentPresenter() override;

    /// @brief 该类型的运行时标识。
    /// @return `ScrollContentPresenter` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<ScrollContentPresenter>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(ScrollContentPresenter)

    /// @brief 把视图移动到指定偏移。
    ///
    /// 偏移量夹在可滚范围内：调用方无法滚过内容边界。
    /// @param offset 目标偏移，单位 DIP，原点在内容左上角。
    void scrollTo(Point offset);

    /// @brief 把视图平滑地移到指定偏移。
    ///
    /// 动画是框架能力，不归设计包：偏移按指数跟随逼近目标，时间常数取自主题的
    /// `StandardDecelerate` 动效 token（关掉动效时直接落位）。跟随只更新目标，不会让正在
    /// 走的滚动重新起步，因此连续输入是匀速的，不会一顿一顿。
    /// @param offset 目标偏移，单位 DIP，原点在内容左上角。
    void animateOffsetTo(Point offset);

    /// @brief 在当前平滑滚动目标上累加增量。
    ///
    /// 以"正在去的目标"为基准累加，而不是以画面上的偏移：连续滚动时前一次的余量不会丢。
    /// @param delta 增量，单位 DIP。
    void animateScrollBy(Point delta);

    /// @brief 平滑滚动正在去的目标偏移。
    /// @return 目标偏移，单位 DIP；没有在滚动时等于当前偏移。
    Point scrollTarget() const noexcept { return target_; }

    /// @brief 停下正在播的偏移动画，停在当前位置（不回弹）。
    void stopOffsetAnimation();

    /// @brief 是否正在平滑滚动。
    /// @return 偏移动画正在播放时为 `true`。
    bool isOffsetAnimating() const noexcept { return offsetAnimation_.isRunning(); }

    /// @brief 在当前偏移上累加增量。
    /// @param delta 增量，单位 DIP。
    void scrollBy(Point delta);

    /// @brief 当前滚动偏移。
    /// @return 偏移量，单位 DIP。
    Point scrollOffset() const noexcept { return animatedOffset_.get(); }

    /// @brief 内容期望的尺寸。
    /// @return 尺寸，单位 DIP。
    Size scrollExtent() const noexcept { return extent_; }

    /// @brief 可见区域。
    /// @return 尺寸，单位 DIP；排列后才有值。
    Size viewport() const noexcept { return viewport_; }

    /// @brief 上一次测量是否把某个可滚轴当成了无界约束。
    ///
    /// `ScrollViewer` 被放进按无界主轴测量的父控件（典型是 `Column`/`Row`）时，它会
    /// 长到内容那么大，于是既滚不动，也没有真正的可见窗口。虚拟化内容据此判断"这个
    /// 视口不能用来算窗口"，而不是拿一个被内容撑出来的天文数字去算。
    /// @return 有可滚轴收到无界约束时为 `true`。
    bool isScrollUnbounded() const noexcept { return scrollUnbounded_; }

    /// @brief 设置垂直轴是否可滚。
    ///
    /// 不可滚的轴按视口测量内容，偏移固定为 0。
    /// @param value `true` 表示可滚。
    /// @return 自身引用，便于链式调用。
    ScrollContentPresenter& verticalScrollable(bool value);

    /// @brief 设置水平轴是否可滚。
    /// @param value `true` 表示可滚。
    /// @return 自身引用，便于链式调用。
    ScrollContentPresenter& horizontalScrollable(bool value);

    /// @brief 垂直轴是否可滚。
    /// @return 可滚时为 `true`。
    bool verticalScrollable() const noexcept { return verticalScrollable_; }

    /// @brief 水平轴是否可滚。
    /// @return 可滚时为 `true`。
    bool horizontalScrollable() const noexcept { return horizontalScrollable_; }

    /// @brief 把偏移夹到可滚范围。
    ///
    /// 宿主用它预判一次滚动有没有效果（例如平滑滚动的目标是否已经到位）。
    /// @param offset 目标偏移，单位 DIP。
    /// @return 夹取后的偏移。
    Point clampOffset(Point offset) const;

private:
    void writeVerticalScrollable(bool value);
    void writeHorizontalScrollable(bool value);
    bool verticalScrollableValue() const noexcept { return verticalScrollable_; }
    bool horizontalScrollableValue() const noexcept { return horizontalScrollable_; }

public:
    /// @brief 属性标识：垂直轴是否可滚。
    static inline const PropertyDescriptor<bool> VerticalScrollableProperty =
        detail::makeProperty<bool, ScrollContentPresenter,
                             &ScrollContentPresenter::writeVerticalScrollable,
                             &ScrollContentPresenter::verticalScrollableValue>(
            "ScrollContentPresenter.VerticalScrollable", Invalidation::Measure);
    /// @brief 属性标识：水平轴是否可滚。
    static inline const PropertyDescriptor<bool> HorizontalScrollableProperty =
        detail::makeProperty<bool, ScrollContentPresenter,
                             &ScrollContentPresenter::writeHorizontalScrollable,
                             &ScrollContentPresenter::horizontalScrollableValue>(
            "ScrollContentPresenter.HorizontalScrollable", Invalidation::Measure);

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
    /// @brief 内容变化后把已构建的控件挂成子节点。
    ///
    /// 控件通道的内容没有元素可协调，必须由持有者自己挂上，否则它永远不会参与布局。
    void onContentChanged() override;

private:
    // 偏移的存储接上"变了就重排"；构造路径共用。
    void bindOffsetStorage();
    // 每帧把偏移拉向平滑滚动目标（指数跟随）。
    void stepFollow();
    // 按当前内容与视口夹取偏移。
    Point clamped(Point offset) const;
    // 应用夹取后的偏移；变化时返回 `true`。
    bool applyOffset(Point value);
    // 告诉内容"可见窗口变了"（偏移或视口尺寸）。
    void notifyViewportChanged();

    // 偏移既是状态也是动画目标：动画直接写这块存储，写入即失效排列。
    anim::AnimatedValue<Point> animatedOffset_{Point{}};
    // 平滑滚动：一个只负责"每帧拉一把"的跟随动画，目标由输入累加。
    anim::AnimationHandle offsetAnimation_;
    Point target_{};
    double followTauSeconds_ = 0.0;
    // 跟随动画上一帧的位置（秒），用来算真实经过的时间。
    double followElapsed_ = 0.0;
    // 最近一次测量/排列的产出，供宿主读取。
    Size extent_;
    Size viewport_;
    // 测量时用来限制自己尺寸的上限（可能是借来的、也可能还是无界的）。
    Size measuredBound_;
    // 上一趟排列给出的盒子。父控件按无界测量子控件时，这仍是唯一可信的"我能有多大"。
    Size arrangedBox_;
    // 上一次通过 `notifyViewportChanged()` 通知过的视口尺寸。
    Size notifiedViewport_;
    // 无界约束下能借到的滚动窗口尺寸（祖先正文容器的视口，退到根控件的边界）。
    Size borrowedViewport() const;
    // 上一次测量时，某个可滚轴收到的是无界约束：这样的视口没有可见窗口可言。
    bool scrollUnbounded_ = false;
    bool verticalScrollable_ = true;
    bool horizontalScrollable_ = true;
};

} // namespace jewel
