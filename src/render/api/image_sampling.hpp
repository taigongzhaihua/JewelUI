#pragma once

/// @file
/// @brief 图像画刷的内部接口：把 `ImageBrush` 折算成逐实例采样参数
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/image_brush.hpp>

#include <cstdint>
#include <optional>

/// @brief 渲染层：把图像画刷折算成逐实例采样参数
namespace jewel::render {

/// @brief 目标落在源矩形之外时丢弃该片元
///
/// `Stretch::None`/`Uniform` 让图像只占据目标的一部分，这部分之外的片元必须透明，
/// 而不是把边缘像素拉长。
inline constexpr std::uint32_t kImageFlagClipToSource = 1u << 0;
/// @brief 按最近邻采样
///
/// 采样器是线性过滤的，着色器把 UV 对齐到纹素中心即可得到最近邻。
inline constexpr std::uint32_t kImageFlagNearest = 1u << 1;

/// @brief 一个图像画刷的逐实例采样参数
///
/// 与 `InstanceData` 的六个 `image*` 字段一一对应：着色器只做纯算术，所有与位图
/// 尺寸、目标尺寸有关的决定都在这里算好，压平结果因此可以缓存与单测。
struct ImageSampling {
    float rect[4] = {0.0f, 0.0f, 1.0f, 1.0f}; ///< 源矩形 u0、v0、u1、v1，归一化。
    /// @brief 拉伸适配的缩放、平铺方式与标志位
    ///
    /// x、y 是把目标归一化坐标换算到图像坐标的缩放；z 是 `TileMode` 的数值；
    /// w 是 `kImageFlag*` 位掩码。
    float scale[4] = {1.0f, 1.0f, 0.0f, 0.0f};
    float breaks[4] = {0.0f, 1.0f, 0.0f, 1.0f};   ///< 九宫格目标断点 x1、x2、y1、y2。
    float source[4] = {0.0f, 1.0f, 0.0f, 1.0f};   ///< 九宫格源断点 x1、x2、y1、y2。
    float transform[4] = {1.0f, 0.0f, 0.0f, 1.0f}; ///< 画刷变换线性部分 m11、m12、m21、m22。
    float offset[4] = {0.0f, 0.0f, 0.0f, 0.0f};    ///< 画刷平移 dx、dy，位图像素宽、高。
};

/// @brief 计算 `brush` 画进 `destination` 时的采样参数
///
/// 拉伸适配、九宫格与平铺都折算进返回值，着色器因此只需要一条换算链。九宫格只在
/// `Stretch::Fill` 下生效：其他拉伸方式已经改变了图像的物理尺寸，再分段会让四角
/// 与源像素不再一一对应。
/// @param[in] brush 图像画刷。
/// @param[in] destination 目标矩形，单位 DIP。
/// @return 采样参数；位图为空、源矩形退化或目标退化时返回 `std::nullopt`。
std::optional<ImageSampling> describeImageSampling(const ImageBrush& brush, Rect destination);

} // namespace jewel::render
