#include <jewel/ui/layout.hpp>

#include <algorithm>
#include <cstdint>
#include <utility>

#include "ui/layout_data.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {

namespace {

// 自定义控件可能在测量时嵌套布局另一棵树，返回或抛异常时都要恢复外层统计。
struct MeasurementScope {
    explicit MeasurementScope(std::size_t& count)
        : previous(std::exchange(detail::LayoutAccess::activeMeasurements, &count)) {}
    ~MeasurementScope() { detail::LayoutAccess::activeMeasurements = previous; }

    std::size_t* previous;
};

// DPI 是窗口属性，但每个控件都按它缓存测量结果，因此每轮布局前会给整棵树
// 打上标记。
std::size_t applyDpiScale(Widget& root, float dpiScale) {
    detail::WidgetAccess::setDpiScale(root, dpiScale);
    std::size_t nodes = 1;
    for (const Ref<Widget>& child : root.children()) {
        nodes += applyDpiScale(*child, dpiScale);
    }
    return nodes;
}

// 按前序记录节点及其子树，快照与结果使用相同下标。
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
    node.visibility = widget.visibility();
    node.availableSize = widget.measuredAvailableSize();
    node.desiredSize = widget.desiredSize();
    snapshot.nodes.push_back(node);

    LayoutNodeResult entry;
    entry.bounds = widget.layoutBounds();
    entry.contentBounds = node.padding.deflate(entry.bounds);
    entry.clip = widget.clipToBounds() ? parentClip.intersected(entry.bounds) : parentClip;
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

LayoutStats detail::LayoutAccess::layoutInPlace(Widget& root, Size availableSize, float dpiScale) {
    LayoutStats stats;
    stats.passes = 1;
    stats.nodes = applyDpiScale(root, dpiScale > 0.0f ? dpiScale : 1.0f);
    MeasurementScope scope(stats.measured);
    detail::measureWidget(root, availableSize);
    const Rect rootSlot{0.0f, 0.0f, availableSize.width, availableSize.height};
    detail::arrangeWidget(root, rootSlot);
    stats.reused = stats.nodes > stats.measured ? stats.nodes - stats.measured : 0u;
    return stats;
}

LayoutResult
LayoutEngine::layout(Widget& root, Size availableSize, float dpiScale, std::uint64_t themeVersion) {
    const LayoutStats pass = detail::LayoutAccess::layoutInPlace(root, availableSize, dpiScale);

    auto snapshotData = std::make_shared<detail::LayoutSnapshotData>();
    snapshotData->nodes.reserve(pass.nodes);
    snapshotData->availableSize = availableSize;
    snapshotData->dpiScale = root.dpiScale();
    snapshotData->themeVersion = themeVersion;

    auto resultData = std::make_shared<detail::LayoutResultData>();
    resultData->nodes.reserve(pass.nodes);
    const Rect viewport{0.0f, 0.0f, availableSize.width, availableSize.height};
    capture(root, viewport, *snapshotData, *resultData);
    resultData->size = Size{root.layoutBounds().width, root.layoutBounds().height};
    resultData->snapshot = snapshotData;

    ++stats_.passes;
    stats_.nodes = snapshotData->nodes.size();
    stats_.measured = pass.measured;
    stats_.reused = stats_.nodes > stats_.measured ? stats_.nodes - stats_.measured : 0u;

    snapshot_ = detail::LayoutAccess::adopt(std::move(snapshotData));
    return detail::LayoutAccess::adopt(std::move(resultData));
}

} // namespace jewel
