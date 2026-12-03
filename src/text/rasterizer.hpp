#pragma once

/// @file
/// @brief FreeType 字形光栅化的内部接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// 输出灰度覆盖率、有符号距离场与彩色位图；每种格式都归一化为 8 位每通道。

#include <jewel/core/result.hpp>
#include <jewel/graphics/glyph_format.hpp>

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "text/font_types.hpp"

/// @brief 文本模块内部实现。
namespace jewel::detail {

/// @brief 已打开的字体面；定义在 `font_face.hpp`。
class FontFace;

/// @brief 轮廓本身在 FreeType SDF 位图中的编码值。
inline constexpr std::uint8_t kSdfZero = 128;
/// @brief FreeType SDF 渲染器默认的像素扩散范围。
///
/// `Rasterizer::setSdfSpread()` 修改后只影响之后的光栅化。
inline constexpr std::uint8_t kDefaultSdfSpread = 8;

/// @brief 把 SDF 字节换算成像素距离。
///
/// 按 FreeType 的约定，正值表示字形内部。
/// @param[in] value SDF 位图中的一个字节。
/// @param[in] spread 扩散范围，单位像素，必须与生成位图时一致。
/// @return 像素距离；轮廓为 0，内部为正。
inline float sdfValueToPixels(std::uint8_t value, std::uint8_t spread = kDefaultSdfSpread) {
    const float normalized = (static_cast<float>(value) - static_cast<float>(kSdfZero)) / 127.0f;
    return normalized * static_cast<float>(spread);
}

/// @brief 一个光栅化后的字形位图。
///
/// `left`/`top` 相对笔位以整像素放置位图，y 轴向下：基线以上的重音使 `top` 为负，
/// 基线以下的降部为正。
struct RasterizedGlyph {
    GlyphFormat format = GlyphFormat::Alpha8; ///< 实际产生的格式，可能与请求不同。
    std::uint32_t width = 0; ///< 位图宽度，单位像素。
    std::uint32_t height = 0; ///< 位图高度，单位像素。
    std::int32_t left = 0; ///< 位图左边缘相对笔位的水平偏移，单位像素。
    std::int32_t top = 0; ///< 位图上边缘相对笔位的垂直偏移，单位像素。
    std::vector<std::uint8_t> pixels; ///< 紧密排列的行，每像素 1 或 4 字节，取决于格式。

    /// @brief 判断字形是否没有位图。
    ///
    /// 空格与控制字符合法地产生空位图。
    /// @return 宽、高或像素数据为空时为 `true`。
    bool isEmpty() const noexcept { return width == 0 || height == 0 || pixels.empty(); }
};

/// @brief 为已打开的字体面光栅化字形。
///
/// FreeType 把可变字形状态保存在字体面上，因此每次调用都取共享的字体面互斥锁
/// （见 `face_lock.hpp`），字号随请求传入而不是作为持久设置。
class Rasterizer {
public:
    /// @brief 构造使用默认 SDF 扩散范围的光栅化器。
    Rasterizer() = default;

    /// @brief 光栅化一个字形。
    ///
    /// 请求彩色格式而字体只含向量彩色层时，结果退回 `Alpha8`，调用方应以返回的
    /// `format` 为准。
    /// @param[in] face 字体面，必须已成功打开。
    /// @param[in] glyphId 字形索引。
    /// @param[in] pixelSize 字号，单位设备像素，即 DIP 字号乘以 DPI 缩放。
    /// @param[in] format 请求的位图格式。
    /// @param[in] subpixelX 水平子像素偏移，单位为像素的小数部分，取值 [0, 1)。
    /// @param[in] subpixelY 垂直子像素偏移，单位为像素的小数部分，取值 [0, 1)。
    /// @return 光栅化结果；`face` 为空、`pixelSize` 非正或 FreeType 失败时返回错误。
    Result<RasterizedGlyph> rasterize(const std::shared_ptr<FontFace>& face,
                                      std::uint32_t glyphId,
                                      float pixelSize,
                                      GlyphFormat format,
                                      float subpixelX = 0.0f,
                                      float subpixelY = 0.0f);

    /// @brief 设置 SDF 扩散范围。
    /// @param[in] spread 扩散范围，单位像素；FreeType 会钳制到支持的范围。
    void setSdfSpread(std::uint8_t spread) noexcept { sdfSpread_ = spread; }

    /// @brief 当前的 SDF 扩散范围。
    /// @return 扩散范围，单位像素。
    std::uint8_t sdfSpread() const noexcept { return sdfSpread_; }

    /// @brief 子像素量化档数：结果按 1/4 像素分档。
    static constexpr int kSubpixelSteps = 4;

private:
    std::uint8_t sdfSpread_ = kDefaultSdfSpread;
};

} // namespace jewel::detail
