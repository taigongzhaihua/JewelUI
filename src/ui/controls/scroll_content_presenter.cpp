#include <jewel/ui/controls/scroll_content_presenter.hpp>

#include <jewel/animation/group.hpp>
#include <jewel/animation/timeline.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <utility>

#include "ui/controls/panel_support.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {

namespace {

constexpr float kUnbounded = std::numeric_limits<float>::infinity();

} // namespace

ScrollContentPresenter::ScrollContentPresenter() {
    clipToBounds(true);
    bindOffsetStorage();
}

ScrollContentPresenter::ScrollContentPresenter(Dispatcher& dispatcher) : ContentControl(dispatcher) {
    clipToBounds(true);
    bindOffsetStorage();
}

ScrollContentPresenter::~ScrollContentPresenter() = default;

void ScrollContentPresenter::bindOffsetStorage() {
    // 偏移只挪内容的位置，不动任何尺寸：这是一次排列变化，不是重绘。
    animatedOffset_.onChanged([this] { invalidateArrange(); });
}

void ScrollContentPresenter::onContentChanged() {
    const Ref<Widget>& view = contentView();
    setChildren(view != nullptr ? std::vector<Ref<Widget>>{view} : std::vector<Ref<Widget>>{});
}

ScrollContentPresenter& ScrollContentPresenter::verticalScrollable(bool value) {
    if (verticalScrollable_ == value) {
        return *this;
    }
    verticalScrollable_ = value;
    // 可滚轴按无界测量，切换后内容尺寸与视口都会变。
    invalidateMeasure();
    return *this;
}

ScrollContentPresenter& ScrollContentPresenter::horizontalScrollable(bool value) {
    if (horizontalScrollable_ == value) {
        return *this;
    }
    horizontalScrollable_ = value;
    invalidateMeasure();
    return *this;
}

void ScrollContentPresenter::writeVerticalScrollable(bool value) { verticalScrollable(value); }

void ScrollContentPresenter::writeHorizontalScrollable(bool value) { horizontalScrollable(value); }

Point ScrollContentPresenter::clamped(Point offset) const {
    // 不可滚的轴钉死在 0：内容按视口测量，本来也没有可滚的余量。
    const float maxX =
        horizontalScrollable_ ? (std::max)(extent_.width - viewport_.width, 0.0f) : 0.0f;
    const float maxY =
        verticalScrollable_ ? (std::max)(extent_.height - viewport_.height, 0.0f) : 0.0f;
    return Point{std::clamp(offset.x, 0.0f, maxX), std::clamp(offset.y, 0.0f, maxY)};
}

Point ScrollContentPresenter::clampOffset(Point offset) const {
    return clamped(offset);
}

bool ScrollContentPresenter::applyOffset(Point value) {
    const Point next = clamped(value);
    if (next == animatedOffset_.get()) {
        return false;
    }
    // 写入即请求重新排列（见 `bindOffsetStorage()`）：内容要挪位置。
    animatedOffset_.set(next);
    // 可见窗口跟着动了：虚拟化内容要重新决定实例化哪一段条目。
    notifyViewportChanged();
    return true;
}

void ScrollContentPresenter::notifyViewportChanged() {
    for (const Ref<Widget>& child : children()) {
        if (child != nullptr) {
            detail::WidgetAccess::notifyViewportChanged(*child);
        }
    }
}

void ScrollContentPresenter::scrollTo(Point offset) {
    // 拖滑块这类 1:1 跟手的写入口：先打断在播的动画，否则两者会抢同一个偏移。
    stopOffsetAnimation();
    applyOffset(offset);
}

void ScrollContentPresenter::animateOffsetTo(Point offset) {
    target_ = clamped(offset);
    if (target_ == animatedOffset_.get()) {
        // 已经到目标：没有要追的东西，别留着跟随时钟白跑帧。
        stopOffsetAnimation();
        return;
    }
    if (offsetAnimation_.isRunning()) {
        // 正在追：只换目标，速度不断。连续滚动因此是匀速的，不会每来一格就重新起步。
        return;
    }
    const detail::AnimMotion motion =
        detail::motionOf(theme(), style::MotionToken::StandardDecelerate);
    if (motion.duration <= anim::Duration::zero() || animationScheduler() == nullptr) {
        // 主题关掉了动效，或者控件还没挂进窗口：直接落位，与即时滚动一致。
        applyOffset(target_);
        stopOffsetAnimation();
        return;
    }
    // 时间常数取动效 token 的三分之一：三个常数之后只剩不到 5%，观感与减速曲线一致。
    followTauSeconds_ = std::chrono::duration<double>(motion.duration).count() / 3.0;
    // 先把旧句柄放掉再起新的：`animate()` 会在内部立刻采样一次，那时若还挂着旧句柄，
    // `stepFollow()` 读到的就是旧的播放位置，一次采样就能把偏移甩到目标上（跳变）。
    offsetAnimation_ = anim::AnimationHandle{};
    followElapsed_ = 0.0;
    // 跟随动画只借用帧节拍：真正的位移在 `stepFollow()` 里按经过的时间算，与进度本身无关。
    // 它必须一直播下去（直到吸附目标），所以用播放选项的无限重复，而不是时间线自己的循环。
    const anim::Timeline tick{.duration = std::chrono::seconds(1)};
    anim::AnimationOptions follow;
    follow.repeat = anim::Repeat::forever();
    offsetAnimation_ =
        animate(anim::animate(tick, anim::Linear, [this](float) { stepFollow(); }), follow);
}

