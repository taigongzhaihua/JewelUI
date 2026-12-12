#include <jewel/ui/controls/repeat.hpp>

#include <jewel/core/log.hpp>
#include <jewel/ui/controls/canvas.hpp>
#include <jewel/ui/controls/scroll_content_presenter.hpp>
#include <jewel/ui/controls/wrap.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace jewel {

namespace {

// 还没量到视口时先建多少行：够盖住一屏半，等第一趟排列把视口尺寸报上来再收窄。
// 建多了只是多占一点内存（行都在画布上，视口外的不参与绘制），建少了会先露白。
constexpr std::size_t kUnmeasuredRows = 48;

} // namespace

ItemsSource::ItemsSource(CountProvider count, RowBuilder rows, Observer observe)
    : count_(std::move(count)),
      rows_(std::move(rows)),
      observe_(std::move(observe)),
      token_(std::make_shared<const int>(0)) {}

std::size_t ItemsSource::count() const {
    return count_ != nullptr ? count_() : 0u;
}

std::vector<Element> ItemsSource::buildRows(std::size_t first, std::size_t last) const {
    if (rows_ == nullptr || last <= first) {
        return {};
    }
    return rows_(first, last);
}

Subscription ItemsSource::observe(std::function<void()> onChange) const {
    if (observe_ == nullptr) {
        return {};
    }
    return observe_(std::move(onChange));
}

Repeat::Repeat(Dispatcher& dispatcher) : Component(dispatcher) {}

Repeat& Repeat::source(ItemsSource value) {
    setProperty(SourceKey, std::move(value));
    return *this;
}

void Repeat::writeSource(ItemsSource value) {
    // 同一份数据源的副本：订阅与行都还新鲜。属性写入路径总会调用这里（函数对象不可
    // 比较），因此这一句是"没变就不动"的唯一落点。
    if (source_ == value) {
        return;
    }
    source_ = std::move(value);
    // 换源先松手旧订阅：两路通知同时打进来会把同一趟重建请求算两次。
    change_ = Subscription{};
    if (source_) {
        change_ = source_.observe([this] { invalidate(); });
    }
    // 行数可能整个变了，因此重建子树（也就是重新测量）。
    invalidate();
}

Repeat& Repeat::itemsLayout(ItemsLayout value) {
    setProperty(ItemsLayoutKey, value);
    return *this;
}

void Repeat::writeItemsLayout(ItemsLayout value) {
    if (itemsLayout_ == value) {
        return;
    }
    itemsLayout_ = value;
    // 换布局就换了容器（甚至换了"实例化哪些行"），必须重建。
    invalidate();
}

Repeat& Repeat::axis(StackAxis value) {
    setProperty(AxisKey, value);
    return *this;
}

void Repeat::writeAxis(StackAxis value) {
    if (axis_ == value) {
        return;
    }
    axis_ = value;
    invalidate();
}

Repeat& Repeat::spacing(float value) {
    setProperty(SpacingKey, value);
    return *this;
}

void Repeat::writeSpacing(float value) {
    const float clamped = (std::max)(value, 0.0f);
    if (spacing_ == clamped) {
        return;
    }
    spacing_ = clamped;
    invalidate();
}

Repeat& Repeat::itemExtent(float value) {
    return static_cast<Repeat&>(setProperty(ItemExtentKey, (std::max)(value, 0.0f)));
}

void Repeat::writeItemExtent(float value) {
    if (itemExtent_ == value) {
        return;
    }
    itemExtent_ = value;
    // 行距决定窗口里能装几行，因此不只是重测，还要重算窗口。
    invalidate();
}

Repeat& Repeat::overscan(std::size_t value) {
    return static_cast<Repeat&>(setProperty(OverscanKey, value));
}

void Repeat::writeOverscan(std::size_t value) {
    if (overscan_ == value) {
        return;
    }
    overscan_ = value;
    invalidate();
}

Element Repeat::decorateRow(Element row, std::size_t index) {
    (void)index;
    return row;
}

Repeat::ViewportInfo Repeat::viewportInfo() const {
    for (const Widget* node = parent(); node != nullptr; node = node->parent()) {
        if (const auto* presenter = dynamic_cast<const ScrollContentPresenter*>(node);
            presenter != nullptr) {
            const Point offset = presenter->scrollOffset();
            const Size viewport = presenter->viewport();
            return ViewportInfo{true, offset.y, viewport.height, viewport.width,
                                presenter->isScrollUnbounded()};
        }
    }
    return {};
}

float Repeat::usableWidth(const ViewportInfo& view) noexcept {
    return view.known && view.width > 0.0f && std::isfinite(view.width) ? view.width : 0.0f;
}

void Repeat::logUnboundedViewport() const {
    // 每次构建都提醒会刷屏：只在"这一棵重复器还没说过"时说一次。
    if (warnedUnbounded_) {
        return;
    }
    warnedUnbounded_ = true;
    log(LogLevel::Warning,
        "Repeat: the scroll viewport around this repeater has an unbounded height, so it "
        "cannot scroll and cannot virtualize; give its ScrollViewer a bounded size "
        "(minHeight/maxHeight, or a Grid row of a fixed height)");
}

