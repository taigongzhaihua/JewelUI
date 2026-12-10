#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>

#include <algorithm>
#include <limits>
#include <memory>
#include <utility>

#include "ui/controls/panel_support.hpp"

namespace jewel {

namespace {

constexpr float kUnbounded = std::numeric_limits<float>::infinity();
// 一格滚轮滚动三行文本，这是平台惯例。
constexpr float kNotchStep = 48.0f;
// 方向键滚动一行。
constexpr float kLineStep = 16.0f;

} // namespace

ScrollViewer::ScrollViewer() {
    focusable(true);
    clipToBounds(true);
}

ScrollViewer::ScrollViewer(Dispatcher& dispatcher) : ContentControl(dispatcher) {
    focusable(true);
    clipToBounds(true);
}

void ScrollViewer::collectProperties(std::vector<PropertyEntry>& properties) const {
    ContentControl::collectProperties(properties);
    addProperty(properties, VerticalScrollBarVisibilityKey, verticalVisibility_);
    addProperty(properties, HorizontalScrollBarVisibilityKey, horizontalVisibility_);
    addProperty(properties, ScrollBarThicknessKey, scrollBarThickness());
    addProperty(properties, ScrollBarBrushKey, scrollBarBrush_);
}

ScrollViewer::~ScrollViewer() = default;

ScrollViewer& ScrollViewer::verticalScrollBarVisibility(ScrollBarVisibility value) {
    return static_cast<ScrollViewer&>(setProperty(VerticalScrollBarVisibilityKey, value));
}

void ScrollViewer::writeVerticalVisibility(ScrollBarVisibility value) {
    if (verticalVisibility_ == value) {
        return;
    }
    verticalVisibility_ = value;
    invalidateMeasure();
}

ScrollViewer& ScrollViewer::horizontalScrollBarVisibility(ScrollBarVisibility value) {
    return static_cast<ScrollViewer&>(setProperty(HorizontalScrollBarVisibilityKey, value));
}

void ScrollViewer::writeHorizontalVisibility(ScrollBarVisibility value) {
    if (horizontalVisibility_ == value) {
        return;
    }
    horizontalVisibility_ = value;
    invalidateMeasure();
}

ScrollViewer& ScrollViewer::scrollBarThickness(float value) {
    // Clamping happens before the key compares, otherwise an out-of-range value would
    // report a change the writer then discards.
    return static_cast<ScrollViewer&>(
        setProperty(ScrollBarThicknessKey, detail::finiteExtent(value)));
}

void ScrollViewer::writeScrollBarThickness(float value) {
    if (scrollBarThickness_.has_value() && *scrollBarThickness_ == value) {
        return;
    }
    scrollBarThickness_ = value;
    invalidateMeasure();
}

float ScrollViewer::barThickness() const noexcept {
    return scrollBarThickness_.value_or(visual_->barThickness(theme()));
}

ScrollViewer& ScrollViewer::scrollBarBrush(Brush value) {
    return static_cast<ScrollViewer&>(setProperty(ScrollBarBrushKey, std::move(value)));
}

void ScrollViewer::writeScrollBarBrush(Brush value) {
    if (scrollBarBrush_ == value) {
        return;
    }
    scrollBarBrush_ = std::move(value);
    invalidatePaint();
}

void ScrollViewer::onContentChanged() {
    const Ref<Widget>& view = contentView();
    setChildren(view != nullptr ? std::vector<Ref<Widget>>{view} : std::vector<Ref<Widget>>{});
}

bool ScrollViewer::canScrollVertically() const noexcept {
    return verticalVisibility_ != ScrollBarVisibility::Disabled;
}

bool ScrollViewer::canScrollHorizontally() const noexcept {
    return horizontalVisibility_ != ScrollBarVisibility::Disabled;
}

Point ScrollViewer::clamped(Point offset) const {
    // A disabled axis is pinned: it does not scroll even when the content is larger
    // than the viewport, which is what `ScrollBarVisibility::Disabled` means.
    const float maxX =
        canScrollHorizontally() ? (std::max)(extent_.width - viewport_.width, 0.0f) : 0.0f;
    const float maxY =
        canScrollVertically() ? (std::max)(extent_.height - viewport_.height, 0.0f) : 0.0f;
    return Point{std::clamp(offset.x, 0.0f, maxX), std::clamp(offset.y, 0.0f, maxY)};
}

bool ScrollViewer::applyOffset(Point value) {
    const Point next = clamped(value);
    if (next == offset_) {
        return false;
    }
    const Point previous = offset_;
    offset_ = next;
    // Scrolling moves the content, so the arrange pass has to rerun; paint comes
    // with it.
    invalidateArrange();
    onScrollChanged(previous, next);
    return true;
}

void ScrollViewer::scrollTo(Point offset) {
    applyOffset(offset);
}

void ScrollViewer::scrollBy(Point delta) {
    applyOffset(Point{offset_.x + delta.x, offset_.y + delta.y});
}

void ScrollViewer::onScrollChanged(Point previous, Point current) {
    (void)previous;
    (void)current;
}

ScrollViewer::BarLayout ScrollViewer::resolveBars(Size inner) const {
    BarLayout bars;
    // Overflow is decided against the padding box, not the space the bars leave:
    // iterating the other way makes a bar appear because the other bar took room,
    // which then "justifies" itself. The cost is that the viewport shrinks by the
    // bar thickness instead, which is what the content is clipped to.
    bars.vertical =
        canScrollVertically() &&
        (verticalVisibility_ == ScrollBarVisibility::Visible ||
         (verticalVisibility_ == ScrollBarVisibility::Auto && extent_.height > inner.height));
    bars.horizontal =
        canScrollHorizontally() &&
        (horizontalVisibility_ == ScrollBarVisibility::Visible ||
         (horizontalVisibility_ == ScrollBarVisibility::Auto && extent_.width > inner.width));
    const float thickness = barThickness();
    bars.viewport = Size{(std::max)(inner.width - (bars.vertical ? thickness : 0.0f), 0.0f),
                         (std::max)(inner.height - (bars.horizontal ? thickness : 0.0f), 0.0f)};
    return bars;
}

Size ScrollViewer::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    const Size contentLimit{canScrollHorizontally() ? kUnbounded : inner.width,
                            canScrollVertically() ? kUnbounded : inner.height};
    Size contentExtent;
    for (const Ref<Widget>& child : children()) {
        detail::measureWidget(*child, contentLimit);
        const Size outer = detail::outerSize(*child);
        contentExtent.width = (std::max)(contentExtent.width, detail::finiteExtent(outer.width));
        contentExtent.height = (std::max)(contentExtent.height, detail::finiteExtent(outer.height));
    }
    extent_ = contentExtent;

