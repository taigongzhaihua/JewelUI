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
    addProperty(properties, VerticalScrollBarVisibilityKey, verticalVisibility_);
    addProperty(properties, HorizontalScrollBarVisibilityKey, horizontalVisibility_);
    // 只有显式设置过才把厚度写进快照：没设置时报的是设计包的值，写回去就变成了"显式设成
    // 这个值"，重新挂载后包再想改默认厚度也改不动了。
    if (scrollBarThickness_.has_value()) {
        addProperty(properties, ScrollBarThicknessKey, *scrollBarThickness_);
    }
    addProperty(properties, ScrollBarBrushKey, scrollBarBrush_);
}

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
    return static_cast<ScrollViewer&>(setProperty(ScrollBarThicknessKey, finiteExtent(value)));
}

void ScrollViewer::writeScrollBarThickness(float value) {
    if (scrollBarThickness_.has_value() && *scrollBarThickness_ == value) {
        return;
    }
    scrollBarThickness_ = value;
    invalidateMeasure();
}

ScrollViewer& ScrollViewer::scrollBarBrush(Brush value) {
    return static_cast<ScrollViewer&>(setProperty(ScrollBarBrushKey, std::move(value)));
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
    applyScroll(target);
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
}

void ScrollViewer::scrollTo(Point offset) {
    applyScroll(offset);
}

void ScrollViewer::scrollBy(Point delta) {
    const Point current = scrollOffset();
    applyScroll(Point{current.x + delta.x, current.y + delta.y});
}

bool ScrollViewer::applyScroll(Point target) {
    if (presenter_ == nullptr) {
        ensureParts();
    }
    if (presenter_ == nullptr) {
        return false;
    }
    const Point previous = presenter_->scrollOffset();
    presenter_->scrollTo(target);
    const Point current = presenter_->scrollOffset();
    if (current == previous) {
        return false;
    }
    syncBars();
    onScrollChanged(previous, current);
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
        const Point current = scrollOffset();
        const Point delta = horizontal ? Point{args.wheelDelta * kNotchStep, 0.0f}
                                       : Point{0.0f, -args.wheelDelta * kNotchStep};
        // 夹取后偏移没变就说明已经到头，事件继续往上冒。
        args.handled = applyScroll(Point{current.x + delta.x, current.y + delta.y});
        return;
    }
    // 抓滑块是滚动条自己的事，这里不再处理别的指针动作。
}

void ScrollViewer::onKeyEvent(KeyEventArgs& args) {
    const Point current = scrollOffset();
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
        args.handled = applyScroll(Point{current.x, 0.0f});
        return;
    case KeyCode::End:
        args.handled = applyScroll(Point{current.x, scrollExtent().height});
        return;
    default:
        return;
    }
    args.handled = applyScroll(Point{current.x + delta.x, current.y + delta.y});
}

} // namespace jewel
