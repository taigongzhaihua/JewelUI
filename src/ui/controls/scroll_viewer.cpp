#include <jewel/ui/controls/scroll_viewer.hpp>

#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/scroll_bar.hpp>
#include <jewel/ui/controls/scroll_content_presenter.hpp>
#include <jewel/ui/control_paint.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/panel.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

#include "ui/controls/panel_support.hpp"
#include "ui/templates/template_instantiation.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {

namespace {

// 一格滚轮滚动三行文本，这是平台惯例。
constexpr float kNotchStep = 48.0f;
// 方向键滚动一行。
constexpr float kLineStep = 16.0f;

float finiteExtent(float value) {
    return std::isfinite(value) ? (std::max)(value, 0.0f) : 0.0f;
}

} // namespace

ScrollViewer::ScrollViewer() {
    focusable(true);
}

ScrollViewer::ScrollViewer(Dispatcher& dispatcher) : ContentControl(dispatcher) {
    focusable(true);
}

ScrollViewer::~ScrollViewer() = default;

ControlTemplate ScrollViewer::buildDefaultTemplate() const {
    // 结构属于控件：正文容器在 (0,0)，竖直条占右列，水平条占底行，右下角空着。
    Element presenter = Element(ScrollContentPresenter()).withPart(std::string(kContentPart));
    Element verticalBar = Element(ScrollBar()).withPart(std::string(kVerticalBarPart));
    Element horizontalBar = Element(ScrollBar()).withPart(std::string(kHorizontalBarPart));

    Grid grid;
    grid.columns({GridLength::star(), GridLength::automatic()});
    grid.rows({GridLength::star(), GridLength::automatic()});
    grid.children({Grid::cell(std::move(presenter), 0, 0),
                   Grid::cell(std::move(verticalBar), 0, 1),
                   Grid::cell(std::move(horizontalBar), 1, 0)});

    ControlTemplate tmpl{Element(grid)};
    tmpl.part(std::string(kContentPart), ScrollContentPresenter::typeTag());
    tmpl.part(std::string(kVerticalBarPart), ScrollBar::typeTag(), /*required=*/false);
    tmpl.part(std::string(kHorizontalBarPart), ScrollBar::typeTag(), /*required=*/false);
    return tmpl;
}

void ScrollViewer::onApplyTemplate() {
    presenter_ = part<ScrollContentPresenter>(kContentPart);
    verticalBar_ = part<ScrollBar>(kVerticalBarPart);
    horizontalBar_ = part<ScrollBar>(kHorizontalBarPart);

    if (verticalBar_ != nullptr) {
        verticalBar_->orientation(Orientation::Vertical);
        verticalBar_->onValueChanged([this](float value) { applyBarValue(true, value); });
    }
    if (horizontalBar_ != nullptr) {
        horizontalBar_->orientation(Orientation::Horizontal);
        horizontalBar_->onValueChanged([this](float value) { applyBarValue(false, value); });
    }
    updateParts();
    syncBars();
}

void ScrollViewer::ensureParts() {
    if (presenter_ != nullptr) {
        return;
    }
    detail::TemplateAccess::applyTemplate(*this);
    if (presenter_ == nullptr) {
        onApplyTemplate();
    }
}

void ScrollViewer::collectProperties(std::vector<PropertyEntry>& properties) const {
    ContentControl::collectProperties(properties);
    detail::snapshotProperties(*this, properties, VerticalScrollBarVisibilityProperty,
                               HorizontalScrollBarVisibilityProperty);
    // 只有显式设置过才把厚度写进快照：没设置时报的是设计包的值，写回去就变成了"显式设成
    // 这个值"，重新挂载后包再想改默认厚度也改不动了。
    if (scrollBarThickness_.has_value()) {
        addProperty(properties, ScrollBarThicknessProperty, *scrollBarThickness_);
    }
    detail::snapshotProperties(*this, properties, ScrollBarBrushProperty, SmoothScrollingProperty);
}

ScrollViewer& ScrollViewer::verticalScrollBarVisibility(ScrollBarVisibility value) {
    return static_cast<ScrollViewer&>(setProperty(VerticalScrollBarVisibilityProperty, value));
}

