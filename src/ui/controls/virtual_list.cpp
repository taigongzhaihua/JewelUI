#include <jewel/ui/controls/virtual_list.hpp>

#include <jewel/ui/controls/canvas.hpp>
#include <jewel/ui/controls/scroll_content_presenter.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace jewel {

namespace {

// 还没量到视口时先建多少行：够盖住一屏半，等第一趟排列把视口尺寸报上来再收窄。
// 建多了只是多占一点内存（行都在画布上，视口外的不参与绘制），建少了会先露白。
constexpr std::size_t kUnmeasuredRows = 48;

} // namespace

VirtualItems::VirtualItems(CountProvider count, RowBuilder rows, Observer observe)
    : count_(std::move(count)),
      rows_(std::move(rows)),
      observe_(std::move(observe)),
      token_(std::make_shared<const int>(0)) {}

std::size_t VirtualItems::count() const {
    return count_ != nullptr ? count_() : 0u;
}

std::vector<Element> VirtualItems::buildRows(std::size_t first, std::size_t last) const {
    if (rows_ == nullptr || last <= first) {
        return {};
    }
    return rows_(first, last);
}

Subscription VirtualItems::observe(std::function<void()> onChange) const {
    if (observe_ == nullptr) {
        return {};
    }
    return observe_(std::move(onChange));
}

VirtualList::VirtualList(Dispatcher& dispatcher) : Component(dispatcher) {}

VirtualList& VirtualList::source(VirtualItems value) {
    setProperty(SourceKey, std::move(value));
    return *this;
}

void VirtualList::writeSource(VirtualItems value) {
    if (source_ == value) {
        return;
    }
    // 换源先退订：两路通知同时重建会让窗口算在两种数据上。
    change_ = {};
    source_ = std::move(value);
    if (source_) {
        change_ = source_.observe([this] { invalidate(); });
    }
    invalidate();
}

VirtualList& VirtualList::itemExtent(float value) {
    // 夹取在写键之前：越界的值会被写入撑掉，键却报告"变了"。
    return static_cast<VirtualList&>(setProperty(ItemExtentKey, (std::max)(value, 0.0f)));
}

void VirtualList::writeItemExtent(float value) {
    if (itemExtent_ == value) {
        return;
    }
    itemExtent_ = value;
    // 行距决定窗口内能装几行，因此不只是重测，还要重算窗口。
    invalidate();
}

VirtualList& VirtualList::overscan(std::size_t value) {
    return static_cast<VirtualList&>(setProperty(OverscanKey, value));
}

void VirtualList::writeOverscan(std::size_t value) {
    if (overscan_ == value) {
        return;
    }
    overscan_ = value;
    invalidate();
}

VirtualList::ViewportInfo VirtualList::viewportInfo() const {
    for (const Widget* node = parent(); node != nullptr; node = node->parent()) {
        if (const auto* presenter = dynamic_cast<const ScrollContentPresenter*>(node);
            presenter != nullptr) {
            const Point offset = presenter->scrollOffset();
            const Size viewport = presenter->viewport();
            return ViewportInfo{true, offset.y, viewport.height, viewport.width};
        }
    }
    return {};
}

VirtualList::Window VirtualList::computeWindow() const {
    const std::size_t total = source_ ? source_.count() : 0u;
    if (total == 0 || !(itemExtent_ > 0.0f)) {
        return Window{};
    }
    const ViewportInfo view = viewportInfo();
    if (!view.known || !(view.height > 0.0f)) {
        // 还没挂进（或刚挂进）可滚动视口：先按常数行数建，第一趟排列会把视口尺寸报上来。
        return Window{0u, (std::min)(total, kUnmeasuredRows), view.known ? view.width : 0.0f};
    }
    const float offset = (std::max)(view.offset, 0.0f);
    const auto firstVisible = static_cast<std::size_t>(offset / itemExtent_);
    // 一行可能只露出一半，因此多算一行；再上下各加 `overscan` 行做缓存。
    const auto visibleRows =
        static_cast<std::size_t>(std::ceil(view.height / itemExtent_)) + 1u;
    const std::size_t first = firstVisible > overscan_ ? firstVisible - overscan_ : 0u;
    const std::size_t last = (std::min)(total, firstVisible + visibleRows + overscan_);
    return Window{first, (std::max)(last, first), view.width};
}

Element VirtualList::build() {
    const std::size_t total = source_ ? source_.count() : 0u;
    total_ = total;
    window_ = computeWindow();
    // 画布按全量高度撑开：滚动范围、滚动条长度与"全部行都建了"完全一致，只是里面
    // 只有窗口内的行。
    Canvas canvas;
    canvas.minHeight(static_cast<float>(total) * itemExtent_);
    if (window_.last > window_.first) {
        std::vector<Element> rows = source_.buildRows(window_.first, window_.last);
        std::vector<Element> placed;
        placed.reserve(rows.size());
        for (std::size_t index = 0; index < rows.size(); ++index) {
            const float top = static_cast<float>(window_.first + index) * itemExtent_;
            // 画布按子元素**自身**的尺寸摆放（它从不拉伸），因此行要撑满宽度就得先把
            // 宽度要求写进测量：`minWidth` 是约束下限，行自己的排版也随之按这个宽度
            // 走，而不是先按内容排好再被裁。
            Element row = std::move(rows[index]);
            if (window_.crossExtent > 0.0f) {
                row = row.withProperty(Widget::MinWidthKey, window_.crossExtent);
            }
            placed.push_back(Canvas::place(std::move(row), 0.0f, top));
        }
        canvas.children(std::move(placed));
    }
    return Element(std::move(canvas));
}

void VirtualList::onViewportChanged() {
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

void VirtualList::collectProperties(std::vector<PropertyEntry>& properties) const {
    Widget::collectProperties(properties);
    addProperty(properties, SourceKey, source_);
    addProperty(properties, ItemExtentKey, itemExtent_);
    addProperty(properties, OverscanKey, overscan_);
}

} // namespace jewel
