#pragma once

/// @file
/// @brief 布局快照、布局结果与两趟布局引擎 `LayoutEngine`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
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

/// @brief 布局快照与结果的内部访问通道。
namespace detail {

/// @brief 布局引擎写入快照与结果的私有通道。
class LayoutAccess;

/// @brief `LayoutResult` 的共享载荷。
struct LayoutResultData;

/// @brief `LayoutSnapshot` 的共享载荷。
struct LayoutSnapshotData;

} // namespace detail

/// @brief 一个节点的布局输入，在 UI 线程捕获。
///
/// 快照从不指向控件：它是异步布局将要使用的数据（M7-S7.2），
/// 使布局趟在事后仍可检查并复现。
struct LayoutNode {
    TypeId type; ///< 节点类型标识。
    Thickness margin; ///< 外边距，单位 DIP。
    Thickness padding; ///< 内边距，单位 DIP。
    HorizontalAlignment horizontalAlignment = HorizontalAlignment::Stretch; ///< 水平对齐方式。
    VerticalAlignment verticalAlignment = VerticalAlignment::Stretch; ///< 垂直对齐方式。
    float minWidth = 0.0f; ///< 最小宽度，单位 DIP。
    float maxWidth = 0.0f; ///< 最大宽度，单位 DIP；0 表示不受限。
    float minHeight = 0.0f; ///< 最小高度，单位 DIP。
    float maxHeight = 0.0f; ///< 最大高度，单位 DIP；0 表示不受限。
    Visibility visibility = Visibility::Visible; ///< 可见性三态；`Collapsed` 不参与布局。
    Size availableSize; ///< 最近测量时父级提供的约束，尚未扣除外边距，单位 DIP。
    Size desiredSize; ///< 节点请求的尺寸，未含外边距，单位 DIP。
    std::uint32_t firstChild = 0; ///< 首个直接子节点的索引；没有子节点时不可解引用。
    std::uint32_t childCount = 0; ///< 直接子节点数；前序存储下相邻兄弟之间可能有后代节点。
};

/// @brief 布局输入构成的不可变树。
///
/// 复制开销很小，且可安全跨线程传递。
///
/// @par 生命周期
/// 快照与其源控件树解耦，控件树改变后旧快照仍然有效。
/// @par 线程安全
/// 线程安全。
class JEWEL_API LayoutSnapshot {
public:
    /// @brief 构造空快照。
    LayoutSnapshot() noexcept = default;

    /// @brief 快照是否包含节点。
    /// @return 已捕获到节点时为 `true`。
    bool isValid() const noexcept;

    /// @brief 前序遍历的节点列表，根为索引 0。
    /// @return 节点视图。
    std::span<const LayoutNode> nodes() const noexcept;

    /// @brief 根节点测量时使用的约束。
    /// @return 可用尺寸，单位 DIP。
    Size availableSize() const noexcept;

    /// @brief 该趟布局使用的 DPI 缩放。
    /// @return 每 DIP 的设备像素数。
    float dpiScale() const noexcept;

    /// @brief 该趟布局针对的主题版本。
    /// @return 主题修订号；主题尚未落地时为 0。
    std::uint64_t themeVersion() const noexcept;

private:
    friend class detail::LayoutAccess;
    std::shared_ptr<const detail::LayoutSnapshotData> data_;
};

/// @brief 一个节点最终得到的几何。
///
/// 索引与 `LayoutSnapshot::nodes()` 一一对应。
struct LayoutNodeResult {
    Rect bounds; ///< 在父节点坐标系中的排列矩形，单位 DIP。
    Rect contentBounds; ///< `bounds` 减去内边距后的内容矩形，单位 DIP。
    /// @brief 继承后的裁剪矩形。
    ///
    /// 根视口与所有 `clipToBounds` 祖先的交集，单位 DIP。
    Rect clip;
    /// @brief 内容在 `contentBounds` 内需要的范围。
    ///
    /// 当前快照记录内容盒尺寸，单位 DIP，不代表滚动容器的完整可滚动范围。
    Size scrollExtent;
};

