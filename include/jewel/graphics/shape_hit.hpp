#pragma once

/// @file
/// @brief 形状命中：一个点落在形状的填充区、边界带还是外面。
///
/// 命中与绘制共用同一个 `Shape`：`Shape::distance()` 同时回答「在不在里面」和
/// 「离边界多远」，因此细线描边、图标边缘这些填充区够不着的部位也能被点中。
///
/// 只有几何层面能回答的部位出现在这里；`Text` 与 `Image` 由显示对应内容的控件在
/// 自己的 `hitTestCore()` 里报告。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>

#include <jewel/core/export.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>

namespace jewel {

/// @brief 点落在控件的哪个部位。
enum class HitPart : std::uint8_t {
    None,   ///< 没有命中。
    Fill,   ///< 形状的填充区。
    Stroke, ///< 形状的边界带（描边、图标线条）。
    Border, ///< 四边独立边框，由边框控件自行报告。
    Text,   ///< 文本行盒，由文本控件自行报告。
    Image   ///< 图像内容，由图像控件自行报告。
};

/// @brief 判断点落在形状的哪个部位。
///
/// 内部为 `HitPart::Fill`；内部之外但离边界不超过 `tolerance` 时为
/// `HitPart::Stroke`——细线描边因此点得中，而形状周围的留白仍然点不中。
/// @param[in] shape 目标形状，`point` 使用它的局部坐标。
/// @param[in] point 查询点，单位 DIP。
/// @param[in] tolerance 边界带宽度，单位 DIP；负值按 0 处理。
/// @return 命中的部位；空形状一律返回 `HitPart::None`。
JEWEL_API HitPart hitTestShape(const Shape& shape, Point point, float tolerance = 0.0f) noexcept;

} // namespace jewel