    bars_ = resolveBars(inner);
    const float barWidth = bars_.vertical ? barThickness() : 0.0f;
    const float barHeight = bars_.horizontal ? barThickness() : 0.0f;
    // The viewer never asks for more than the space it was offered on an axis it can
    // scroll; a non-scrollable axis has to be as large as the content.
    const float contentWidth = canScrollHorizontally()
                                   ? (std::min)(contentExtent.width, bars_.viewport.width)
                                   : contentExtent.width;
    const float contentHeight = canScrollVertically()
                                    ? (std::min)(contentExtent.height, bars_.viewport.height)
                                    : contentExtent.height;
    return Size{contentWidth + barWidth, contentHeight + barHeight};
}

void ScrollViewer::arrange(Rect finalRect) {
    (void)finalRect;
    const Rect content = contentSlot();
    bars_ = resolveBars(Size{content.width, content.height});
    viewport_ = bars_.viewport;

    const Point clampedOffset = clamped(offset_);
    if (clampedOffset != offset_) {
        const Point previous = offset_;
        offset_ = clampedOffset;
        onScrollChanged(previous, clampedOffset);
    }

    // Children are placed in this viewer's coordinates, shifted by the scroll offset.
    const Rect viewportRect{content.x, content.y, viewport_.width, viewport_.height};
    for (const Ref<Widget>& child : children()) {
        const Size outer = detail::outerSize(*child);
        const Size slotSize{(std::max)(outer.width, viewport_.width),
                            (std::max)(outer.height, viewport_.height)};
        detail::arrangeWidget(*child,
                              Rect{viewportRect.x - offset_.x,
                                   viewportRect.y - offset_.y,
                                   slotSize.width,
                                   slotSize.height});
    }
}

