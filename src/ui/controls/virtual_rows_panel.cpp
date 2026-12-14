#include <jewel/ui/controls/virtual_rows_panel.hpp>

#include <jewel/ui/controls/repeat.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

#include "ui/controls/panel_support.hpp"
#include "ui/reconciler.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {

namespace {

// 回收池的上限：滚过一个窗口留下的控件够用就行，再多就是白占内存。
constexpr std::size_t kPoolLimit = 64;

// 视口无界（或还没有视口）时先建多少行：够盖住一屏半，绝不"全部行一起建"。
constexpr std::size_t kUnboundedRows = 48;

} // namespace

VirtualRowsPanel::VirtualRowsPanel(Dispatcher& dispatcher) : Panel(dispatcher) {}

void VirtualRowsPanel::writeGeneration(std::uint64_t value) {
    if (generation_ == value) {
        return;
    }
    generation_ = value;
    // 窗口没变、内容是新的：下一趟测量要重新绑定每一行。
    invalidateRealization();
}

void VirtualRowsPanel::invalidateRealization() {
    // 只让测量失效，不重建元素树：行的生产与回收就发生在测量里。
    invalidateMeasure();
}

Repeat* VirtualRowsPanel::owner() const {
    return dynamic_cast<Repeat*>(parent());
}

void VirtualRowsPanel::recycle(Ref<Widget> widget) {
    if (widget == nullptr) {
        return;
    }
    if (pool_.size() >= kPoolLimit) {
        return;
    }
    if (std::find(pool_.begin(), pool_.end(), widget) != pool_.end()) {
        // 同一个控件只能待在池里一次：进来两次就会被两个槽位同时取走，于是同一个控件
        // 挂在两个位置上，画面上就是"内容重复、顺序乱"。
        return;
    }
    detail::WidgetAccess::setLoaded(*widget, false);
    // 池里的控件不属于任何窗口：清掉键，免得下次按旧身份匹配。
    widget->key(std::string_view{});
    pool_.push_back(std::move(widget));
}

Ref<Widget> VirtualRowsPanel::takeFromPool(TypeId type) {
    const auto found =
        std::find_if(pool_.begin(), pool_.end(), [type](const Ref<Widget>& row) {
            return row != nullptr && row->typeId() == type;
        });
    if (found == pool_.end()) {
        return {};
    }
    Ref<Widget> widget = std::move(*found);
    pool_.erase(found);
    detail::WidgetAccess::setLoaded(*widget, isLoaded());
    return widget;
}

void VirtualRowsPanel::releaseAll() {
    if (children().empty()) {
        return;
    }
    const std::vector<Ref<Widget>> previous(children().begin(), children().end());
    detail::WidgetAccess::setChildrenQuiet(*this, {});
    for (const Ref<Widget>& row : previous) {
        recycle(row);
    }
}

void VirtualRowsPanel::realize(std::size_t first, std::size_t last) {
    Repeat* host = owner();
    if (host == nullptr) {
        releaseAll();
        return;
    }
    // 行元素由属主生产并装饰：只有它知道数据源怎么读、`List` 要往行里写什么。
    std::vector<Element> elements = host->buildDecoratedRows(first, last);
    const std::vector<Ref<Widget>> previous(children().begin(), children().end());
    const std::size_t previousFirst = first_;
    const std::size_t previousLast = last_;

    detail::Reconciler reconciler;
    std::vector<Ref<Widget>> next;
    next.reserve(elements.size());
    for (std::size_t offset = 0; offset < elements.size(); ++offset) {
        const std::size_t index = first + offset;
        const TypeId type = elements[offset].type();
        Ref<Widget> row;
        // 重叠的下标复用同一个控件：滚一格不该把整窗控件换掉。
        if (index >= previousFirst && index < previousLast) {
            const std::size_t slot = index - previousFirst;
            if (slot < previous.size()) {
                row = previous[slot];
            }
        }
        if (row != nullptr && row->typeId() != type) {
            // 类型不符：这个旧控件不参与本次窗口。这里**不**回收它——收尾那段会把所有
            // 没进 `next` 的旧行收进池，在这里再来一次就等于同一个控件被收两次。
            row = {};
        }
        if (row == nullptr) {
            row = takeFromPool(type);
        }
        if (row != nullptr) {
            // 复用（或从池里取回）的控件按新内容重新绑定；同下标时这一步是幂等的。
            reconciler.reconcile(elements[offset], *row);
        } else {
            row = reconciler.mount(elements[offset], dispatcher());
            if (row == nullptr) {
                continue;
            }
            detail::WidgetAccess::setLoaded(*row, isLoaded());
        }
        next.push_back(std::move(row));
    }

    // 没被新窗口带上的旧行进回收池。
    for (const Ref<Widget>& row : previous) {
        if (row == nullptr) {
            continue;
        }
        if (std::find(next.begin(), next.end(), row) == next.end()) {
            recycle(row);
        }
    }

    first_ = first;
    last_ = first + next.size();
    detail::WidgetAccess::setChildrenQuiet(*this, std::move(next));
}

