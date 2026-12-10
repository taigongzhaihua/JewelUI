#include <jewel/ui/controls/scroll_content_presenter.hpp>

#include <algorithm>
#include <limits>
#include <utility>

#include "ui/controls/panel_support.hpp"

namespace jewel {

namespace {

constexpr float kUnbounded = std::numeric_limits<float>::infinity();

} // namespace

ScrollContentPresenter::ScrollContentPresenter() {
    clipToBounds(true);
}

ScrollContentPresenter::ScrollContentPresenter(Dispatcher& dispatcher) : ContentControl(dispatcher) {
    clipToBounds(true);
}

ScrollContentPresenter::~ScrollContentPresenter() = default;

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
    if (next == offset_) {
        return false;
    }
    offset_ = next;
    // 偏移只挪内容的位置，不动任何尺寸：这是一次排列变化。
    invalidateArrange();
    return true;
}

void ScrollContentPresenter::scrollTo(Point offset) {
    applyOffset(offset);
}

void ScrollContentPresenter::scrollBy(Point delta) {
    applyOffset(Point{offset_.x + delta.x, offset_.y + delta.y});
}

Size ScrollContentPresenter::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    // 可滚的轴必须无界测量，否则内容会被视口尺寸压扁，也就永远不会溢出。
    const Size limit{horizontalScrollable_ ? kUnbounded : inner.width,
                     verticalScrollable_ ? kUnbounded : inner.height};
    Size extent;
    for (const Ref<Widget>& child : children()) {
        const Size outer = detail::measureWidget(*child, limit);
        extent.width = (std::max)(extent.width, detail::finiteExtent(outer.width));
        extent.height = (std::max)(extent.height, detail::finiteExtent(outer.height));
    }
    extent_ = extent;
    // 自己占的地方不超过给它的空间：内容再大也只是滚出去。
    return Size{horizontalScrollable_ ? (std::min)(extent.width, inner.width) : extent.width,
                verticalScrollable_ ? (std::min)(extent.height, inner.height) : extent.height};
}

void ScrollContentPresenter::arrange(Rect finalRect) {
    (void)finalRect;
    // 自己的边界就是视口，`clipToBounds()` 用它挡绘制与命中。
    const Rect content = contentSlot();
    viewport_ = Size{content.width, content.height};
    // 内容或视口变了，旧偏移可能已经越界（例如内容被删掉）。
    applyOffset(offset_);

    for (const Ref<Widget>& child : children()) {
        const Size outer = detail::outerSize(*child);
        const Size slot{(std::max)(outer.width, viewport_.width),
                        (std::max)(outer.height, viewport_.height)};
        detail::arrangeWidget(*child,
                              Rect{content.x - offset_.x,
                                   content.y - offset_.y,
                                   slot.width,
                                   slot.height});
    }
}

} // namespace jewel