style::ScrollViewerView ScrollViewer::view() const {
    return style::ScrollViewerView{
        .theme = theme(),
        .contentBounds = contentSlot(),
        .dpiScale = dpiScale(),
        .barBrush = scrollBarBrush_,
        .barThickness = barThickness(),
        .verticalBar = bars_.vertical,
        .horizontalBar = bars_.horizontal,
        .extent = extent_,
        .viewport = viewport_,
        .offset = offset_,
        .hovered = isPointerOver(),
        .pressed = isPressed(),
    };
}

void ScrollViewer::paint(PaintContext& context) {
    // 悬停是从路由器派生的（指针停在内容上也算悬停），控件收不到"指针进入"的事件，
    // 因此在绘制前把当前快照交给实现：要不要给滚动条起一段过渡由包决定。
    const style::ScrollViewerView snapshot = view();
    visual_->stateChanged(snapshot);
    visual_->paint(context, snapshot);
}

void ScrollViewer::onPointerEvent(PointerEventArgs& args) {
    // A wheel turns over the content, so the viewer sees it while it bubbles out of
    // whichever child is under the pointer.
    if (args.action != PointerAction::Wheel ||
        (args.phase != RoutingPhase::Target && args.phase != RoutingPhase::Bubble)) {
        return;
    }
    const bool horizontal = hasModifier(args.modifiers, Modifier::Shift);
    const Point delta = horizontal ? Point{args.wheelDelta * kNotchStep, 0.0f}
                                   : Point{0.0f, -args.wheelDelta * kNotchStep};
    if (applyOffset(Point{offset_.x + delta.x, offset_.y + delta.y})) {
        args.handled = true;
    }
}

void ScrollViewer::onKeyEvent(KeyEventArgs& args) {
    // Keys arrive at the focused descendant first and bubble up to the viewer, which
    // is what makes "focus inside the content, arrows scroll" work.
    if ((args.phase != RoutingPhase::Target && args.phase != RoutingPhase::Bubble) ||
        args.action != KeyAction::Down) {
        return;
    }
    const float pageStep = (std::max)(viewport_.height - kLineStep, kLineStep);
    Point delta;
    switch (args.code) {
    case KeyCode::Left:
        delta = Point{-kLineStep, 0.0f};
        break;
    case KeyCode::Right:
        delta = Point{kLineStep, 0.0f};
        break;
    case KeyCode::Up:
        delta = Point{0.0f, -kLineStep};
        break;
    case KeyCode::Down:
        delta = Point{0.0f, kLineStep};
        break;
    case KeyCode::PageUp:
        delta = Point{0.0f, -pageStep};
        break;
    case KeyCode::PageDown:
        delta = Point{0.0f, pageStep};
        break;
    case KeyCode::Home:
        if (applyOffset(Point{offset_.x, 0.0f})) {
            args.handled = true;
        }
        return;
    case KeyCode::End:
        if (applyOffset(Point{offset_.x, extent_.height})) {
            args.handled = true;
        }
        return;
    default:
        return;
    }
    if (applyOffset(Point{offset_.x + delta.x, offset_.y + delta.y})) {
        args.handled = true;
    }
}

} // namespace jewel
