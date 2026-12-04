#pragma once

/// @file
/// @brief 虚线沿轮廓推进的内部接口。
///
/// `DashStyle` 回答“某个弧长是否在实线段内”，但把轮廓切成子路径需要知道每段实线的
/// 起止位置。两处共用同一份推进逻辑，虚线绘制与 `Path::dashed` 因此不会各算一套。
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <vector>

#include <jewel/graphics/dash_style.hpp>

namespace jewel::detail {

/// @brief 轮廓上的一段实线。
struct DashPiece {
    float begin = 0.0f; ///< 起点弧长，单位 DIP。
    float end = 0.0f;   ///< 终点弧长，单位 DIP。
    /// @brief 是否环绕起点
    ///
    /// 只在闭合轮廓上出现：`begin` 靠近轮廓末端、`end` 靠近起点，两点之间跨过接缝。
    bool wraps = false;
};

/// @brief 把虚线模式铺到长度为 `length` 的轮廓上。
///
/// 输出的实线段按弧长排序、互不重叠。闭合轮廓上跨过接缝的实线段被合并成一条
/// `wraps` 为真的记录，因此调用方可以把它画成一条连续的子路径，而不是两条在接缝处
/// 各自带端点的碎段。
/// @param[in] dash 虚线模式；空模式输出一条覆盖整条轮廓的记录。
/// @param[in] length 轮廓总长，单位 DIP。
/// @param[in] closed 轮廓是否闭合。
/// @param[in,out] out 接收结果的列表，先被清空。
void dashPieces(const DashStyle& dash, float length, bool closed, std::vector<DashPiece>& out);

} // namespace jewel::detail
