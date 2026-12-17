#include <jewel/ui/controls/virtual_rows_panel.hpp>

#include <jewel/ui/controls/repeat.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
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

// 变高虚拟化默认估计行高：一行列表项的最小高度，也是常见的单行高度。
constexpr float kDefaultVariableExtent = 56.0f;

// 变高模式下同一趟测量里最多调整几次窗口。实测高度与估计值差别很大时，窗口可能需要
// 逐步扩大；用倍增收敛，同时给一个有界的趟数，避免病态数据把测量拖死。
constexpr int kMaxWindowPasses = 8;

// 按实测高度（未知项用估计值）重建前缀和。
void rebuildOffsets(const std::vector<float>& heights,
                    std::size_t total,
                    float estimate,
                    std::vector<float>& offsets) {
    offsets.assign(total + 1u, 0.0f);
    float running = 0.0f;
    for (std::size_t index = 0; index < total; ++index) {
        offsets[index] = running;
        const float measured = index < heights.size() ? heights[index] : -1.0f;
        running += measured >= 0.0f ? measured : estimate;
    }
    offsets[total] = running;
}

// 按前缀和与滚动窗口算出要实例化的 `[first, last)`，并加上上下 overscan。
void visibleWindowFromOffsets(const std::vector<float>& offsets,
                              std::size_t total,
                              float scrollOffset,
                              float viewport,
                              std::size_t overscan,
                              std::size_t& first,
                              std::size_t& last) {
    if (total == 0u || offsets.size() < total + 1u) {
        first = 0u;
        last = 0u;
        return;
    }
    if (!(viewport > 0.0f)) {
        first = 0u;
        last = total;
        return;
    }
    const float totalHeight = offsets[total];
    const float top = (std::clamp)(scrollOffset, 0.0f, totalHeight);
    const float bottom = top + viewport;
    const auto begin = offsets.begin();
    const auto firstIt =
        std::upper_bound(begin, begin + static_cast<std::ptrdiff_t>(total), top);
    const std::size_t firstVisible =
        firstIt == begin
            ? 0u
            : static_cast<std::size_t>(firstIt - begin - 1);
    const auto endIt = std::lower_bound(begin + 1, begin + static_cast<std::ptrdiff_t>(total + 1u),
                                        bottom);
    const std::size_t endVisible =
        endIt == begin + static_cast<std::ptrdiff_t>(total + 1u)
            ? total
            : static_cast<std::size_t>(endIt - begin);
    const std::size_t clampedFirst = (std::min)(firstVisible, total - 1u);
    const std::size_t clampedEnd = (std::max)(endVisible, clampedFirst + 1u);
    first = clampedFirst > overscan ? clampedFirst - overscan : 0u;
    last = (std::min)(total, clampedEnd + overscan);
    if (last < first) {
        last = first;
    }
}

} // namespace

VirtualRowsPanel::VirtualRowsPanel(Dispatcher& dispatcher) : Panel(dispatcher) {}

