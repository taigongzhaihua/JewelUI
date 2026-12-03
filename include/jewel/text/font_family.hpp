#pragma once

/// @file
/// @brief 字族描述 `FontFamily`、字族链与 OpenType 字重/字宽映射。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/result.hpp>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace jewel {

/// @brief 字族内部访问入口。
namespace detail {
/// @brief 读取 `FontFamily` 私有载荷的访问器。
class FontAccess;

/// @brief `FontFamily` 的不可变共享载荷，定义在文本模块内部。
struct FamilyData;
} // namespace detail

/// @brief OpenType `usWeightClass` 取值。
///
/// 名称沿用常见的 UI 词汇。
enum class FontWeight : std::uint16_t {
    Thin = 100,       ///< 极细。
    ExtraLight = 200, ///< 特细。
    Light = 300,      ///< 细体。
    Regular = 400,    ///< 常规。
    Medium = 500,     ///< 中等。
    SemiBold = 600,   ///< 半粗。
    Bold = 700,       ///< 粗体。
    ExtraBold = 800,  ///< 特粗。
    Black = 900       ///< 最粗。
};

/// @brief 字体样式。
enum class FontStyle : std::uint8_t {
    Normal,  ///< 常规直立。
    Italic,  ///< 斜体，通常带独立字形。
    Oblique  ///< 倾斜，几何变换或合成。
};

/// @brief OpenType `usWidthClass`：1（50% 宽）到 9（200% 宽）。
enum class FontStretch : std::uint8_t {
    UltraCondensed = 1, ///< 极窄。
    ExtraCondensed = 2, ///< 特窄。
    Condensed = 3,      ///< 窄体。
    SemiCondensed = 4,  ///< 半窄。
    Normal = 5,         ///< 常规宽度。
    SemiExpanded = 6,   ///< 半宽。
    Expanded = 7,       ///< 宽体。
    ExtraExpanded = 8,  ///< 特宽。
    UltraExpanded = 9   ///< 极宽。
};

/// @brief 交由平台默认值解析的字族类别。
///
/// 框架代码因此永远不需要硬编码具体字族名。
enum class GenericFamily : std::uint8_t {
    SystemUI,  ///< 平台 UI 字体。
    SansSerif, ///< 无衬线。
    Serif,     ///< 衬线。
    Monospace, ///< 等宽。
    Cursive,   ///< 手写体。
    Fantasy,   ///< 装饰体。
    Emoji,     ///< emoji 字体。
    Math       ///< 数学字体。
};

/// @brief 一个 OpenType 特性。
///
/// 例如用 `makeFontTag('l','i','g','a')` 配合值 0 关闭标准连字。
struct FontFeature {
    std::uint32_t tag = 0;   ///< 四字节 OpenType 标签。
    std::uint32_t value = 1; ///< 特性取值；0 通常表示关闭。

    /// @brief 比较两个特性。
    /// @param[in] lhs 左值。
    /// @param[in] rhs 右值。
    /// @return 标签与取值都相等时为 `true`。
    friend bool operator==(const FontFeature& lhs, const FontFeature& rhs) noexcept {
        return lhs.tag == rhs.tag && lhs.value == rhs.value;
    }

    /// @brief 比较两个特性是否不同。
    /// @param[in] lhs 左值。
    /// @param[in] rhs 右值。
    /// @return 标签或取值不同时为 `true`。
    friend bool operator!=(const FontFeature& lhs, const FontFeature& rhs) noexcept {
        return !(lhs == rhs);
    }
};

/// @brief 一个可变字体轴取值。
///
/// 例如用 `makeFontTag('w','g','h','t')` 配合 550。
struct FontVariation {
    std::uint32_t tag = 0; ///< 四字节 OpenType 轴标签。
    float value = 0.0f;    ///< 轴取值。

    /// @brief 比较两个轴取值。
    /// @param[in] lhs 左值。
    /// @param[in] rhs 右值。
    /// @return 标签与取值都相等时为 `true`。
    friend bool operator==(const FontVariation& lhs, const FontVariation& rhs) noexcept {
        return lhs.tag == rhs.tag && lhs.value == rhs.value;
    }

    /// @brief 比较两个轴取值是否不同。
    /// @param[in] lhs 左值。
    /// @param[in] rhs 右值。
    /// @return 标签或取值不同时为 `true`。
    friend bool operator!=(const FontVariation& lhs, const FontVariation& rhs) noexcept {
        return !(lhs == rhs);
    }
};

