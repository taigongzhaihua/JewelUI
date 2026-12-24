#pragma once

/// @file
/// @brief 从 `TextLayout` 到渲染场景的桥接接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// 通过 `GlyphCache` 光栅化布局中的字形，产出字形条目以及它们采样的图集页面。
// 合成器只构建字形条目，在帧末统一生成页面快照。

#include <jewel/core/result.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/text/text_layout.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <render/api/scene.hpp>
#include <vector>

#include "text/rasterizer.hpp"

/// @brief 文本模块内部实现。
namespace jewel::detail {

/// @brief 字形缓存；定义在 `glyph_cache.hpp`。
class GlyphCache;

/// @brief 文本绘制选项。
///
/// `format` 只是请求值：只能以其他格式产出的字形会在结果条目上报告实际格式，
/// 条目因此可能被拆分。
struct TextPaintOptions {
    GlyphFormat format = GlyphFormat::Alpha8; ///< 请求的光栅化格式。
    Color color{1.0f, 1.0f, 1.0f, 1.0f}; ///< 每个字形统一使用的不透明画刷颜色。
    std::optional<Rect> clip; ///< 场景空间中的轴对齐裁剪；空表示不裁剪。
};

/// @brief 一块文本产生的场景数据。
struct TextSceneData {
    std::vector<render::GlyphItem> items; ///< 按提交顺序排列的字形条目。
    std::vector<render::AtlasPageSnapshot> pages; ///< 字形条目采样的图集页面，按上传顺序排列。
    std::size_t blankGlyphs = 0; ///< 没有位图的字形数（空格、控制字符）。
    std::size_t glyphs = 0; ///< 实际放入场景的字形数。
};

/// @brief 构建字形条目，不复制图集像素，返回的 pages 为空。
/// @param[in] layout 待绘制的布局。
/// @param[in,out] cache 接收光栅化字形的缓存。
/// @param[in] origin 布局左上角位置，单位 DIP。
/// @param[in] options 光栅化格式、颜色与裁剪。
/// @return 字形条目和计数，或光栅化错误。
Result<TextSceneData> buildTextRuns(const TextLayout& layout,
                                    GlyphCache& cache,
                                    Point origin,
                                    const TextPaintOptions& options);

/// @brief 把布局放到 `origin` 并把每个字形光栅化进场景数据，包含页面快照。
///
/// 布局左上角位于 `origin`，单位为场景 DIP；字形按布局的 DPI 缩放光栅化。
/// 没有位图的字形只计数，不产生条目；格式与裁剪相同的相邻字形合并进同一条目。
/// @param[in] layout 待绘制的布局；未布局时返回空场景。
/// @param[in,out] cache 字形缓存；未命中时会写入新光栅化的字形。
/// @param[in] origin 布局左上角在场景中的位置，单位 DIP。
/// @param[in] options 光栅化格式、颜色与裁剪。
/// @return 场景数据；图集页面无尺寸或字形光栅化失败时返回错误。
Result<TextSceneData> buildTextScene(const TextLayout& layout,
                                     GlyphCache& cache,
                                     Point origin,
                                     const TextPaintOptions& options = {});

/// @brief 页面在图集纹理数组中的层号。
///
/// 同一格式的页面按创建顺序编号，并钳制到 `render::kMaxAtlasLayers - 1`；
/// 页面不存在时返回 0。
/// @param[in] cache 提供图集的字形缓存。
/// @param[in] pageId 页面 id。
/// @return 层号，范围 0 到 `render::kMaxAtlasLayers - 1`。
std::uint32_t atlasLayer(const GlyphCache& cache, std::uint32_t pageId);

/// @brief 按当前状态为图集页面生成快照。
///
/// 快照携带像素副本；一帧内光栅化多个布局时必须在最后一个布局之后取样，
/// 否则会漏掉之后加入的字形。
/// @param[in] cache 提供图集的字形缓存。
/// @param[in] pageId 页面 id。
/// @return 页面快照；页面不存在时为空。
std::optional<render::AtlasPageSnapshot> snapshotAtlasPage(const GlyphCache& cache,
                                                           std::uint32_t pageId);

} // namespace jewel::detail