void ScrollContentPresenter::animateScrollBy(Point delta) {
    const Point base = offsetAnimation_.isRunning() ? target_ : animatedOffset_.get();
    animateOffsetTo(Point{base.x + delta.x, base.y + delta.y});
}

void ScrollContentPresenter::stepFollow() {
    // 经过的时间取自跟随动画自己的位置：`currentTime()` 是周期内的位置，
    // `currentIteration()` 补上已经走过的周期，两者相加就是从起点算起的单调时间。它随动画
    // 时钟走，所以测试只推进调度器就能看到位移，也不必担心帧间隔抖动。
    constexpr double kTickPeriodSeconds = 1.0;
    const double within = std::chrono::duration<double>(offsetAnimation_.currentTime()).count();
    const double elapsed =
        static_cast<double>(offsetAnimation_.currentIteration()) * kTickPeriodSeconds + within;
    const double seconds = (std::max)(elapsed - followElapsed_, 0.0);
    followElapsed_ = elapsed;
    const Point current = animatedOffset_.get();
    // 指数跟随：位移只取决于经过的时间，所以帧间隔抖动不会改变速度，重定目标也不会把
    // 速度打回零——这正是连续滚动不"一顿一顿"的原因。
    const double alpha = seconds > 0.0 ? 1.0 - std::exp(-seconds / followTauSeconds_) : 0.0;
    const float step = static_cast<float>(alpha);
    const Point next{current.x + (target_.x - current.x) * step,
                     current.y + (target_.y - current.y) * step};
    // 收尾：剩下不到半个像素就吸附到目标，然后停掉跟随时钟（否则它会一直请求帧）。
    if (std::abs(target_.x - next.x) < 0.5f && std::abs(target_.y - next.y) < 0.5f) {
        applyOffset(target_);
        stopOffsetAnimation();
        return;
    }
    applyOffset(next);
}

void ScrollContentPresenter::stopOffsetAnimation() {
    // 打断但不回弹：停在当前取值。
    target_ = animatedOffset_.get();
    offsetAnimation_.cancel();
    followElapsed_ = 0.0;
}

void ScrollContentPresenter::scrollBy(Point delta) {
    const Point current = animatedOffset_.get();
    applyOffset(Point{current.x + delta.x, current.y + delta.y});
}

Size ScrollContentPresenter::borrowedViewport() const {
    // 被放进无界约束里（`Column`/`Row` 拿无界主轴测量子控件）时，自己要有个上限，
    // 否则会长成"内容那么大"：既滚不动，虚拟化内容也没有可见窗口可用。
    // 借的顺序：最近的祖先滚动视口的尺寸（= 一屏）→ 根控件的边界（= 客户区）。
    for (const Widget* node = parent(); node != nullptr; node = node->parent()) {
        if (const auto* presenter = dynamic_cast<const ScrollContentPresenter*>(node);
            presenter != nullptr) {
            const Size viewport = presenter->viewport();
            if (viewport.width > 0.0f && viewport.height > 0.0f) {
                return viewport;
            }
        }
    }
    const Widget* root = this;
    while (root->parent() != nullptr) {
        root = root->parent();
    }
    const Rect bounds = root->layoutBounds();
    if (bounds.width > 0.0f && bounds.height > 0.0f) {
        return Size{bounds.width, bounds.height};
    }
    return Size{kUnbounded, kUnbounded};
}

