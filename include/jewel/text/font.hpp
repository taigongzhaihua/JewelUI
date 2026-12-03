#pragma once

/// @file
/// @brief 不可变字体描述 `Font` 与进程级字体注册表 `FontManager`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/result.hpp>
#include <jewel/text/font_family.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace jewel {

/// @brief 字体内部访问入口。
namespace detail {
/// @brief 读取 `Font` 私有载荷的访问器。
class FontAccess;

/// @brief `Font` 的不可变共享载荷，定义在文本模块内部。
struct FontData;
} // namespace detail

/// @brief 缺字回退策略。
///
/// 默认值描述 UI 框架的常见需求：按 run 回退，并为字族缺失的样式做合成。
struct FontFallbackPolicy {
    /// @brief 总开关；为 `false` 时只使用首选字族。
    bool enabled = true;
    /// @brief 按文字/覆盖范围分段回退；为 `false` 时整段文本保持一个 run，仅用于诊断。
    bool perRun = true;
    /// @brief 字族没有足够接近请求字重的字面时是否合成粗体。
    bool allowSyntheticBold = true;
    /// @brief 字族没有斜体或倾斜字面时是否合成倾斜。
    bool allowSyntheticOblique = true;
    /// @brief 是否优先选择彩色（COLR/CPAL、CBDT）emoji 字面而非单色符号字体。
    bool preferColorEmoji = true;
    /// @brief 其他字族都无法覆盖字符时最后尝试的字族。
    FontFamilyList lastResort;
};

/// @brief 不可变的字体描述：字族链、字号（DIP）与样式轴。
///
/// 字族列表是首要属性：首项为首选，其余为显式回退顺序，先于任何全局回退
/// 尝试。每个 `with*` 调用返回新值，不修改原对象。
///
/// @par 线程安全
/// 不可变，可跨线程共享。
/// @par 生命周期
/// 按值持有，复制共享底层不可变载荷。
class JEWEL_API Font {
public:
    /// @brief 构造无效字体：无字族、字号 0。
    Font() noexcept = default;

    /// @brief 以系统默认字族构造字体。
    /// @param[in] size 字号，单位 DIP。
    /// @return 新字体。
    static Font systemDefault(float size);

    /// @brief 以平台 UI 字族链构造字体。
    /// @param[in] size 字号，单位 DIP。
    /// @return 新字体。
    static Font systemUI(float size);

    /// @brief 以单个字族构造字体。
    /// @param[in] family 首选字族。
    /// @param[in] size 字号，单位 DIP。
    /// @return 新字体。
    static Font fromFamily(FontFamily family, float size);

    /// @brief 以字族链构造字体。
    /// @param[in] families 字族链，首项为首选。
    /// @param[in] size 字号，单位 DIP。
    /// @return 新字体。
    static Font fromFamilies(FontFamilyList families, float size);

    /// @brief 替换整个字族链。
    /// @param[in] families 新字族链。
    /// @return 新字体。
    Font withFamilies(FontFamilyList families) const;

    /// @brief 替换首选字族，保留其余回退。
    /// @param[in] family 新首选字族。
    /// @return 新字体。
    Font withPrimaryFamily(FontFamily family) const;

    /// @brief 追加一个回退字族。
    /// @param[in] family 追加的字族。
    /// @return 新字体。
    Font withFallback(FontFamily family) const;

    /// @brief 追加一组回退字族。
    /// @param[in] families 追加的字族链。
    /// @return 新字体。
    Font withFallbacks(FontFamilyList families) const;

    /// @brief 设置字号。
    /// @param[in] size 字号，单位 DIP。
    /// @return 新字体。
    Font withSize(float size) const;

    /// @brief 设置字重。
    /// @param[in] weight 字重。
    /// @return 新字体。
    Font withWeight(FontWeight weight) const;

    /// @brief 设置字体样式（常规、斜体等）。
    /// @param[in] style 字体样式。
    /// @return 新字体。
    Font withStyle(FontStyle style) const;

