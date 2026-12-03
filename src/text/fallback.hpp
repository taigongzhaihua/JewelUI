#pragma once

/// @file
/// @brief 按文本段选择字体的内部接口：script 分段与覆盖率驱动的回退。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// 这些决策与 FreeType 解耦，可以用合成的覆盖率表测试
// （见 tests/unit/text/fallback_tests.cpp）。

#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "text/font_types.hpp"

/// @brief 文本模块内部实现。
namespace jewel::detail {

/// @brief 从 UTF-8 解码出的一个码位及其占用的字节区间。
struct DecodedCodepoint {
    char32_t value = 0; ///< 解码后的码位；无效字节为 U+FFFD。
    std::size_t begin = 0; ///< 在输入中的起始字节偏移，包含。
    std::size_t end = 0; ///< 在输入中的结束字节偏移，不包含。
    bool valid = true; ///< 字节序列合法时为 `true`。
};

/// @brief 宽松的 UTF-8 解码。
///
/// 无效字节各自产生一个 U+FFFD，因此返回的区间始终覆盖整个输入，调用方可以
/// 直接用偏移切分原文。
/// @param[in] utf8 待解码的字节序列。
/// @return 按出现顺序排列的码位；空输入返回空结果。
std::vector<DecodedCodepoint> decodeUtf8(std::string_view utf8);

/// @brief 码位所属的四字节 script 标签。
///
/// 例如 `"Latn"`、`"Hani"`、`"Arab"`、`"Zsye"`（emoji 展示）、`"Zyyy"`
/// （共通：数字、标点、空白）或 `"Zinh"`（继承：组合记号）。
/// @param[in] codepoint 待查询的码位。
/// @return 四字节 script 标签；未归入任何区间的码位按 `"Zyyy"` 处理。
std::string_view scriptOf(char32_t codepoint) noexcept;

/// @brief 字族缺少请求风格时，文本段需要施加的合成样式。
struct Synthesis {
    bool bold = false; ///< 需要合成加粗。
    bool oblique = false; ///< 需要合成倾斜。
};

/// @brief 为已匹配的字体面决定合成样式。
///
/// 只有字族的最高字重低于 SemiBold 时才合成加粗；只有字体面本身正立时才
/// 合成倾斜。`font` 与 `policy` 中的开关可以进一步关闭合成。
/// @param[in] style 已匹配字体面的风格轴。
/// @param[in] font 发起请求的字体，提供字重、倾斜与合成开关。
/// @param[in] policy 回退策略，决定是否允许合成。
/// @return 该文本段需要的合成样式。
Synthesis decideSynthesis(const FaceStyleInfo& style,
                          const Font& font,
                          const FontFallbackPolicy& policy) noexcept;

/// @brief 分段器向字体层提出的查询。
///
/// 真实字体由 `TextEngine` 实现，测试用合成覆盖率表实现。
class FontResolver {
public:
    /// @brief 销毁查询接口。
    virtual ~FontResolver() = default;

    /// @brief 判断字族能否为码位提供真实字形。
    /// @param[in] family 待查询的字族。
    /// @param[in] codepoint 待查询的码位。
    /// @return 存在覆盖该码位的字体面时为 `true`。
    virtual bool covers(const FontFamily& family, char32_t codepoint) = 0;

    /// @brief 判断字族为 `font` 选出的最佳字体面是否携带彩色字形。
    /// @param[in] family 待查询的字族。
    /// @param[in] font 发起请求的字体，提供字号与风格。
    /// @return 该字族的最佳字体面含彩色字形时为 `true`。
    virtual bool providesColorEmoji(const FontFamily& family, const Font& font) = 0;

    /// @brief 字族为 `font` 会选用的字体面与风格。
    ///
    /// 调用方只需要风格轴时，返回值的 `face` 可以保持为空。
    /// @param[in] family 待查询的字族。
    /// @param[in] font 发起请求的字体。
    /// @return 匹配结果；字族没有任何可用字体面时 `face` 为空。
    virtual ResolvedFace matchFace(const FontFamily& family, const Font& font) = 0;
};

/// @brief 由同一个字族渲染的一段文本。
///
/// `script` 中的共通与继承码位沿用相邻码位的 script，因此空格不会把单词切成两段。
struct TextRun {
    std::size_t begin = 0; ///< 段在输入中的起始字节偏移，包含。
    std::size_t end = 0; ///< 段在输入中的结束字节偏移，不包含。
    FontFamily family; ///< 负责渲染该段的字族。
    std::string script; ///< 段的 script 标签。
    bool tofu = false; ///< 没有候选覆盖这些码位，首选字族只能画 `.notdef`。
    bool syntheticBold = false; ///< 渲染该段时需要合成加粗。
    bool syntheticOblique = false; ///< 渲染该段时需要合成倾斜。
};

/// @brief 没有任何候选字族覆盖的码位。
struct MissingCodepoint {
    std::size_t offset = 0; ///< 首次出现的字节偏移。
    char32_t codepoint = 0; ///< 缺失的码位。
    std::string script; ///< 该码位所属的 script 标签。
};

/// @brief 分段文本所需的策略与回退链。
struct ItemizeOptions {
    FontFallbackPolicy policy; ///< 回退策略；关闭时整段使用首选字族。
    FontFamilyList globalFallback; ///< 在字体自身的字族之后尝试。
    /// @brief 在全局回退之后尝试，按段的 script 查询。
    std::function<FontFamilyList(std::string_view)> scriptFallback;
};

/// @brief 分段结果。
struct ItemizeResult {
    std::vector<TextRun> runs; ///< 按输入顺序排列的文本段。
    std::vector<MissingCodepoint> missing; ///< 没有候选覆盖的码位。

    /// @brief 判断是否存在只能画 `.notdef` 的段。
    /// @return 至少一个段为 tofu 时返回 `true`。
    bool hasTofu() const noexcept;
};

/// @brief 把 `utf8` 切分成每段由一个字族渲染的文本段。
///
/// 候选顺序为：字体自身的字族、全局回退、script 回退、策略中的最后手段。
/// 策略要求时，emoji 段优先使用彩色字体面。
/// @param[in] utf8 待分段的 UTF-8 文本。
/// @param[in] font 发起请求的字体，提供字族、字号与合成开关。
/// @param[in] resolver 字体覆盖查询；调用期间必须保持有效。
/// @param[in] options 回退策略与回退链。
/// @return 分段结果；空输入返回空结果。
ItemizeResult itemizeText(std::string_view utf8,
                          const Font& font,
                          FontResolver& resolver,
                          const ItemizeOptions& options);

} // namespace jewel::detail