/// @brief 构造大端 OpenType 标签。
/// @param[in] a 第一个字符。
/// @param[in] b 第二个字符。
/// @param[in] c 第三个字符。
/// @param[in] d 第四个字符。
/// @return 打包后的标签；`makeFontTag('l','i','g','a')` 为 `0x6C696761`。
constexpr std::uint32_t makeFontTag(char a, char b, char c, char d) noexcept {
    return (static_cast<std::uint32_t>(static_cast<unsigned char>(a)) << 24) |
           (static_cast<std::uint32_t>(static_cast<unsigned char>(b)) << 16) |
           (static_cast<std::uint32_t>(static_cast<unsigned char>(c)) << 8) |
           static_cast<std::uint32_t>(static_cast<unsigned char>(d));
}

/// @brief 把字重映射为 OpenType `usWeightClass`。
/// @param[in] weight 字重。
/// @return 100–900 之间的 `usWeightClass`。
JEWEL_API std::uint16_t toOpenTypeWeight(FontWeight weight) noexcept;

/// @brief 把字宽映射为 OpenType `usWidthClass`。
/// @param[in] stretch 字宽。
/// @return 1–9 之间的 `usWidthClass`。
JEWEL_API std::uint16_t toOpenTypeWidth(FontStretch stretch) noexcept;

/// @brief 把任意 `usWeightClass` 归到最近的字重。
/// @param[in] usWeightClass 任意 OpenType 字重值。
/// @return 最接近的 `FontWeight`。
JEWEL_API FontWeight fontWeightFromOpenType(std::uint16_t usWeightClass) noexcept;

/// @brief 把任意 `usWidthClass` 归到最近的字宽。
/// @param[in] usWidthClass 任意 OpenType 字宽值。
/// @return 最接近的 `FontStretch`。
JEWEL_API FontStretch fontStretchFromOpenType(std::uint16_t usWidthClass) noexcept;

/// @brief 一个字族：已安装名称、字体文件或平台默认值。
///
/// 字族是不可变值并共享载荷，复制开销低，相等性即载荷身份。按名称构造时
/// 立即在已安装字体中解析，因此这些构造函数返回 `Result`；真正需要字面时
/// 才会打开字体文件。
///
/// @par 线程安全
/// 不可变，可跨线程共享。
/// @par 生命周期
/// 按值持有，复制共享底层不可变载荷。
class JEWEL_API FontFamily {
public:
    /// @brief 字族来源。
    enum class Source : std::uint8_t {
        Invalid, ///< 默认构造：无名称、无字面。
        Name,    ///< 按名称查找的已安装字族。
        File,    ///< 显式文件加文件内字面索引。
        Memory,  ///< 从内存块注册的字体。
        Generic  ///< `GenericFamily` 对应的平台默认值。
    };

    /// @brief 构造无效字族。
    FontFamily() noexcept = default;

    /// @brief 按名称查找已安装字族。
    ///
    /// 大小写不敏感，并接受本地化别名。
    /// @param[in] familyName 字族名。
    /// @return 匹配的字族；未找到时返回 `ErrorCode::NotFound`。
    static Result<FontFamily> fromName(std::string_view familyName);

    /// @brief 从字体文件构造字族。
    ///
    /// 从文件读取真实字族名，因此 `name()` 对任意文件也能报告正确名称。
    /// @param[in] path 字体文件路径。
    /// @param[in] faceIndex 文件内的字面索引。
    /// @return 字族；读取失败返回 `ErrorCode::IoError`，格式不可用返回
    /// `ErrorCode::ParseError`。
    static Result<FontFamily> fromFile(std::string_view path, std::uint32_t faceIndex = 0);

    /// @brief 平台默认字族。
    ///
    /// 不会失败：系统没有任何可用字体时返回解析不到字面的字族。
    /// @param[in] kind 字族类别。
    /// @return 对应类别的平台默认字族。
    static FontFamily generic(GenericFamily kind);

    /// @brief 平台 UI 字体。
    /// @return 平台 UI 字族；没有时回退到 `generic(SystemUI)`。
    static FontFamily systemUI();

    /// @brief 字族来源。
    /// @return 来源类别。
    Source source() const noexcept;

    /// @brief 显示名称。
    ///
    /// 泛型字族返回平台最佳候选；平台没有候选时返回类别名。
    /// @return 名称视图，生命周期与字族一致。
    std::string_view name() const noexcept;