    /// @brief 设置字宽。
    /// @param[in] stretch 字宽。
    /// @return 新字体。
    Font withStretch(FontStretch stretch) const;

    /// @brief 设置 OpenType 特性。
    /// @param[in] features 特性列表；空表示不启用额外特性。
    /// @return 新字体。
    Font withFeatures(std::span<const FontFeature> features) const;

    /// @brief 设置可变字体轴。
    /// @param[in] variations 轴值列表。
    /// @return 新字体。
    Font withVariations(std::span<const FontVariation> variations) const;

    /// @brief 设置 `opsz` 轴值。
    /// @param[in] value 光学尺寸；0 表示跟随 `size()`。
    /// @return 新字体。
    Font withOpticalSize(float value) const;

    /// @brief 允许合成粗体。
    ///
    /// 仅当字族没有 semibold 及以上字面，且回退策略也允许时，引擎才会
    /// 真正合成。
    /// @param[in] enabled 是否允许。
    /// @return 新字体。
    Font withSyntheticBold(bool enabled) const;

    /// @brief 允许为没有斜体/倾斜字面的字族合成倾斜。
    /// @param[in] enabled 是否允许。
    /// @return 新字体。
    Font withSyntheticOblique(bool enabled) const;

    /// @brief 判断字体是否有效。
    /// @return 有字族且字号为正时为 `true`。
    bool isValid() const noexcept;

    /// @brief 字族链。
    /// @return 字族链副本。
    FontFamilyList families() const;

    /// @brief 首选字族。
    /// @return 字族链首项；无效字体返回空字族。
    FontFamily primaryFamily() const;

    /// @brief 字号。
    /// @return 字号，单位 DIP；光栅化时再乘以 DPI 缩放。
    float size() const noexcept;

    /// @brief 字重。
    /// @return 当前字重。
    FontWeight weight() const noexcept;

    /// @brief 字体样式。
    /// @return 当前样式。
    FontStyle style() const noexcept;

    /// @brief 字宽。
    /// @return 当前字宽。
    FontStretch stretch() const noexcept;

    /// @brief OpenType 特性列表。
    /// @return 特性视图，生命周期与字体一致。
    std::span<const FontFeature> features() const;

    /// @brief 可变字体轴值列表。
    /// @return 轴值视图，生命周期与字体一致。
    std::span<const FontVariation> variations() const;

    /// @brief 光学尺寸轴值。
    /// @return `opsz` 值；0 表示跟随字号。
    float opticalSize() const noexcept;

    /// @brief 是否允许合成粗体。
    /// @return 允许时为 `true`；参见 `withSyntheticBold()`。
    bool syntheticBold() const noexcept;

    /// @brief 是否允许合成倾斜。
    /// @return 允许时为 `true`。
    bool syntheticOblique() const noexcept;

    /// @brief 基于内容的身份键。
    ///
    /// 以相同方式构造的字体具有相同的键、哈希与相等性。
    /// @return 键字符串，生命周期与字体一致。
    std::string_view key() const noexcept;

    /// @brief 内容哈希。
    /// @return 与 `key()` 一致的哈希值。
    std::size_t hash() const noexcept;

    /// @brief 按内容比较两个字体。
    /// @param[in] lhs 左值。
    /// @param[in] rhs 右值。
    /// @return 内容相等时为 `true`。
    friend bool operator==(const Font& lhs, const Font& rhs) noexcept {
        return lhs.key() == rhs.key();
    }

    /// @brief 按内容比较两个字体是否不同。
    /// @param[in] lhs 左值。
    /// @param[in] rhs 右值。
    /// @return 内容不同时为 `true`。
    friend bool operator!=(const Font& lhs, const Font& rhs) noexcept { return !(lhs == rhs); }

private:
    friend class detail::FontAccess;
    // 不可变共享载荷；定义位于文本模块内部。
    std::shared_ptr<const detail::FontData> data_;
};

