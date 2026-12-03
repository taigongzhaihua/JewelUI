#pragma once

/// @file
/// @brief FreeType 字体面包装的内部接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// 所有触碰 `FT_Face` 的代码都位于本头文件之后，公开头文件因此不会出现任何
// FreeType 类型。

#include <ft2build.h>

#include "text/font_types.hpp"
#include FT_FREETYPE_H

#include <jewel/core/result.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

/// @brief 文本模块内部实现。
namespace jewel::detail {

/// @brief 一个已打开的字体面。
///
/// 同一文件的所有字体面共享字节块，加载整个字族不会重复保存文件内容。
///
/// `FT_Face` 不支持并发：并发光栅化的调用方不得同时使用同一个字体面。打开时
/// 计算一次度量与风格信息，之后只读。
class FontFace {
public:
    /// @brief 关闭字体面并释放 FreeType 资源。
    ~FontFace();

    /// @brief 禁止复制：内部持有独占的 `FT_Face`。
    FontFace(const FontFace&) = delete;

    /// @brief 禁止复制赋值：内部持有独占的 `FT_Face`。
    FontFace& operator=(const FontFace&) = delete;

    /// @brief 打开 `blob` 中索引为 `faceIndex` 的字体面。
    ///
    /// `blobName` 只用于错误消息：文件路径或内存块的描述。
    /// @param[in] blob 字体文件内容；与同文件的其他字体面共享所有权。
    /// @param[in] faceIndex 字体集合中的面索引，单面文件为 0。
    /// @param[in] blobName 错误消息中显示的字体名。
    /// @return 打开的字体面；数据为空或 FreeType 打不开时返回错误。
    static Result<std::shared_ptr<FontFace>>
    open(std::shared_ptr<const std::vector<std::byte>> blob,
         std::uint32_t faceIndex,
         std::string_view blobName);

    /// @brief 直接访问底层 `FT_Face`。
    ///
    /// 调用方必须持有 `face_lock.hpp` 中的互斥锁，并自行保证句柄不会在使用
    /// 期间被销毁。
    /// @return 底层句柄；对象始终来自成功打开，因此不为空。
    FT_Face raw() const noexcept { return face_; }

    /// @brief 字体自身报告的字族名。
    /// @return 字族名；字体没有名称时为空字符串。
    const std::string& familyName() const noexcept { return familyName_; }

    /// @brief 字体自身报告的风格名。
    /// @return 风格名；字体没有名称时为空字符串。
    const std::string& styleName() const noexcept { return styleName_; }

    /// @brief 打开时读取的风格轴。
    /// @return 风格轴的引用，生命周期与字体面相同。
    const FaceStyleInfo& style() const noexcept { return style_; }

    /// @brief 判断字体面是否有可用的字符映射表。
    ///
    /// 极少数字体没有 Unicode 字符映射表，此时任何码位都不被覆盖。
    /// @return 存在可用的字符映射表时为 `true`。
    bool hasCharmap() const noexcept { return hasCharmap_; }

    /// @brief 判断字体面是否包含彩色字形。
    /// @return 含彩色字形时为 `true`。
    bool hasColor() const noexcept { return hasColor_; }

    /// @brief 判断字体面是否为可缩放字体。
    /// @return 可缩放时为 `true`；位图字体返回 `false`。
    bool isScalable() const noexcept { return scalable_; }

    /// @brief 每个 em 的设计单位数。
    /// @return 设计单位数；位图字体或数据缺失时为 0。
    std::uint16_t unitsPerEm() const noexcept { return unitsPerEm_; }

    /// @brief 码位对应的字形索引。
    /// @param[in] codepoint 待查询的码位。
    /// @return 字形索引；字体面没有该字形时返回 0。
    std::uint32_t glyphIndex(char32_t codepoint) const noexcept;

    /// @brief 判断字体面能否为该码位提供真实字形。
    /// @param[in] codepoint 待查询的码位。
    /// @return 字形索引非零时为 `true`。
    bool covers(char32_t codepoint) const noexcept { return glyphIndex(codepoint) != 0; }

    /// @brief 可缩放字体面按字号换算的垂直度量。
    struct VerticalMetrics {
        float ascender = 0.0f; ///< 基线以上的高度，单位像素。
        float descender = 0.0f; ///< 基线以下的高度，正数，单位像素。
        float lineGap = 0.0f; ///< FreeType 建议的额外行距，单位像素。
    };

    /// @brief 按 `pixelSize` 换算的垂直度量。
    /// @param[in] pixelSize 字号，单位设备像素。
    /// @return 该字号的垂直度量；位图字体或 `pixelSize` 非正时全为 0。
    VerticalMetrics verticalMetrics(float pixelSize) const noexcept;

    /// @brief 装饰线需要的尺寸。
    struct DecorationMetrics {
        float underlinePosition = 0.0f; ///< 基线到下划线上沿的距离，正数表示在基线下方。
        float underlineThickness = 0.0f; ///< 下划线厚度，单位像素。
        float xHeight = 0.0f; ///< 小写 x 的高度；删除线默认穿过其中点。
    };

    /// @brief 按 `pixelSize` 换算的装饰线尺寸。
    ///
    /// 字体缺少 `post` 或 OS/2 条目时对应字段为 0，文本布局据此退回按字号
    /// 计算的常量。
    /// @param[in] pixelSize 字号，单位设备像素。
    /// @return 该字号的装饰线尺寸；位图字体或 `pixelSize` 非正时全为 0。
    DecorationMetrics decorationMetrics(float pixelSize) const noexcept;

private:
    /// @brief 构造未打开的字体面；只由 `open()` 使用。
    FontFace() = default;

    FT_Face face_ = nullptr;
    std::shared_ptr<const std::vector<std::byte>> blob_;
    std::string familyName_;
    std::string styleName_;
    FaceStyleInfo style_;
    bool hasCharmap_ = false;
    bool hasColor_ = false;
    bool scalable_ = false;
    std::uint16_t unitsPerEm_ = 0;
};

} // namespace jewel::detail
