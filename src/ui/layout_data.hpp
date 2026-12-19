#pragma once

/// @file
/// @brief 布局快照与布局结果背后数据的内部接口。
///
/// 公开头文件只前向声明这些载荷，并通过友元声明访问入口类。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/ui/layout.hpp>

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

/// @brief 布局数据的内部实现细节
namespace jewel::detail {

/// @brief `LayoutSnapshot` 背后的不可变数据
struct LayoutSnapshotData {
    std::vector<LayoutNode> nodes; ///< 布局树节点，按遍历顺序。
    Size availableSize; ///< 可用尺寸，单位 DIP。
    float dpiScale = 1.0f; ///< DPI 缩放，默认 1。
    std::uint64_t themeVersion = 0; ///< 主题版本号，默认 0。
};

/// @brief `LayoutResult` 背后的数据
///
/// 持有快照的共享指针，因此结果的存活期可以长于产生它的快照句柄。
struct LayoutResultData {
    std::vector<LayoutNodeResult> nodes; ///< 各节点的最终布局。
    Size size; ///< 根节点的最终尺寸，单位 DIP。
    std::shared_ptr<const LayoutSnapshotData> snapshot; ///< 产生该结果的快照。
};

/// @brief 布局数据的访问入口
///
/// `LayoutSnapshot` 与 `LayoutResult` 在公开头文件中只持有不透明指针，
/// 本类负责取出数据或重新组装句柄。
/// @par 生命周期
/// 返回的指针只在对应句柄存活期间有效。
class LayoutAccess {
public:
    /// @brief 直接在控件树上布局，不创建快照；返回布局前的节点数和本趟测量统计。
    /// @param[in,out] root 布局根节点。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @param[in] dpiScale 每 DIP 对应的设备像素数。
    /// @return 本趟统计，节点数不含测量期间新挂载的子项。
    static LayoutStats layoutInPlace(Widget& root, Size availableSize, float dpiScale);

    /// @brief 仅在当前线程执行布局期间记录真实测量，缓存命中不计入。
    static inline thread_local std::size_t* activeMeasurements = nullptr;

    /// @brief 取得快照数据
    /// @param[in] snapshot 目标快照。
    /// @return 数据指针；空快照返回 `nullptr`。
    static const LayoutSnapshotData* get(const LayoutSnapshot& snapshot) noexcept {
        return snapshot.data_.get();
    }

    /// @brief 取得结果数据
    /// @param[in] result 目标结果。
    /// @return 数据指针；空结果返回 `nullptr`。
    static const LayoutResultData* get(const LayoutResult& result) noexcept {
        return result.data_.get();
    }

    /// @brief 用已有数据构造快照句柄
    /// @param[in] data 快照数据，所有权转交返回的句柄。
    /// @return 引用 `data` 的快照；`data` 为空时返回空快照。
    static LayoutSnapshot adopt(std::shared_ptr<const LayoutSnapshotData> data) {
        LayoutSnapshot snapshot;
        snapshot.data_ = std::move(data);
        return snapshot;
    }

    /// @brief 用已有数据构造结果句柄
    /// @param[in] data 结果数据，所有权转交返回的句柄。
    /// @return 引用 `data` 的结果；`data` 为空时返回空结果。
    static LayoutResult adopt(std::shared_ptr<const LayoutResultData> data) {
        LayoutResult result;
        result.data_ = std::move(data);
        return result;
    }
};

} // namespace jewel::detail