    /// @brief 泛型类别。
    /// @return 仅当 `source()` 为 `Source::Generic` 时有意义。
    GenericFamily genericKind() const noexcept;

    /// @brief 字体文件路径。
    /// @return 仅当 `source()` 为 `Source::File` 时非空。
    std::string_view filePath() const noexcept;

    /// @brief 文件内字面索引。
    /// @return 仅当 `source()` 为 `Source::File` 时可能非零。
    std::uint32_t faceIndex() const noexcept;

    /// @brief 判断字族是否有效。
    /// @return 仅默认构造的字族返回 `false`。
    bool isValid() const noexcept { return data_ != nullptr; }

    /// @brief 缓存使用的稳定身份。
    ///
    /// 不同名称、文件或类别产生不同的键。
    /// @return 键字符串，生命周期与字族一致。
    std::string_view key() const noexcept;

    /// @brief 身份哈希。
    /// @return 与 `key()` 一致的哈希值。
    std::size_t hash() const noexcept;

    /// @brief 按身份比较两个字族。
    /// @param[in] lhs 左值。
    /// @param[in] rhs 右值。
    /// @return 身份相同为 `true`。
    friend bool operator==(const FontFamily& lhs, const FontFamily& rhs) noexcept {
        return lhs.key() == rhs.key();
    }

    /// @brief 按身份比较两个字族是否不同。
    /// @param[in] lhs 左值。
    /// @param[in] rhs 右值。
    /// @return 身份不同为 `true`。
    friend bool operator!=(const FontFamily& lhs, const FontFamily& rhs) noexcept {
        return !(lhs == rhs);
    }

private:
    friend class detail::FontAccess;

    // 不可变共享载荷；定义位于文本模块内部。
    std::shared_ptr<const detail::FamilyData> data_;
};

/// @brief 首选字族加有序回退链。
///
/// @par 线程安全
/// 按值持有，可跨线程复制与读取。
class JEWEL_API FontFamilyList {
public:
    /// @brief 构造空字族链。
    FontFamilyList() noexcept = default;

    /// @brief 以初始化列表构造字族链。
    /// @param[in] families 字族顺序，首项为首选。
    FontFamilyList(std::initializer_list<FontFamily> families);

    /// @brief 追加一个回退字族；无效字族被忽略。
    /// @param[in] family 追加的字族。
    /// @return 自身引用，便于链式调用。
    FontFamilyList& add(FontFamily family);

    /// @brief 追加另一条字族链，保持现有顺序。
    /// @param[in] other 追加的字族链。
    /// @return 自身引用，便于链式调用。
    FontFamilyList& append(const FontFamilyList& other);

    /// @brief 判断字族链是否为空。
    /// @return 没有字族时为 `true`。
    bool empty() const noexcept;

    /// @brief 字族数量。
    /// @return 链中的字族数。
    std::size_t size() const noexcept;

    /// @brief 首选字族。
    /// @return 链首；空链返回无效字族。
    FontFamily primary() const noexcept;

    /// @brief 按下标访问字族。
    /// @param[in] index 下标。
    /// @return 字族引用。
    /// @pre `index < size()`。
    const FontFamily& at(std::size_t index) const;

    /// @brief 字族视图。
    /// @return 按顺序排列的字族。
    std::span<const FontFamily> families() const noexcept;

    /// @brief 逐项解析字族名。
    ///
    /// 未安装的名称会被跳过并记录日志，单个坏条目不会丢弃整条链。
    /// @param[in] familyNames 字族名列表。
    /// @return 解析后的字族链。
    static Result<FontFamilyList> fromNames(std::initializer_list<std::string_view> familyNames);

    /// @brief 字族链哈希。
    /// @return 与相等性一致的哈希值。
    std::size_t hash() const noexcept;

    /// @brief 比较两条字族链。
    /// @param[in] lhs 左值。
    /// @param[in] rhs 右值。
    /// @return 顺序与内容都相同为 `true`。
    friend bool operator==(const FontFamilyList& lhs, const FontFamilyList& rhs) noexcept {
        return lhs.families_ == rhs.families_;
    }

    /// @brief 比较两条字族链是否不同。
    /// @param[in] lhs 左值。
    /// @param[in] rhs 右值。
    /// @return 顺序或内容不同为 `true`。
    friend bool operator!=(const FontFamilyList& lhs, const FontFamilyList& rhs) noexcept {
        return !(lhs == rhs);
    }

private:
    std::vector<FontFamily> families_;
};

} // namespace jewel