/// @brief 进程级字体注册表：系统字体枚举、显式加载、缓存与全局回退链。
///
/// 所有入口线程安全。字面按文件缓存，多个线程加载同一字族只会打开一个
/// 文件并返回同一个字面。
///
/// @par 线程安全
/// 所有公开成员线程安全。
/// @par 生命周期
/// 进程级单例，由 `instance()` 返回，不参与引用计数。
class JEWEL_API FontManager {
public:
    /// @brief 无法渲染的码位。
    struct MissingGlyph {
        char32_t codepoint = 0; ///< 缺失的 Unicode 码位。
        /// @brief 码位所属的四字节脚本标签，例如 `"Hani"` 或 `"Zsye"`。
        std::string script;
    };

    /// @brief 进程级字体管理器。
    /// @return 唯一实例。
    static FontManager& instance();

    /// @brief 禁止复制：注册表是进程级单例。
    FontManager(const FontManager&) = delete;

    /// @brief 禁止复制赋值：注册表是进程级单例。
    FontManager& operator=(const FontManager&) = delete;

    /// @brief 销毁注册表并释放字体缓存。
    ~FontManager();

    /// @brief 加载字体文件。
    /// @param[in] path 字体文件路径。
    /// @param[in] faceIndex 文件内的字面索引。
    /// @return 以文件内字面命名的字族；失败时返回错误。
    Result<FontFamily> loadFromFile(std::string_view path, std::uint32_t faceIndex = 0);

    /// @brief 从内存注册字体。
    ///
    /// 字节会被复制，调用方可立即复用缓冲区。
    /// @param[in] data 字体文件内容。
    /// @param[in] faceIndex 文件内的字面索引。
    /// @return 字族；失败时返回错误。
    Result<FontFamily> loadFromMemory(std::span<const std::byte> data, std::uint32_t faceIndex = 0);

    /// @brief 查找已安装字族。
    /// @param[in] familyName 字族名；大小写不敏感，支持别名。
    /// @return 匹配的字族；未找到时返回错误。
    Result<FontFamily> findFamily(std::string_view familyName);

    /// @brief 平台 UI 字族链。
    ///
    /// 首选 UI 字面，随后是 UI 所需的 CJK 与符号回退。
    /// @return 字族链。
    FontFamilyList systemUIFamilies();

    /// @brief 某脚本的全局回退链。
    /// @param[in] scriptTag 四字节脚本标签，例如 `"Latn"`、`"Hani"`、`"Zsye"`。
    /// @return 已配置的链；未配置时返回内置默认链。
    FontFamilyList defaultFallback(std::string_view scriptTag);

    /// @brief 覆盖某脚本的回退链。
    /// @param[in] scriptTag 四字节脚本标签。
    /// @param[in] families 新回退链。
    void setFallbackChain(std::string_view scriptTag, FontFamilyList families);

    /// @brief 替换全局回退链。
    ///
    /// 该链在字体自身字族之后、脚本回退链之前被查询。
    /// @param[in] families 新全局回退链。
    void setGlobalFallback(FontFamilyList families);

    /// @brief 当前缺字回退策略。
    /// @return 策略副本。
    FontFallbackPolicy fallbackPolicy() const;

    /// @brief 设置缺字回退策略。
    /// @param[in] policy 新策略。
    void setFallbackPolicy(FontFallbackPolicy policy);

    /// @brief 找出 `utf8` 中无法渲染的码位。
    ///
    /// 字体自身字族与回退链都无法覆盖时记为缺失；用于诊断“豆腐块”。
    /// @param[in] font 目标字体。
    /// @param[in] utf8 待检查的 UTF-8 文本。
    /// @return 缺失码位列表；全部覆盖时为空。
    std::vector<MissingGlyph> missingGlyphs(const Font& font, std::string_view utf8) const;

    /// @brief 已安装字族名，按字典序排列。
    ///
    /// 开销较大，适合字体选择器。
    /// @return 字族名列表。
    std::vector<std::string> installedFamilies() const;

    /// @brief 丢弃全部字体缓存；回退链保留。
    void clearCache();

private:
    FontManager();
};

} // namespace jewel
