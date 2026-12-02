#include <jewel/ui/layout.hpp>

#include <algorithm>
#include <cstdint>
#include <utility>

#include "ui/layout_data.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {

namespace {

/// Sum of the measure counters of a subtree: how many control measures ran for it.
std::uint64_t measureCountOf(const Widget& root) {
    std::uint64_t total = root.measureCount();
    for (const Ref<Widget>& child : root.children()) {
        total += measureCountOf(*child);
    }
    return total;
}

/// DPI is a property of the window, but every widget caches its measurements
/// against it, so the whole tree is stamped before a pass.
void applyDpiScale(Widget& root, float dpiScale) {
    detail::WidgetAccess::setDpiScale(root, dpiScale);
    for (const Ref<Widget>& child : root.children()) {
        applyDpiScale(*child, dpiScale);
    }
}

Rect intersect(Rect lhs, Rect rhs) {
    const float left = std::max(lhs.x, rhs.x);
    const float top = std::max(lhs.y, rhs.y);
    const float right = std::min(lhs.right(), rhs.right());
    const float bottom = std::min(lhs.bottom(), rhs.bottom());
    return Rect{left, top, std::max(right - left, 0.0f), std::max(bottom - top, 0.0f)};
}

Rect deflate(Rect rect, Thickness inset) {
    const float width = std::max(rect.width - inset.left - inset.right, 0.0f);
    const float height = std::max(rect.height - inset.top - inset.bottom, 0.0f);
    return Rect{rect.x + inset.left, rect.y + inset.top, width, height};
}

/// Records one node and its subtree. Children get contiguous indices, which is
/// what lets `LayoutResult` address nodes without widget pointers.
void capture(const Widget& widget,
             Rect parentClip,
             detail::LayoutSnapshotData& snapshot,
             detail::LayoutResultData& result) {
    const auto index = static_cast<std::uint32_t>(snapshot.nodes.size());

    LayoutNode node;
    node.type = widget.typeId();
    node.margin = widget.margin();
    node.padding = widget.padding();
    node.horizontalAlignment = widget.horizontalAlignment();
    node.verticalAlignment = widget.verticalAlignment();
    node.minWidth = widget.minWidth();
    node.maxWidth = widget.maxWidth();
    node.minHeight = widget.minHeight();
    node.maxHeight = widget.maxHeight();
    node.visible = widget.isVisible();
    node.availableSize = widget.measuredAvailableSize();
    node.desiredSize = widget.desiredSize();
    snapshot.nodes.push_back(node);

    LayoutNodeResult entry;
    entry.bounds = widget.layoutBounds();
    entry.contentBounds = deflate(entry.bounds, node.padding);
    entry.clip = widget.clipToBounds() ? intersect(parentClip, entry.bounds) : parentClip;
    entry.scrollExtent = Size{entry.contentBounds.width, entry.contentBounds.height};
    result.nodes.push_back(entry);

    const Rect childClip = entry.clip;
    const auto firstChild = static_cast<std::uint32_t>(snapshot.nodes.size());
    const std::span<const Ref<Widget>> children = widget.children();
    for (const Ref<Widget>& child : children) {
        capture(*child, childClip, snapshot, result);
    }
    // Read the slot back by index: the vectors may have reallocated during the
    // recursion, so references into them are not stable.
    snapshot.nodes[index].firstChild = firstChild;
    snapshot.nodes[index].childCount = static_cast<std::uint32_t>(children.size());
}

} // namespace

LayoutResult
LayoutEngine::layout(Widget& root, Size availableSize, float dpiScale, std::uint64_t themeVersion) {
    ++stats_.passes;
    const float scale = dpiScale > 0.0f ? dpiScale : 1.0f;
    applyDpiScale(root, scale);

    detail::measureWidget(root, availableSize);
    const Rect rootSlot{0.0f, 0.0f, availableSize.width, availableSize.height};
    detail::arrangeWidget(root, rootSlot);

    auto snapshotData = std::make_shared<detail::LayoutSnapshotData>();
    snapshotData->availableSize = availableSize;
    snapshotData->dpiScale = scale;
    snapshotData->themeVersion = themeVersion;

    auto resultData = std::make_shared<detail::LayoutResultData>();
    const Rect viewport{0.0f, 0.0f, availableSize.width, availableSize.height};
    capture(root, viewport, *snapshotData, *resultData);
    resultData->size = Size{root.layoutBounds().width, root.layoutBounds().height};
    resultData->snapshot = snapshotData;

    stats_.nodes = snapshotData->nodes.size();
    const std::uint64_t counter = measureCountOf(root);
    stats_.measured = static_cast<std::size_t>(counter - measureCounter_);
    stats_.reused = stats_.nodes > stats_.measured ? stats_.nodes - stats_.measured : 0u;
    measureCounter_ = counter;

    snapshot_ = detail::LayoutAccess::adopt(std::move(snapshotData));
    return detail::LayoutAccess::adopt(std::move(resultData));
}

} // namespace jewel
