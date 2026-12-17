#include <jewel/ui/controls/repeat.hpp>

#include <jewel/core/log.hpp>
#include <jewel/ui/controls/scroll_content_presenter.hpp>
#include <jewel/ui/controls/virtual_rows_panel.hpp>
#include <jewel/ui/controls/wrap.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace jewel {

namespace {

// 还没有可见窗口时先建多少行（视口无界时也用它兜底）：够盖住一屏半。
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
        change_ = source_.observe([this] {
            // 结构变了：内容代数加一，行面板据此重新绑定已有的窗口。
            ++realizeGeneration_;
            invalidate();
        });
    }
    ++realizeGeneration_;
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

Repeat& Repeat::estimatedItemExtent(float value) {
    return static_cast<Repeat&>(
        setProperty(EstimatedItemExtentKey, (std::max)(value, 0.0f)));
}

void Repeat::writeEstimatedItemExtent(float value) {
    if (estimatedItemExtent_ == value) {
        return;
    }
    estimatedItemExtent_ = value;
    // 估计行高决定未知行的位置与滚动范围，改它要重算窗口与偏移。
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


const VirtualRowsPanel* Repeat::panel() const {
    for (const Ref<Widget>& child : children()) {
        if (const auto* found = dynamic_cast<const VirtualRowsPanel*>(child.get());
            found != nullptr) {
            return found;
        }
    }
    return nullptr;
}

std::size_t Repeat::realizedFirst() const noexcept {
    const VirtualRowsPanel* rows = panel();
    return rows != nullptr ? rows->realizedFirst() : 0u;
}

std::size_t Repeat::realizedLast() const noexcept {
    const VirtualRowsPanel* rows = panel();
    if (rows != nullptr) {
        return rows->realizedLast();
    }
    return resolvedLayout() == ItemsLayout::Virtual ? 0u : (source_ ? source_.count() : 0u);
}

std::size_t Repeat::realizedCount() const noexcept {
    const VirtualRowsPanel* rows = panel();
    if (rows != nullptr) {
        return rows->realizedCount();
    }
    // 非虚拟化布局没有行面板：全部行都在树上。
    return resolvedLayout() == ItemsLayout::Virtual ? 0u : (source_ ? source_.count() : 0u);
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

void Repeat::writeGeneration(std::uint64_t value) {
    if (realizeGeneration_ == value) {
        return;
    }
    realizeGeneration_ = value;
    // 内容变了：行要按新数据重新绑定。重建一次，窗口由行面板在测量里重算。
    invalidate();
}

ItemsLayout Repeat::resolvedLayout() const {
    if (itemsLayout_ != ItemsLayout::Auto) {
        return itemsLayout_;
    }
    // 固定行距与估计行高都能支撑虚拟化；两者都没有时保持堆叠，全部行实例化。
    if ((itemExtent_ > 0.0f || estimatedItemExtent_ > 0.0f) && viewportInfo().known) {
        return ItemsLayout::Virtual;
    }
    return ItemsLayout::Stack;
}

std::vector<Element> Repeat::buildDecoratedRows(std::size_t first, std::size_t last) {
    std::vector<Element> rows = source_.buildRows(first, last);
    // 装饰与"第几行"绑定：数据源可能比窗口先变小，因此按实际拿到的行数迭代。
    for (std::size_t index = 0; index < rows.size(); ++index) {
        rows[index] = decorateRow(std::move(rows[index]), first + index);
    }
    return rows;
}

Element Repeat::build() {
    const ItemsLayout layout = resolvedLayout();
    if (layout == ItemsLayout::Virtual) {
        // 虚拟化不是"构建时算好一个窗口"，而是交给行面板：它在测量里按当下的滚动位置
        // 实例化行，滚动时只需要重新测量一次，不必重建这棵元素树。
        return Element(VirtualRowsPanel()).withProperty(VirtualRowsPanel::GenerationKey,
                                                        realizeGeneration_);
    }
    const std::size_t total = source_ ? source_.count() : 0u;
    std::vector<Element> decorated = buildDecoratedRows(0u, total);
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
    bool realized = false;
    if (resolvedLayout() == ItemsLayout::Virtual) {
        // 可见窗口动了：让行面板重新测量一次，它自己决定要不要换一批行（窗口没变就什么
        // 都不做）。这里**不**重建元素树——滚动一秒几十次，重建整棵树只是白烧 CPU。
        for (const Ref<Widget>& child : children()) {
            if (auto* panel = dynamic_cast<VirtualRowsPanel*>(child.get()); panel != nullptr) {
                panel->invalidateRealization();
                realized = true;
            }
        }
    }
    if (!realized && itemsLayout_ == ItemsLayout::Auto &&
        (itemExtent_ > 0.0f || estimatedItemExtent_ > 0.0f)) {
        // 还没有行面板：挂载那一刻控件还没有父节点，`build()` 只看到"没有视口"，于是
        // 走了堆叠。现在视口有了，重建一次换成虚拟化布局。
        invalidate();
    }
}

void Repeat::collectProperties(std::vector<PropertyEntry>& properties) const {
    Component::collectProperties(properties);
    addProperty(properties, SourceKey, source_);
    addProperty(properties, ItemsLayoutKey, itemsLayout_);
    addProperty(properties, AxisKey, axis_);
    addProperty(properties, SpacingKey, spacing_);
    addProperty(properties, ItemExtentKey, itemExtent_);
    addProperty(properties, EstimatedItemExtentKey, estimatedItemExtent_);
    addProperty(properties, OverscanKey, overscan_);
}

} // namespace jewel