void VirtualRowsPanel::writeGeneration(std::uint64_t value) {
    if (generation_ == value) {
        return;
    }
    generation_ = value;
    // 窗口没变、内容是新的：下一趟测量要重新绑定每一行，变高缓存也随内容作废。
    contentDirty_ = true;
    heights_.clear();
    offsets_.clear();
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
    const bool variable = !(extent > 0.0f);
    if (total == 0u) {
        variableMode_ = variable;
        first_ = 0;
        last_ = 0;
        requestedLast_ = 0;
        contentDirty_ = false;
        heights_.clear();
        offsets_.clear();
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
    const float scrollOffset = usable ? (std::max)(view.offset, 0.0f) : 0.0f;

    if (!variable) {
        variableMode_ = false;
        heights_.clear();
        offsets_.clear();
        std::size_t first = 0;
        std::size_t last = usable ? total : (std::min)(total, kUnboundedRows);
        if (viewport > 0.0f) {
            const auto firstVisible = static_cast<std::size_t>(scrollOffset / extent);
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
        if (first != first_ || last != requestedLast_ || contentDirty_ || rowsLost) {
            realize(first, last);
            requestedLast_ = last;
            contentDirty_ = false;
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

    // 变高模式：行按实测高度排列；未知项先用估计行高，前缀和同时决定可见窗口与总高度。
    const bool modeChanged = !variableMode_;
    variableMode_ = true;
    bool offsetsStale = modeChanged;
    if (modeChanged) {
        heights_.clear();
        offsets_.clear();
    }
    if (!hasMeasuredWidth_ || measuredWidth_ != inner.width) {
        if (hasMeasuredWidth_) {
            heights_.assign(total, -1.0f);
            offsetsStale = true;
        }
        hasMeasuredWidth_ = true;
        measuredWidth_ = inner.width;
    }
    float estimate = host->estimatedItemExtent();
    if (!(estimate > 0.0f) || !std::isfinite(estimate)) {
        estimate = kDefaultVariableExtent;
    }
    if (estimate != estimate_) {
        estimate_ = estimate;
        offsetsStale = true;
    }
    if (heights_.size() != total) {
        heights_.assign(total, -1.0f);
        offsetsStale = true;
    }
    if (offsetsStale || offsets_.size() != total + 1u) {
        rebuildOffsets(heights_, total, estimate_, offsets_);
    }

    std::size_t first = 0;
    std::size_t last = usable ? total : (std::min)(total, kUnboundedRows);
    if (viewport > 0.0f) {
        visibleWindowFromOffsets(offsets_, total, scrollOffset, viewport, host->overscan(), first,
                                 last);
    }

    float cross = 0.0f;
    const Size rowAvailable{inner.width, std::numeric_limits<float>::infinity()};
    for (int pass = 0; pass < kMaxWindowPasses; ++pass) {
        const bool rowsLost = children().empty() && last_ > first_;
        if (first != first_ || last != requestedLast_ || contentDirty_ || rowsLost) {
            realize(first, last);
            requestedLast_ = last;
            contentDirty_ = false;
            generation_ = generationValue();
        }

        cross = 0.0f;
        bool heightsChanged = false;
        for (std::size_t offset = 0; offset < children().size(); ++offset) {
            const Ref<Widget>& row = children()[offset];
            if (!row->participatesInLayout()) {
                continue;
            }
            const Size rowSize = detail::measureWidget(*row, rowAvailable);
            cross = detail::finiteMax(cross, rowSize.width);
            const std::size_t index = first_ + offset;
            if (index >= total) {
                continue;
            }
            const float measured = std::isfinite(rowSize.height)
                                       ? (std::max)(rowSize.height, 0.0f)
                                       : estimate_;
            const bool unknown = heights_[index] < 0.0f;
            if (unknown || std::abs(heights_[index] - measured) > 0.01f) {
                heights_[index] = measured;
                heightsChanged = true;
            }
        }
        if (heightsChanged) {
            rebuildOffsets(heights_, total, estimate_, offsets_);
        }

        if (!(viewport > 0.0f)) {
            break;
        }
        std::size_t desiredFirst = 0;
        std::size_t desiredLast = 0;
        visibleWindowFromOffsets(offsets_, total, scrollOffset, viewport, host->overscan(),
                                 desiredFirst, desiredLast);
        if (desiredFirst == first && desiredLast == last) {
            break;
        }
        std::size_t nextFirst = desiredFirst;
        std::size_t nextLast = desiredLast;
        if (nextLast > last) {
            // 实测比估计矮时窗口会变大；每轮至少多实例化当前窗口那么多行，避免一轮只
            // 挤进几行。正常尺寸数据通常一两轮就收敛。
            const std::size_t count = last > first ? last - first : 0u;
            const std::size_t grown =
                (std::min)(total, last + (std::max)(count, std::size_t{1}));
            nextLast = (std::max)(nextLast, grown);
        }
        first = nextFirst;
        last = nextLast;
        if (pass + 1 == kMaxWindowPasses) {
            break;
        }
    }

    // 最后一轮若收敛前就撞上趟数上限，至少把最终窗口实例化并测完，绝不留下空窗口。
    const bool pendingRowsLost = children().empty() && last_ > first_;
    if (first != first_ || last != requestedLast_ || contentDirty_ || pendingRowsLost) {
        realize(first, last);
        requestedLast_ = last;
        contentDirty_ = false;
        generation_ = generationValue();
        bool heightsChanged = false;
        cross = 0.0f;
        for (std::size_t offset = 0; offset < children().size(); ++offset) {
            const Ref<Widget>& row = children()[offset];
            if (!row->participatesInLayout()) {
                continue;
            }
            const Size rowSize = detail::measureWidget(*row, rowAvailable);
            cross = detail::finiteMax(cross, rowSize.width);
            const std::size_t index = first_ + offset;
            if (index >= total) {
                continue;
            }
            const float measured = std::isfinite(rowSize.height)
                                       ? (std::max)(rowSize.height, 0.0f)
                                       : estimate_;
            if (heights_[index] < 0.0f || std::abs(heights_[index] - measured) > 0.01f) {
                heights_[index] = measured;
                heightsChanged = true;
            }
        }
        if (heightsChanged) {
            rebuildOffsets(heights_, total, estimate_, offsets_);
        }
    }

    const float totalHeight = offsets_.size() == total + 1u ? offsets_[total] : 0.0f;
    const float width = std::isfinite(inner.width) ? inner.width : cross;
    return Size{width, totalHeight};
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
        const std::size_t index = first_ + offset;
        float top = extent_ > 0.0f ? static_cast<float>(index) * extent_ : 0.0f;
        float height = extent_;
        if (!variableMode_) {
            top = static_cast<float>(index) * extent_;
        } else if (index + 1 < offsets_.size()) {
            top = offsets_[index];
            height = offsets_[index + 1] - offsets_[index];
        } else if (index < heights_.size() && heights_[index] >= 0.0f) {
            top = static_cast<float>(index) * estimate_;
            height = heights_[index];
        } else {
            top = static_cast<float>(index) * estimate_;
            height = estimate_;
        }
        detail::arrangeWidget(*row, Rect{content.x, content.y + top, width, height});
    }
}

} // namespace jewel