/// @brief 一趟布局的不可变结果，索引与对应快照一一对应。
///
/// @par 生命周期
/// 结果持有自己的共享载荷，布局引擎开始下一趟后旧结果仍然有效。
/// @par 线程安全
/// 线程安全。
class JEWEL_API LayoutResult {
public:
    /// @brief 构造空结果。
    LayoutResult() noexcept = default;

    /// @brief 结果是否包含节点。
    /// @return 已记录到节点结果时为 `true`。
    bool isValid() const noexcept;

    /// @brief 前序遍历的节点结果列表。
    /// @return 节点结果视图。
    std::span<const LayoutNodeResult> nodes() const noexcept;

    /// @brief 根节点排列后的尺寸。
    /// @return 根尺寸，单位 DIP。
    Size size() const noexcept;

    /// @brief 该趟布局的输入。
    /// @return 与结果一一对应的快照。
    LayoutSnapshot snapshot() const noexcept;

private:
    friend class detail::LayoutAccess;
    std::shared_ptr<const detail::LayoutResultData> data_;
};

/// @brief 一趟布局的统计。
///
/// `measured` 根据树中累计测量次数的差值计算，`reused` 由节点数减去该差值估算。
/// 仅在同一棵树且节点集合稳定时比较；增删或更换节点后不能据此判断缓存命中率。
/// 相等比较逐字段进行。
struct LayoutStats {
    std::size_t passes = 0; ///< 已执行的布局趟数。
    std::size_t nodes = 0; ///< 最近一趟的节点数。
    std::size_t measured = 0; ///< 本趟与上一趟的树测量计数之差。
    std::size_t reused = 0; ///< 未重新测量的估计节点数，最小为 0。

    friend bool operator==(const LayoutStats&, const LayoutStats&) = default;
};

/// @brief 在控件树上执行两趟布局，并捕获该趟的快照与结果。
///
/// 测量按控件缓存：只有失效版本、可用尺寸或 DPI 缩放变化时才会重新测量。
/// 失效会向祖先传播，因此没有变化的树每个节点只需一次缓存探测。
///
/// 引擎本身只在 UI 线程运行；它产出的快照与结果不可变，可从其他线程读取。
///
/// @par 生命周期
/// 引擎不持有控件树；根控件必须在调用期间保持存活。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API LayoutEngine {
public:
    /// @brief 构造引擎；不持有任何控件树。
    LayoutEngine() = default;

    /// @brief 禁止复制：引擎持有上一趟的缓存与统计。
    LayoutEngine(const LayoutEngine&) = delete;

    /// @brief 禁止复制赋值：引擎持有上一趟的缓存与统计。
    LayoutEngine& operator=(const LayoutEngine&) = delete;

    /// @brief 在 `availableSize` 内测量并排列 `root`，随后捕获该趟的快照与结果。
    /// @param[in] root 控件树根，必须在本趟结束前保持存活。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @param[in] dpiScale 每 DIP 的设备像素数；非正值按 1 处理。
    /// @param[in] themeVersion 主题修订号，随快照保存以便事后核对。
    /// @return 本趟的布局结果。
    LayoutResult
    layout(Widget& root, Size availableSize, float dpiScale = 1.0f, std::uint64_t themeVersion = 0);

    /// @brief 最近一趟的统计。
    /// @return 统计数据的引用。
    const LayoutStats& stats() const noexcept { return stats_; }

    /// @brief 最近一趟的快照。
    /// @return 快照的引用。
    const LayoutSnapshot& snapshot() const noexcept { return snapshot_; }

private:
    LayoutSnapshot snapshot_;
    LayoutStats stats_;
    // 上一趟之前各控件测量计数器之和，用于在下一趟区分缓存命中与真实测量。
    std::uint64_t measureCounter_ = 0;
};

} // namespace jewel
