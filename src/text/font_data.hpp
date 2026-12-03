#pragma once

/// @file
/// @brief 公开字体值类型的内部载荷定义。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// 公开头文件只前向声明这些载荷，文本模块的每个翻译单元都包含本文件以获得
// 唯一定义。

#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "text/font_types.hpp"

/// @brief 文本模块内部实现。
namespace jewel::detail {

/// @brief 字族的内部载荷。
///
/// `name` 随 `source` 变化：`Source::Name` 时是规范名，文件和内存来源时是从
/// 字体读取的族名，通用来源时是平台最佳候选名（没有候选时为类别名）。
struct FamilyData {
    FontFamily::Source source = FontFamily::Source::Invalid; ///< 字族的来源类别。
    std::string name; ///< 字族名，含义随 `source` 变化。
    std::string key; ///< 缓存标识，规则见 `FontFamily::key()`。
    GenericFamily genericKind = GenericFamily::SystemUI; ///< 通用字族类别。
    std::string filePath; ///< 字体文件路径，仅 `Source::File` 非空。
    std::uint32_t faceIndex = 0; ///< 字体集合中的面索引，单面文件为 0。
    std::uint64_t blobHash = 0; ///< 已注册内容的内容标识，仅 `Source::Memory`。
    std::size_t blobSize = 0; ///< 已注册内容的字节数，仅 `Source::Memory`。
    /// @brief 候选字体面，最优的排在最前。
    ///
    /// 平台没有该字族时为空；空列表与“字族存在但没有可用字体面”同义。
    std::vector<FamilyFace> faces;
};

/// @brief 字体的内部载荷。
struct FontData {
    FontFamilyList families; ///< 字族列表，首个为首选字族。
    float size = 0.0f; ///< 字号，单位 DIP。
    FontWeight weight = FontWeight::Regular; ///< 请求的字重。
    FontStyle style = FontStyle::Normal; ///< 请求的字体样式。
    FontStretch stretch = FontStretch::Normal; ///< 请求的字宽。
    std::vector<FontFeature> features; ///< OpenType 特性开关。
    std::vector<FontVariation> variations; ///< 可变字体轴设置。
    float opticalSize = 0.0f; ///< 光学尺寸，单位 DIP；0 表示未指定。
    bool syntheticBold = true; ///< 允许合成加粗。
    bool syntheticOblique = true; ///< 允许合成倾斜。
    std::string key; ///< 缓存标识，规则见 `Font::key()`。
};

/// @brief 公开值类型载荷的内部访问入口。
///
/// 公开头文件把它声明为友元，因此公开类型不必暴露载荷布局，第三方类型也
/// 不会出现在公开头文件中。
class FontAccess {
public:
    /// @brief 判断字族是否带有载荷。
    /// @param[in] family 待查询的字族。
    /// @return 载荷非空时为 `true`；无效字族返回 `false`。
    static bool hasData(const FontFamily& family) noexcept { return family.data_ != nullptr; }

    /// @brief 读取字族的载荷。
    /// @param[in] family 目标字族。
    /// @return 载荷的引用，生命周期与 `family` 相同。
    /// @pre `hasData(family)` 为 `true`。
    static const FamilyData& get(const FontFamily& family) noexcept { return *family.data_; }

    /// @brief 读取字体的载荷。
    /// @param[in] font 目标字体。
    /// @return 载荷的引用，生命周期与 `font` 相同。
    /// @pre 字体有效。
    static const FontData& get(const Font& font) noexcept { return *font.data_; }

    /// @brief 由载荷构造字族。
    /// @param[in] data 字族载荷；与其他字族共享所有权。
    /// @return 引用该载荷的字族句柄。
    static FontFamily adopt(std::shared_ptr<const FamilyData> data) {
        FontFamily family;
        family.data_ = std::move(data);
        return family;
    }

    /// @brief 由载荷构造字体。
    /// @param[in] data 字体载荷；与其他字体共享所有权。
    /// @return 引用该载荷的字体值。
    static Font adopt(std::shared_ptr<const FontData> data) {
        Font font;
        font.data_ = std::move(data);
        return font;
    }
};

} // namespace jewel::detail