void ScrollViewer::writeVerticalVisibility(ScrollBarVisibility value) {
    if (verticalVisibility_ == value) {
        return;
    }
    verticalVisibility_ = value;
    invalidateMeasure();
}

ScrollViewer& ScrollViewer::horizontalScrollBarVisibility(ScrollBarVisibility value) {
    return static_cast<ScrollViewer&>(setProperty(HorizontalScrollBarVisibilityProperty, value));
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
    return static_cast<ScrollViewer&>(setProperty(ScrollBarThicknessProperty, finiteExtent(value)));
}

void ScrollViewer::writeScrollBarThickness(float value) {
    if (scrollBarThickness_.has_value() && *scrollBarThickness_ == value) {
        return;
    }
    scrollBarThickness_ = value;
    invalidateMeasure();
}

ScrollViewer& ScrollViewer::scrollBarBrush(Brush value) {
    return static_cast<ScrollViewer&>(setProperty(ScrollBarBrushProperty, std::move(value)));
}

ScrollViewer& ScrollViewer::smoothScrolling(bool value) {
    return static_cast<ScrollViewer&>(setProperty(SmoothScrollingProperty, value));
}

void ScrollViewer::writeSmoothScrolling(bool value) {
    if (smoothScrolling_ == value) {
        return;
    }
    smoothScrolling_ = value;
    // 关掉开关不该让在半路的滚动继续爬：停在当下，后续输入直接落位。
    if (!smoothScrolling_ && presenter_ != nullptr) {
        presenter_->stopOffsetAnimation();
    }
}

void ScrollViewer::writeScrollBarBrush(Brush value) {
    if (scrollBarBrush_ == value) {
        return;
    }
    scrollBarBrush_ = std::move(value);
    if (verticalBar_ != nullptr) {
        verticalBar_->thumbBrush(scrollBarBrush_);
    }
    if (horizontalBar_ != nullptr) {
        horizontalBar_->thumbBrush(scrollBarBrush_);
    }
    invalidatePaint();
}

float ScrollViewer::barThickness() const noexcept {
    if (scrollBarThickness_.has_value()) {
        return *scrollBarThickness_;
    }
    // 设计包决定默认厚度；竖直条不在模板里时退到水平条。
    if (verticalBar_ != nullptr) {
        return verticalBar_->thickness();
    }
    if (horizontalBar_ != nullptr) {
        return horizontalBar_->thickness();
    }
    return 0.0f;
}

float ScrollViewer::scrollBarThickness() const noexcept {
    return barThickness();
}

void ScrollViewer::updateParts() {
    if (presenter_ == nullptr) {
        return;
    }
    // 不可滚的轴按视口测量内容；条本身按策略决定是否参与布局。
    presenter_->verticalScrollable(verticalVisibility_ != ScrollBarVisibility::Disabled);
    presenter_->horizontalScrollable(horizontalVisibility_ != ScrollBarVisibility::Disabled);

    const float thickness = barThickness();
    const auto apply = [thickness, this](ScrollBar* bar, ScrollBarVisibility policy, float extent,
                                         float viewport) {
        if (bar == nullptr) {
            return;
        }
        if (scrollBarThickness_.has_value()) {
            bar->thickness(thickness);
        }
        bar->thumbBrush(scrollBarBrush_);
        bool shown = false;
        switch (policy) {
        case ScrollBarVisibility::Disabled:
        case ScrollBarVisibility::Hidden:
            shown = false;
            break;
        case ScrollBarVisibility::Visible:
            shown = true;
            break;
        case ScrollBarVisibility::Auto:
            shown = extent > viewport;
            break;
        }
        if (thickness <= 0.0f) {
            shown = false;
        }
        bar->visibility(shown ? Visibility::Visible : Visibility::Collapsed);
    };
    // 用上一趟的尺寸判断 Auto：容器要先把内容放进视口才谈得上比较，多跑一趟是惯例。
    apply(verticalBar_,
          verticalVisibility_,
          presenter_->scrollExtent().height,
          presenter_->viewport().height);
    apply(horizontalBar_,
          horizontalVisibility_,
          presenter_->scrollExtent().width,
          presenter_->viewport().width);
}

