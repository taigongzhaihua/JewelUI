#pragma once

/// @file
/// @brief 路径距离场的 CPU 烘焙与缓存（渲染层内部）。
///
/// 解析形状靠闭式距离函数，任意路径没有闭式解，因此把距离烘焙进贴图：着色器采样后
/// 得到的就是 `Path::distance` 的近似值，填充、描边与命中测试因此共享同一份几何。
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <cstddef>
#include <memory>

#include <jewel/graphics/bitmap.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/path.hpp>

namespace jewel::render {

/// @brief 烘焙好的路径距离场
///
/// 位图每个像素是 RGBA8，只有 `A` 通道有意义：它线性存放有符号距离，0.5 表示边界。
/// 之所以用 `A` 通道而不是 `R`，是因为颜色纹理是 sRGB 格式，RGB 通道会被硬件解码，
/// 而 alpha 通道是线性的。
struct PathSdf {
    Bitmap bitmap;      ///< 距离场贴图。
    Rect cover;         ///< 贴图覆盖的局部 DIP 范围。
    float range = 1.0f; ///< 距离编码范围，单位 DIP。
};

/// @brief 距离编码：把有符号距离线性映射到 [0, 1]。
///
/// 边界为 0.5，±range 映射到 0 与 1。线性编码保证双线性过滤直接插值有符号距离本身，
/// 不会因为平方根插值误差让直边出现周期性厚度抖动。
/// @param[in] distance 有符号距离，单位 DIP。
/// @param[in] range 编码范围，单位 DIP。
/// @return 归一化值，落在 [0, 1]。
float encodeDistance(float distance, float range) noexcept;

/// @brief 把路径烘焙成距离场。
///
/// 覆盖范围是路径包围盒向外扩 `range`，纹素边长取 `texelDip`；两者一起决定贴图
/// 尺寸，超过内部上限时按比例放大纹素，避免单个路径吃掉过多显存。
/// @param[in] path 待烘焙的路径。
/// @param[in] texelDip 纹素边长，单位 DIP。
/// @param[in] range 距离编码范围，单位 DIP。
/// @return 烘焙结果；路径为空或参数非法时为空指针。
std::shared_ptr<const PathSdf> bakePathSdf(const Path& path, float texelDip, float range);

/// @brief 取得缓存的烘焙结果，未命中时现场烘焙。
///
/// 同一个路径、同样的纹素与范围在缓存有效期内只烘焙一次。
/// @param[in] path 待烘焙的路径。
/// @param[in] texelDip 纹素边长，单位 DIP。
/// @param[in] range 距离编码范围，单位 DIP。
/// @return 烘焙结果；路径为空或参数非法时为空指针。
std::shared_ptr<const PathSdf> pathSdfFor(const Path& path, float texelDip, float range);

/// @brief 清空缓存，用于测试与内存压力。
void clearPathSdfCache() noexcept;

/// @brief 当前缓存的条目数。
/// @return 条目数量，不大于容量。
std::size_t pathSdfCacheSize() noexcept;

} // namespace jewel::render
