#pragma once

/// @file
/// @brief 基于字体层已打开的字体面进行 HarfBuzz 整形的内部接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// HarfBuzz 整形构建在字体层打开的 FreeType 字体面之上。

#include <jewel/core/result.hpp>
#include <jewel/text/font.hpp>

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "text/font_types.hpp"

/// @brief 文本模块内部实现。
namespace jewel::detail {

/// @brief 已打开的字体面；定义在 `font_face.hpp`。
class FontFace;

/// @brief 一个整形后的字形。
///
/// 位置单位为 DIP；`cluster` 是整形输入中的字节偏移，因此即使出现连字，
/// 光标与选区也能映射回 UTF-8 偏移。
struct ShapedGlyph {
    std::uint32_t glyphId = 0; ///< 字形索引，来自整形所用的字体面。
    std::uint32_t cluster = 0; ///< 所属簇在输入中的起始字节偏移。
    float xAdvance = 0.0f; ///< 水平步进，单位 DIP。
    float yAdvance = 0.0f; ///< 垂直步进，单位 DIP，自上而下的书写系统非零。
    float xOffset = 0.0f; ///< 相对笔位的水平偏移，单位 DIP。
    float yOffset = 0.0f; ///< 相对笔位的垂直偏移，单位 DIP。
};

/// @brief 一段连续文本的整形结果。
struct ShapedRun {
    /// @brief 按书写顺序排列的字形。
    std::vector<ShapedGlyph> glyphs;
    float advanceX = 0.0f; ///< 整段文本的水平总步进，单位 DIP。
    float advanceY = 0.0f; ///< 整段文本的垂直总步进，单位 DIP。
    bool hasMissingGlyphs = false; ///< 至少一个簇使用了 `.notdef` 时为 `true`。
};

/// @brief 通过 FreeType 桥用 HarfBuzz 整形文本。
///
/// 度量与字距来自之后负责光栅化的同一个字体面，避免两套数据不一致。
///
/// HarfBuzz 与 FreeType 都会触碰 `FT_Face`，而 `FT_Face` 不支持并发；整形器与
/// 光栅化器因此共用一把锁（见 `face_lock.hpp`），每次整形都会取锁。
class Shaper {
public:
    /// @brief 创建整形器。
    Shaper();

    /// @brief 销毁整形器并释放 HarfBuzz 资源。
    ~Shaper();

    /// @brief 禁止复制：内部持有 HarfBuzz 字体缓存。
    Shaper(const Shaper&) = delete;

    /// @brief 禁止复制赋值：内部持有 HarfBuzz 字体缓存。
    Shaper& operator=(const Shaper&) = delete;

    /// @brief 按 `font.size()` 指定的 DIP 字号整形 `utf8`。
    ///
    /// OpenType 特性取自 `font.features()`；`script` 为空时由 HarfBuzz 从文本
    /// 推断。返回的簇偏移对应 `utf8` 的字节位置。
    /// @param[in] face 提供度量与字形的字体面；必须已完成打开。
    /// @param[in] font 提供字号、特性与变体设置的字体请求。
    /// @param[in] utf8 待整形的 UTF-8 文本。
    /// @param[in] script 四字节 script 标签，例如 `"Latn"`；空表示自动推断。
    /// @return 整形结果；空文本返回空结果，`face` 为空、字号非正或整形失败时返回错误。
    Result<ShapedRun> shape(const std::shared_ptr<FontFace>& face,
                            const Font& font,
                            std::string_view utf8,
                            std::string_view script = {});

    /// @brief 丢弃缓存的 HarfBuzz 字体。
    ///
    /// 引擎执行 `clearCache()` 后必须调用，否则整形仍会引用旧的字体面。
    void clearCache();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel::detail