void ScrollViewer::syncBars() {
    if (presenter_ == nullptr) {
        return;
    }
    const Point offset = presenter_->scrollOffset();
    const Size extent = presenter_->scrollExtent();
    const Size viewport = presenter_->viewport();
    if (verticalBar_ != nullptr) {
        verticalBar_->minimum(0.0f);
        verticalBar_->viewportSize(viewport.height);
        verticalBar_->maximum((std::max)(extent.height - viewport.height, 0.0f));
        verticalBar_->value(offset.y);
    }
    if (horizontalBar_ != nullptr) {
        horizontalBar_->minimum(0.0f);
        horizontalBar_->viewportSize(viewport.width);
        horizontalBar_->maximum((std::max)(extent.width - viewport.width, 0.0f));
        horizontalBar_->value(offset.x);
    }
}

void ScrollViewer::applyBarValue(bool vertical, float value) {
    if (presenter_ == nullptr) {
        return;
    }
    const Point current = presenter_->scrollOffset();
    const Point target = vertical ? Point{current.x, value} : Point{value, current.y};
    // 握着滑块拖动是 1:1 跟手，不能缓动；点轨道翻页才走平滑滚动。
    const ScrollBar* bar = vertical ? verticalBar_ : horizontalBar_;
    applyScroll(target, bar == nullptr || !bar->dragging());
    // 正文容器会再夹一次（例如内容同时被删短），把真实值写回条上。
    syncBars();
}

Size ScrollViewer::measure(Size availableSize) {
    // 模板化控件第一次量的时候才展开视觉树：此时才知道正文容器与条在哪。
    ensureParts();
    // 策略要先落到部件上，否则条的存在与可滚轴还是上一趟的结论。
    updateParts();
    return ContentControl::measure(availableSize);
}

void ScrollViewer::arrange(Rect finalRect) {
    ContentControl::arrange(finalRect);
    // 内容与视口这一趟才有准值：Auto 的判定和条的值域都靠它。
    updateParts();
    syncBars();
    if (presenter_ == nullptr) {
        return;
    }
    // 平滑滚动逐帧改偏移，通知只有一个出口：这一趟的偏移与上次报告的不同就补一次。
    const Point offset = presenter_->scrollOffset();
    if (offset != reportedOffset_) {
        const Point previous = reportedOffset_;
        reportedOffset_ = offset;
        onScrollChanged(previous, offset);
    }
}

void ScrollViewer::scrollTo(Point offset) {
    applyScroll(offset, /*animate=*/false);
}

void ScrollViewer::scrollBy(Point delta) {
    const Point current = scrollOffset();
    applyScroll(Point{current.x + delta.x, current.y + delta.y}, /*animate=*/false);
}

bool ScrollViewer::applyScroll(Point target, bool animate) {
    if (presenter_ == nullptr) {
        ensureParts();
    }
    if (presenter_ == nullptr) {
        return false;
    }
    if (animate && smoothScrolling_) {
        const Point previous = presenter_->scrollTarget();
        presenter_->animateOffsetTo(target);
        const bool accepted =
            presenter_->scrollTarget() != previous || presenter_->isOffsetAnimating();
        if (accepted) {
            syncBars();
        }
        return accepted;
    }
    const Point previous = presenter_->scrollOffset();
    presenter_->scrollTo(target);
    if (presenter_->scrollOffset() == previous) {
        return false;
    }
    syncBars();
    return true;
}

bool ScrollViewer::applyScrollBy(Point delta, bool animate) {
    if (presenter_ == nullptr) {
        ensureParts();
    }
    if (presenter_ == nullptr) {
        return false;
    }
    if (animate && smoothScrolling_) {
        // 以"正在去的目标"为基准累加：连续滚轮不会因为动画还没走完而丢掉余量。
        const Point previous = presenter_->scrollTarget();
        presenter_->animateScrollBy(delta);
        const bool accepted =
            presenter_->scrollTarget() != previous || presenter_->isOffsetAnimating();
        if (accepted) {
            syncBars();
        }
        return accepted;
    }
    const Point current = presenter_->scrollOffset();
    presenter_->scrollTo(Point{current.x + delta.x, current.y + delta.y});
    if (presenter_->scrollOffset() == current) {
        return false;
    }
    syncBars();
    return true;
}

Point ScrollViewer::scrollOffset() const noexcept {
    return presenter_ != nullptr ? presenter_->scrollOffset() : Point{};
}

