#pragma once

/// @file
/// @brief 图像画刷 `ImageBrush` 与九宫格、拉伸、平铺设置。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/graphics/bitmap.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/transform.hpp>

namespace jewel {

/// @brief 图像适应目标矩形的方式。
enum class Stretch {
    None,          ///< 保持原始尺寸。
    Fill,          ///< 拉伸填满，可能改变长宽比。
    Uniform,       ///< 等比缩放至完整放入。
    UniformToFill  ///< 等比缩放至填满，可能裁剪。
};

/// @brief 图像超出目标区域时的平铺方式。
enum class TileMode {
    None,   ///< 不平铺。
    Tile,   ///< 重复平铺。
    Mirror  ///< 镜像重复平铺。
};

/// @brief 图像采样插值方式。
enum class Interpolation {
    Nearest, ///< 最近邻，像素风格。
    Linear,  ///< 双线性。
    Cubic    ///< 三次插值。
};

/// @brief 缩放图像时保持不拉伸的四条边。
struct NineSlice {
    Thickness insets; ///< 四边内缩，单位 DIP。

    /// @brief 比较两个九宫格设置。
    /// @param[in] other 待比较的设置。
    /// @return 四边内缩相等时为 `true`。
    friend bool operator==(const NineSlice&, const NineSlice&) = default;
};

/// @brief 绘制图像的唯一入口。
///
/// 它拥有位图以及源矩形、拉伸/平铺行为、色调与采样方式。
struct ImageBrush {
    Bitmap image; ///< 图像位图。
    /// @brief 图像内的源矩形。
    ///
    /// 相对图像坐标，两轴范围 0–1；构建 `Brush` 时会被裁剪。
    Rect sourceRect{0.0f, 0.0f, 1.0f, 1.0f};
    Stretch stretch = Stretch::Fill;              ///< 拉伸方式。
    TileMode tile = TileMode::None;               ///< 平铺方式。
    NineSlice nineSlice{};                        ///< 九宫格设置。
    Interpolation interpolation = Interpolation::Linear; ///< 采样方式。
    /// @brief UV/纹理变换：镜像、旋转或平移采样位置。
    Transform2D transform;
    /// @brief 叠加在采样像素上的色调。
    Brush tint = SolidBrush{Color::fromArgb(0xFFFFFFFF)};

    /// @brief 转换为通用画刷。
    /// @return 持有本图像设置的画刷。
    operator Brush() const;

    /// @brief 比较两个图像画刷的全部设置。
    /// @param[in] other 待比较的画刷。
    /// @return 全部字段相等时为 `true`。
    friend bool operator==(const ImageBrush&, const ImageBrush&) = default;
};

} // namespace jewel
