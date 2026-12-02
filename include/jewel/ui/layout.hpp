#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/widget.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace jewel {

namespace detail {
class LayoutAccess;
struct LayoutResultData;
struct LayoutSnapshotData;
} // namespace detail

/// Layout inputs of one node, captured on the UI thread.
///
/// A snapshot never points at a widget: it is the data an asynchronous layout will
/// work from (M7-S7.2), and it is what makes a layout pass inspectable and
/// reproducible after the fact.
struct LayoutNode {
    TypeId type;
    Thickness margin;
    Thickness padding;
    HorizontalAlignment horizontalAlignment = HorizontalAlignment::Stretch;
    VerticalAlignment verticalAlignment = VerticalAlignment::Stretch;
    float minWidth = 0.0f;
    float maxWidth = 0.0f;
    float minHeight = 0.0f;
    float maxHeight = 0.0f;
    bool visible = true;
    /// Constraint the node was measured with, margins already removed.
    Size availableSize;
    /// Size the node asked for, before margins.
    Size desiredSize;
    /// Children are contiguous starting at this index.
    std::uint32_t firstChild = 0;
    std::uint32_t childCount = 0;
};

/// Immutable tree of layout inputs. Copying is cheap and safe across threads.
class JEWEL_API LayoutSnapshot {
public:
    LayoutSnapshot() noexcept = default;

    bool isValid() const noexcept;
    /// Preorder node list; the root is node 0.
    std::span<const LayoutNode> nodes() const noexcept;
    /// Constraint the root was measured with.
    Size availableSize() const noexcept;
    float dpiScale() const noexcept;
    /// Identifies the theme revision the pass ran against; 0 until themes land.
    std::uint64_t themeVersion() const noexcept;

private:
    friend class detail::LayoutAccess;
    std::shared_ptr<const detail::LayoutSnapshotData> data_;
};

/// Geometry one node ended up with. Index parallel to `LayoutSnapshot::nodes()`.
struct LayoutNodeResult {
    /// Arranged rectangle in the parent's coordinates.
    Rect bounds;
    /// `bounds` minus the node's padding.
    Rect contentBounds;
    /// Inherited clip, i.e. the root viewport intersected with every
    /// `clipToBounds` ancestor.
    Rect clip;
    /// Extent the content needs inside `contentBounds`; the padding box size until
    /// scrollers exist.
    Size scrollExtent;
};

/// Immutable result of one layout pass, index parallel to its snapshot.
class JEWEL_API LayoutResult {
public:
    LayoutResult() noexcept = default;

    bool isValid() const noexcept;
    std::span<const LayoutNodeResult> nodes() const noexcept;
    /// Arranged size of the root, in DIP.
    Size size() const noexcept;
    /// Inputs the pass ran on.
    LayoutSnapshot snapshot() const noexcept;

private:
    friend class detail::LayoutAccess;
    std::shared_ptr<const detail::LayoutResultData> data_;
};

/// What one pass did. `measured` counts nodes whose control measure actually ran,
/// `reused` the ones served from the measurement cache.
struct LayoutStats {
    std::size_t passes = 0;
    std::size_t nodes = 0;
    std::size_t measured = 0;
    std::size_t reused = 0;

    friend bool operator==(const LayoutStats&, const LayoutStats&) = default;
};

/// Runs the two pass layout over a widget tree and captures its snapshot and
/// result.
///
/// Measurement is cached per widget: a node is measured again only when its
/// invalidation version, its available size or the DPI scale changed. Invalidation
/// propagates to ancestors, so an unchanged tree costs one cache probe per node.
class JEWEL_API LayoutEngine {
public:
    LayoutEngine() = default;

    LayoutEngine(const LayoutEngine&) = delete;
    LayoutEngine& operator=(const LayoutEngine&) = delete;

    /// Measures and arranges `root` inside `availableSize`, then captures the
    /// snapshot and result of the pass.
    LayoutResult
    layout(Widget& root, Size availableSize, float dpiScale = 1.0f, std::uint64_t themeVersion = 0);

    /// Stats of the most recent pass.
    const LayoutStats& stats() const noexcept { return stats_; }

    /// Snapshot of the most recent pass.
    const LayoutSnapshot& snapshot() const noexcept { return snapshot_; }

private:
    LayoutSnapshot snapshot_;
    LayoutStats stats_;
    /// Sum of the widgets' measure counters before the last pass, so the next pass
    /// can tell cache hits from real measurements.
    std::uint64_t measureCounter_ = 0;
};

} // namespace jewel