ItemsLayout Repeat::resolvedLayout() const {
    if (itemsLayout_ != ItemsLayout::Auto) {
        // 显式要求虚拟化但没有行距，就等于"没法算窗口"——按堆叠处理，别静默画空。
        if (itemsLayout_ == ItemsLayout::Virtual && !(itemExtent_ > 0.0f)) {
            return ItemsLayout::Stack;
        }
        return itemsLayout_;
    }
    if (itemExtent_ > 0.0f && viewportInfo().known) {
        return ItemsLayout::Virtual;
    }
    return ItemsLayout::Stack;
}

Repeat::Window Repeat::computeWindow() const {
    const std::size_t total = source_ ? source_.count() : 0u;
    if (total == 0) {
        return Window{};
    }
    if (resolvedLayout() != ItemsLayout::Virtual || !(itemExtent_ > 0.0f)) {
        // 全量布局：窗口就是全部行。
        const ViewportInfo view = viewportInfo();
        return Window{0u, total, usableWidth(view)};
    }
    const ViewportInfo view = viewportInfo();
    // 视口高度必须是有限正数、并且所在滚动视口自己没被放进无界约束里，才算"知道可见
    // 窗口"。否则（典型：`ScrollViewer` 直接放进 `Column`）视口长成内容那么大，既滚不
    // 动也不能用来算窗口：`ceil(inf)` 转 `size_t` 是未定义行为，"窗口 = 全部行"则会
    // 让几万行一起实例化——那就等于没有虚拟化。
    if (!view.known || !(view.height > 0.0f) || !std::isfinite(view.height) || view.unbounded) {
        if (view.known && (view.unbounded || !std::isfinite(view.height))) {
            logUnboundedViewport();
        }
        return Window{0u, (std::min)(total, kUnmeasuredRows), usableWidth(view)};
    }
    const float offset = (std::max)(view.offset, 0.0f);
    const auto firstVisible = static_cast<std::size_t>(offset / itemExtent_);
    // 一行可能只露出一半，因此多算一行；再上下各加 `overscan` 行做缓存。
    const auto visibleRows =
        (std::min)(static_cast<std::size_t>(std::ceil(view.height / itemExtent_)) + 1u, total);
    const std::size_t first = firstVisible > overscan_ ? firstVisible - overscan_ : 0u;
    const std::size_t last = (std::min)(total, firstVisible + visibleRows + overscan_);
    return Window{first, (std::max)(last, first), usableWidth(view)};
}

Element Repeat::buildVirtualRows(std::vector<Element> rows, std::size_t total) {
    // 画布按全量高度撑开：滚动范围、滚动条长度与"全部行都建了"完全一致，只是里面
    // 只有窗口内的行。
    Canvas canvas;
    canvas.minHeight(static_cast<float>(total) * itemExtent_);
    std::vector<Element> placed;
    placed.reserve(rows.size());
    for (std::size_t index = 0; index < rows.size(); ++index) {
        const float top = static_cast<float>(window_.first + index) * itemExtent_;
        Element row = std::move(rows[index]);
        // 画布按子元素**自身**的尺寸摆放（它从不拉伸），因此行要撑满宽度就得先把宽度
        // 要求写进测量：`minWidth` 是约束下限，行自己的排版也随之按整行宽度走。
        if (window_.crossExtent > 0.0f) {
            row = row.withProperty(Widget::MinWidthKey, window_.crossExtent);
        }
        placed.push_back(Canvas::place(std::move(row), 0.0f, top));
    }
    canvas.children(std::move(placed));
    return Element(std::move(canvas));
}

Element Repeat::build() {
    const std::size_t total = source_ ? source_.count() : 0u;
    total_ = total;
    window_ = computeWindow();
    const ItemsLayout layout = resolvedLayout();
    std::vector<Element> rows = source_.buildRows(window_.first, window_.last);
    // 装饰与"第几行"绑定：数据源可能比窗口先变小，因此按实际拿到的手数迭代。
    std::vector<Element> decorated;
    decorated.reserve(rows.size());
    for (std::size_t index = 0; index < rows.size(); ++index) {
        decorated.push_back(
            decorateRow(std::move(rows[index]), window_.first + index));
    }
    if (layout == ItemsLayout::Virtual) {
        return buildVirtualRows(std::move(decorated), total);
    }
    if (layout == ItemsLayout::Wrap) {
        return Element(Wrap().spacing(spacing_).children(std::move(decorated)));
    }
    if (axis_ == StackAxis::Horizontal) {
        return Element(Row().spacing(spacing_).children(std::move(decorated)));
    }
    return Element(Column().spacing(spacing_).children(std::move(decorated)));
}

void Repeat::onViewportChanged() {
    if (!source_) {
        return;
    }
    // 只有窗口真的变了才重建：一帧里滚了几个像素、还在同一批行里，不必重来一趟。
    const Window next = computeWindow();
    const std::size_t total = source_.count();
    if (next.first == window_.first && next.last == window_.last &&
        next.crossExtent == window_.crossExtent && total == total_) {
        return;
    }
    invalidate();
}

void Repeat::collectProperties(std::vector<PropertyEntry>& properties) const {
    Component::collectProperties(properties);
    addProperty(properties, SourceKey, source_);
    addProperty(properties, ItemsLayoutKey, itemsLayout_);
    addProperty(properties, AxisKey, axis_);
    addProperty(properties, SpacingKey, spacing_);
    addProperty(properties, ItemExtentKey, itemExtent_);
    addProperty(properties, OverscanKey, overscan_);
}

} // namespace jewel