Size VirtualRowsPanel::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    Repeat* host = owner();
    if (host == nullptr) {
        releaseAll();
        return Size{};
    }
    const std::size_t total = host->source().count();
    const float extent = host->itemExtent();
    extent_ = extent;
    if (total == 0 || !(extent > 0.0f)) {
        first_ = 0;
        last_ = 0;
        requestedLast_ = 0;
        releaseAll();
        return Size{};
    }
    // 可见窗口：位置来自宿主滚动视口的**当前**偏移，因此这一趟测量实例化的就是这一帧
    // 真正要被画出来的那些行——不需要上一帧的猜测。
    const Repeat::ViewportInfo view = host->viewportInfo();
    const bool usable = view.known && !view.unbounded && std::isfinite(view.height);
    if (view.known && !usable) {
        // 视口被放在无界约束里（`Column > ScrollViewer`）：没有可见窗口，只能退化成
        // 一个有界窗口，否则就是"全部行一起实例化"。
        host->logUnboundedViewport();
    }
    const float viewport = usable ? view.height : 0.0f;
    const float offset = usable ? (std::max)(view.offset, 0.0f) : 0.0f;
    std::size_t first = 0;
    std::size_t last = usable ? total : (std::min)(total, kUnboundedRows);
    if (viewport > 0.0f) {
        const auto firstVisible = static_cast<std::size_t>(offset / extent);
        const auto visibleRows =
            (std::min)(static_cast<std::size_t>(std::ceil(viewport / extent)) + 1u, total);
        const std::size_t overscan = host->overscan();
        first = firstVisible > overscan ? firstVisible - overscan : 0u;
        last = (std::min)(total, firstVisible + visibleRows + overscan);
        if (last < first) {
            last = first;
        }
    }

    // 窗口或内容变了才动子控件：滚动一格之内通常只有边界那一行进或出。重建也算"内容
    // 变了"——协调器会把元素里没声明的子节点清掉，而虚拟化的行正是测量时自己产的
    // （`Repeat::build()` 只声明面板本身），于是面板可能带着旧窗口标记、行却已经没了。
    const bool rowsLost = children().empty() && last_ > first_;
    if (first != first_ || last != requestedLast_ || generation_ != generationValue() ||
        rowsLost) {
        realize(first, last);
        requestedLast_ = last;
        generation_ = generationValue();
    }

    float cross = 0.0f;
    for (const Ref<Widget>& row : children()) {
        if (!row->participatesInLayout()) {
            continue;
        }
        const Size rowSize = detail::measureWidget(*row, Size{inner.width, extent});
        cross = detail::finiteMax(cross, rowSize.width);
    }
    // 宽度跟着视口走（内容不因为行而变宽），高度是全量高度：滚动范围与"全都建了"一致。
    const float width = std::isfinite(inner.width) ? inner.width : cross;
    return Size{width, static_cast<float>(total) * extent};
}

void VirtualRowsPanel::arrange(Rect finalRect) {
    (void)finalRect;
    const Rect content = contentSlot();
    const float width = content.width;
    for (std::size_t offset = 0; offset < children().size(); ++offset) {
        const Ref<Widget>& row = children()[offset];
        if (!row->participatesInLayout()) {
            continue;
        }
        const float top = static_cast<float>(first_ + offset) * extent_;
        detail::arrangeWidget(*row, Rect{content.x, content.y + top, width, extent_});
    }
}

} // namespace jewel
