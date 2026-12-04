#pragma once

/// @file
/// @brief `SvgDocument` 背后的共享数据。
///
/// 公开头文件只前向声明 `SvgData`；解析器与访问入口通过它共享同一份不可变内容。
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <string>
#include <vector>

#include <jewel/graphics/svg_document.hpp>

namespace jewel::detail {

/// @brief 解析结果的全部内容。
struct SvgData {
    std::vector<SvgItem> items;        ///< 按文档顺序排列的可绘制元素。
    Rect declaredViewBox;              ///< `viewBox` 属性声明的范围；未声明时为空。
    Rect contentBounds;                ///< 所有元素几何的并集，用户坐标。
    Size declaredSize;                 ///< `width`/`height` 属性；未声明时为零。
    bool hasDeclaredSize = false;      ///< `declaredSize` 是否来自文档。
    SvgAspectRatio aspectRatio;        ///< `preserveAspectRatio` 的取值。
    std::vector<std::string> warnings; ///< 解析期告警。
};

} // namespace jewel::detail