Size ScrollViewer::scrollExtent() const noexcept {
    return presenter_ != nullptr ? presenter_->scrollExtent() : Size{};
}

Size ScrollViewer::viewport() const noexcept {
    return presenter_ != nullptr ? presenter_->viewport() : Size{};
}

void ScrollViewer::onScrollChanged(Point previous, Point current) {
    (void)previous;
    (void)current;
}

void ScrollViewer::onPointerEvent(PointerEventArgs& args) {
    // 滚轮转过的是内容，所以视口在子控件冒泡上来时才处理它。
    if (args.action == PointerAction::Wheel) {
        if (args.phase != RoutingPhase::Target && args.phase != RoutingPhase::Bubble) {
            return;
        }
        const bool horizontal = hasModifier(args.modifiers, Modifier::Shift);
        const Point delta = horizontal ? Point{args.wheelDelta * kNotchStep, 0.0f}
                                       : Point{0.0f, -args.wheelDelta * kNotchStep};
        // 夹取后目标没变就说明已经到头，事件继续往上冒。
        args.handled = applyScrollBy(delta, /*animate=*/true);
        return;
    }
    // 抓滑块是滚动条自己的事，这里不再处理别的指针动作。
}

void ScrollViewer::onKeyEvent(KeyEventArgs& args) {
    const Size viewportSize = viewport();
    const float pageStep = viewportSize.height > 0.0f ? viewportSize.height : kLineStep * 8.0f;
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
        args.handled = applyScroll(Point{scrollOffset().x, 0.0f}, /*animate=*/true);
        return;
    case KeyCode::End:
        args.handled = applyScroll(Point{scrollOffset().x, scrollExtent().height},
                                   /*animate=*/true);
        return;
    default:
        return;
    }
    args.handled = applyScrollBy(delta, /*animate=*/true);
}

void ScrollViewer::onFocusChanged(FocusEventArgs& args) {
    if (!args.focused || args.source == nullptr || args.source == this) {
        return;
    }
    bringIntoView(*args.source);
}

void ScrollViewer::bringIntoView(Widget& target) {
    if (presenter_ == nullptr) {
        ensureParts();
    }
    if (presenter_ == nullptr) {
        return;
    }
    // 先确认焦点控件确实在正文里：焦点也可能落在滚动条自己身上，那就没有可滚的东西。
    bool inside = false;
    for (Widget* node = &target; node != nullptr; node = node->parent()) {
        if (node == presenter_) {
            inside = true;
            break;
        }
    }
    if (!inside) {
        return;
    }
    const Size view = presenter_->viewport();
    if (view.width <= 0.0f || view.height <= 0.0f) {
        return;
    }
    // 目标相对**内容**的位置：正文容器把内容整体平移了 `-offset`，所以只有"目标减内容根"
    // 才是内容坐标（两份平移相减抵消），也才可以直接和滚动偏移比。沿父链自己加一遍得到的
    // 是视口坐标，拿去比会把整页拽回顶部附近（焦点一进来页面就"跳上去"）。
    const std::span<const Ref<Widget>> contentChildren = presenter_->children();
    if (contentChildren.empty()) {
        return;
    }
    const Rect contentBox = contentChildren.front()->boundsInRoot();
    const Rect targetBox = target.boundsInRoot();
    const Rect inContent{targetBox.x - contentBox.x, targetBox.y - contentBox.y,
                         targetBox.width, targetBox.height};
    const Point current = presenter_->scrollOffset();
    Point desired = current;
    // 上/左越界先顶到起始边；否则下/右越界再滚到刚好露全。比视口还大的项以起始边为准，
    // 至少能看到它的开头。
    if (inContent.y < current.y || inContent.height > view.height) {
        desired.y = inContent.y;
    } else if (inContent.bottom() > current.y + view.height) {
        desired.y = inContent.bottom() - view.height;
    }
    if (inContent.x < current.x || inContent.width > view.width) {
        desired.x = inContent.x;
    } else if (inContent.right() > current.x + view.width) {
        desired.x = inContent.right() - view.width;
    }
    if (desired.x == current.x && desired.y == current.y) {
        return;
    }
    applyScroll(desired, /*animate=*/true);
}

} // namespace jewel