Size ScrollContentPresenter::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    // 可滚的轴必须无界测量，否则内容会被视口尺寸压扁，也就永远不会溢出。
    const Size limit{horizontalScrollable_ ? kUnbounded : inner.width,
                     verticalScrollable_ ? kUnbounded : inner.height};
    // 每一轴的上限按可信度取：父给的约束 → 上一趟排列的盒子（只有比内容窄时才说明"我被
    // 限制过"，否则它只表示"我当时长成了内容那么大"）→ 借来的一屏。
    const Size borrowed = borrowedViewport();
    const auto boundOf = [](float inner, float box, float extent, float borrow) {
        if (std::isfinite(inner)) {
            return inner;
        }
        if (box > 0.0f && box < extent) {
            return box;
        }
        return borrow;
    };
    const Size bound{boundOf(inner.width, arrangedBox_.width, extent_.width, borrowed.width),
                     boundOf(inner.height, arrangedBox_.height, extent_.height, borrowed.height)};
    measuredBound_ = bound;
    // 借都借不到：这个可滚轴没有解，虚拟化内容据此退化（并提醒一次）。
    scrollUnbounded_ = (horizontalScrollable_ && !std::isfinite(bound.width)) ||
                       (verticalScrollable_ && !std::isfinite(bound.height));
    // 视口在测量阶段就更新：内容的 `measure()` 要用它决定实例化哪些行（虚拟化面板）。
    // 等到 `arrange()` 才更新的话，内容永远慢一帧——滚动时看得见的就是上一帧的窗口。
    if (std::isfinite(bound.width)) {
        viewport_.width = bound.width;
    }
    if (std::isfinite(bound.height)) {
        viewport_.height = bound.height;
    }
    Size extent;
    for (const Ref<Widget>& child : children()) {
        const Size outer = detail::measureWidget(*child, limit);
        extent.width = (std::max)(extent.width, detail::finiteExtent(outer.width));
        extent.height = (std::max)(extent.height, detail::finiteExtent(outer.height));
    }
    extent_ = extent;
    // 自己占的地方不超过上限：内容再大也只是滚出去。内容比上限矮时，视口就是内容那么高
    // （不会留一条空白），因此把最终尺寸写回 `viewport_`。
    const Size desired{horizontalScrollable_
                           ? (std::isfinite(bound.width)
                                  ? (std::min)(extent.width, bound.width)
                                  : extent.width)
                           : extent.width,
                       verticalScrollable_
                           ? (std::isfinite(bound.height)
                                  ? (std::min)(extent.height, bound.height)
                                  : extent.height)
                           : extent.height};
    viewport_ = desired;
    return desired;
}

void ScrollContentPresenter::arrange(Rect finalRect) {
    (void)finalRect;
    // 自己的边界就是视口，`clipToBounds()` 用它挡绘制与命中。
    const Rect content = contentSlot();
    const Size previousViewport = notifiedViewport_;
    viewport_ = Size{content.width, content.height};
    arrangedBox_ = viewport_;
    const Size borrow = borrowedViewport();
    const bool canBorrow = (horizontalScrollable_ && !std::isfinite(measuredBound_.width) &&
                            std::isfinite(borrow.width)) ||
                           (verticalScrollable_ && !std::isfinite(measuredBound_.height) &&
                            std::isfinite(borrow.height));
    if (!isMeasureDirty() && canBorrow) {
        // 这一趟测量没有任何上限可用（无界约束，也还借不到窗口），于是把自己撑成了"内容
        // 那么大"。现在根控件有了边界、能借到一屏了：重测一次，视口才是"一屏"。测量结果
        // 会被缓存，不主动重测的话这个尺寸就再也纠正不过来。
        invalidateMeasure();
    }
    // 内容或视口变了，旧偏移可能已经越界（例如内容被删掉；动画中途也会落到这里）。
    applyOffset(animatedOffset_.get());
    if (viewport_.width != previousViewport.width || viewport_.height != previousViewport.height) {
        // 视口尺寸第一次量出来或跟着窗口变了：可见窗口跟着变，虚拟化内容据此重算窗口。
        // 比较的是"上一次通知过的视口"，因为 `measure()` 已经先把同一个尺寸写进
        // `viewport_` 了；直接比 `viewport_` 会让第一次通知永远发不出去。
        notifiedViewport_ = viewport_;
        notifyViewportChanged();
    }

    const Point offset = animatedOffset_.get();
    for (const Ref<Widget>& child : children()) {
        const Size outer = detail::outerSize(*child);
        const Size slot{(std::max)(outer.width, viewport_.width),
                        (std::max)(outer.height, viewport_.height)};
        detail::arrangeWidget(*child,
                              Rect{content.x - offset.x,
                                   content.y - offset.y,
                                   slot.width,
                                   slot.height});
    }
}

} // namespace jewel
