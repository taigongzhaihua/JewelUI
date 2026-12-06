#pragma once

/// @file
/// @brief `TextLayout` 内部载荷的定义。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// 公开头文件只前向声明载荷，painter 需要的几何信息因此不会出现在公开头文件的
// 类型列表中。

#include <jewel/text/text_layout.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

/// @brief 文本模块内部实现。
namespace jewel::detail {

/// @brief 已打开的字体面；定义在 `font_face.hpp`。
class FontFace;

/// @brief 一个已定位的字形。
///
/// `dx` 是簇内偏移，`dy` 是相对基线的偏移，单位均为 DIP；painter 再加上簇位置，
/// 因此整块文本移动时不必重排布局。
struct LayoutGlyph {
    std::shared_ptr<FontFace> face; ///< 渲染该字形的字体面；共享所有权。
    std::uint32_t glyphId = 0; ///< 字形索引。
    std::uint32_t clusterIndex = 0; ///< 所属簇在 `LayoutData::clusters` 中的下标。
    float dx = 0.0f; ///< 簇内水平偏移，单位 DIP。
    float dy = 0.0f; ///< 相对基线的垂直偏移，单位 DIP。
};

/// @brief 一个已整形的簇。
///
/// 簇可以是一个字形、一个连字，或整形器保持在一起的字素组合。簇边界是唯一的
/// 光标位置，命中测试因此与绘制保持一致。
struct LayoutCluster {
    std::uint32_t beginByte = 0; ///< 起始字节偏移，包含。
    std::uint32_t endByte = 0; ///< 结束字节偏移，不包含。
    float x = 0.0f; ///< 相对行首的水平位置，单位 DIP。
    float advance = 0.0f; ///< 步进，单位 DIP。
    float baseline = 0.0f; ///< 所在行的基线，从块顶部算起，单位 DIP。
    std::uint32_t firstGlyph = 0; ///< 首个字形在 `LayoutData::glyphs` 中的下标。
    std::uint32_t glyphCount = 0; ///< 该簇的字形数量。
    bool isSpace = false; ///< 簇为可悬挂的空白。
};

/// @brief 一行的簇区间，与 `LayoutData::lines` 平行。
struct LayoutLineRange {
    std::uint32_t firstCluster = 0; ///< 首个簇的下标，包含。
    std::uint32_t clusterCount = 0; ///< 该行的簇数量。
};

/// @brief 一次文本布局的完整内部载荷。
///
/// 只提供带参数的构造函数：默认构造会走 `TextStyle` 的默认字体（`Font::systemUI`），
/// 而那份样式随即被真正的样式覆盖，等于每次布局白构造一个字体。
struct LayoutData {
    /// @brief 用已经解析好的参数直接组装载荷，不触碰任何默认样式。
    /// @param[in] textValue 参与布局的原始 UTF-8 文本。
    /// @param[in] styleValue 布局使用的样式。
    /// @param[in] width 行宽上限，单位 DIP。
    /// @param[in] scale 布局时使用的 DPI 缩放。
    /// @param[in] hash 缓存键哈希。
    LayoutData(std::string textValue,
               TextStyle styleValue,
               float width,
               float scale,
               std::size_t hash)
        : text(std::move(textValue)),
          style(std::move(styleValue)),
          maxWidth(width),
          dpiScale(scale),
          keyHash(hash) {}

    std::string text;                ///< 参与布局的原始 UTF-8 文本。
    TextStyle style;                 ///< 布局使用的样式，已解析继承值。
    float maxWidth = 0.0f;           ///< 行宽上限，单位 DIP。
    float dpiScale = 1.0f;           ///< 布局时使用的 DPI 缩放。
    TextMetrics metrics;             ///< 整块文本的垂直度量，单位 DIP。
    std::size_t keyHash = 0;         ///< 缓存键哈希，用于诊断与黄金测试。

    std::vector<LayoutGlyph> glyphs;             ///< 全部字形，按绘制顺序。
    std::vector<LayoutCluster> clusters;         ///< 全部簇，按文本顺序。
    std::vector<TextLine> lines;                 ///< 每行的公开几何信息。
    std::vector<LayoutLineRange> lineRanges;     ///< 每行的簇区间，与 `lines` 平行。
    std::vector<TextDecorationRect> decorations; ///< 装饰线矩形，单位 DIP。
};

/// @brief `TextLayout` 载荷的内部访问入口。
///
/// 公开头文件把它声明为友元，因此载荷布局不会出现在公开类型中。
class TextLayoutAccess {
public:
    /// @brief 读取布局的载荷。
    /// @param[in] layout 目标布局。
    /// @return 载荷指针；未布局的 `TextLayout` 返回 `nullptr`。
    static const LayoutData* get(const TextLayout& layout) noexcept { return layout.data_.get(); }

    /// @brief 由载荷构造布局。
    /// @param[in] data 布局载荷；与其他布局共享所有权。
    /// @param[in] foreground 绘制文本使用的画刷。
    /// @return 引用该载荷的布局值。
    static TextLayout adopt(std::shared_ptr<const LayoutData> data, Brush foreground) {
        TextLayout layout;
        layout.data_ = std::move(data);
        layout.foreground_ = std::move(foreground);
        return layout;
    }
};

} // namespace jewel::detail
