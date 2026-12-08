#pragma once

/// @file
/// @brief 文本栈引擎侧的内部接口：字节块与字体面缓存，以及回退链。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// 公开的 `FontManager` 只是本类之上的薄外观。

#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <platform/api/font_database.hpp>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "text/fallback.hpp"
#include "text/font_data.hpp"
#include "text/font_types.hpp"

/// @brief 文本模块内部实现。
namespace jewel::detail {

/// @brief 拥有全部已打开字体的文本引擎。
///
/// 所有入口都会加锁，UI 线程与布局线程可以同时使用；`FT_Face` 本身只能
/// 单线程使用，因此字体面只缓存并共享，从不复制。
///
/// @par 生命周期
/// 进程内单例，由 `instance()` 获取；缓存的字体文件与字体面在 `clearCache()`
/// 之前一直有效。
class TextEngine final : public FontResolver {
public:
    /// @brief 进程内唯一的文本引擎。
    /// @return 单例引用；首次调用时构造。
    static TextEngine& instance();

    /// @brief 禁止复制：引擎持有进程级缓存。
    TextEngine(const TextEngine&) = delete;

    /// @brief 禁止复制赋值：引擎持有进程级缓存。
    TextEngine& operator=(const TextEngine&) = delete;

    /// @brief 按字族名解析字族。
    ///
    /// 名称按平台规则匹配，找不到时不再尝试其他来源。
    /// @param[in] familyName 字族名。
    /// @return 描述该字族的句柄；平台没有该字族或其字体面不可用时返回错误。
    Result<FontFamily> familyFromName(std::string_view familyName);

    /// @brief 按字体文件解析字族。
    /// @param[in] path 字体文件路径，不得为空。
    /// @param[in] faceIndex 字体集合中的面索引，单面文件为 0。
    /// @return 描述该字族的句柄；文件读取失败或字体面打不开时返回错误。
    Result<FontFamily> familyFromFile(std::string_view path, std::uint32_t faceIndex);

    /// @brief 按内存中的字体数据解析字族。
    ///
    /// 数据在调用期间被复制，调用方无需保持缓冲区存活。
    /// @param[in] data 字体内容的字节序列，不得为空。
    /// @param[in] faceIndex 字体集合中的面索引，单面文件为 0。
    /// @return 描述该字族的句柄；`data` 为空或字体面无法打开时返回错误。
    Result<FontFamily> familyFromMemory(std::span<const std::byte> data, std::uint32_t faceIndex);

    /// @brief 解析通用字族。
    ///
    /// 每个平台角色最多收集若干候选字族，名称取第一个可用候选。
    /// @param[in] kind 通用字族类别。
    /// @return 描述该通用字族的句柄；平台没有候选时句柄仍然有效，但没有字体面。
    FontFamily genericFamily(GenericFamily kind);

    /// @brief 系统 UI 字体链。
    /// @return 按优先级排列的字族；平台缺少字体时为空。
    FontFamilyList systemUIFamilies();

    /// @brief 全局回退链。
    /// @return 已设置的全局回退；未设置时由系统 UI 字体链生成。
    FontFamilyList globalFallback();

    /// @brief 某个 script 的回退链。
    /// @param[in] scriptTag 四字节 script 标签，大小写不敏感。
    /// @return 该 script 的回退链；没有覆盖时返回内置链，可能为空。
    FontFamilyList defaultFallback(std::string_view scriptTag);

    /// @brief 覆盖某个 script 的回退链。
    /// @param[in] scriptTag 四字节 script 标签，大小写不敏感。
    /// @param[in] families 新的回退链，按优先级排列。
    void setFallbackChain(std::string_view scriptTag, FontFamilyList families);

    /// @brief 设置全局回退链。
    /// @param[in] families 新的全局回退链；传空列表表示改回由系统 UI 字体链生成。
    void setGlobalFallback(FontFamilyList families);

    /// @brief 当前的字体回退策略。
    /// @return 策略副本。
    FontFallbackPolicy policy();

    /// @brief 设置字体回退策略。
    /// @param[in] policy 新策略。
    void setPolicy(FontFallbackPolicy policy);

    /// @brief 组装使用本引擎策略与回退链的分段选项。
    ///
    /// 文本布局与缺失字形报告因此得到一致的结论。
    /// @return 可直接传给 `itemizeText()` 的选项，其 script 回退查询本引擎。
    ItemizeOptions itemizeOptions();

    /// @brief 平台报告的已安装字族名。
    /// @return 字族名列表；平台无法枚举时为空。
    std::vector<std::string> installedFamilies();

    /// @brief 清空字体文件与字体面缓存。
    ///
    /// 已交出的字体面句柄仍然有效，但之后的请求会重新打开字体；整形器缓存
    /// 必须同时清空，见 `Shaper::clearCache()`。
    void clearCache();

    /// @brief 取得某个文件或字体集合条目的缓存字体面。
    /// @param[in] descriptor 字体面描述符，`blobKey` 必须与缓存键规则一致。
    /// @return 字体面；字体数据缺失或打不开时返回错误。
    Result<std::shared_ptr<FontFace>> faceFor(const FamilyFace& descriptor);

    // FontResolver 实现。
    /// @brief 判断字族是否有字体面覆盖该码位。
    /// @param[in] family 待查询的字族。
    /// @param[in] codepoint 待查询的码位。
    /// @return 任一字体面覆盖该码位时为 `true`。
    bool covers(const FontFamily& family, char32_t codepoint) override;

    /// @brief 判断字族为 `font` 选出的字体面是否含彩色字形。
    /// @param[in] family 待查询的字族。
    /// @param[in] font 发起请求的字体。
    /// @return 选出的字体面存在且含彩色字形时为 `true`。
    bool providesColorEmoji(const FontFamily& family, const Font& font) override;

    /// @brief 字族为 `font` 选用的字体面与风格。
    /// @param[in] family 待查询的字族。
    /// @param[in] font 发起请求的字体。
    /// @return 匹配结果；字族没有可用字体面时 `face` 为空。
    ResolvedFace matchFace(const FontFamily& family, const Font& font) override;

private:
    /// @brief 构造引擎；只由 `instance()` 调用。
    TextEngine();

    /// @brief 销毁引擎并释放缓存的字体面。
    ~TextEngine() override;

    /// @brief 读取并缓存字体文件内容。
    /// @param[in] key 字节块的缓存键，通常由 `fileBlobKey()` 生成。
    /// @param[in] path 字体文件路径。
    /// @return 文件内容；读取失败时返回错误。
    Result<std::shared_ptr<const std::vector<std::byte>>> blobForFile(const std::string& key,
                                                                      const std::string& path);
    /// @brief 打开并缓存一个字体面。
    /// @param[in] key 字体面的缓存键。
    /// @param[in] blob 字体文件内容。
    /// @param[in] faceIndex 字体集合中的面索引。
    /// @param[in] name 错误消息中显示的字体名。
    /// @return 字体面；打开失败时返回错误。
    Result<std::shared_ptr<FontFace>> faceForKey(const std::string& key,
                                                 std::shared_ptr<const std::vector<std::byte>> blob,
                                                 std::uint32_t faceIndex,
                                                 std::string_view name);
    /// @brief 按偏好顺序打开字族的全部字体面。
    /// @param[in] family 目标字族。
    /// @return 成功打开的字体面；无效字族或全部打开失败时为空。
    std::vector<std::shared_ptr<FontFace>> facesOf(const FontFamily& family);
    /// @brief 某个 script 的内置回退链。
    /// @param[in] scriptTag 小写 script 标签。
    /// @return 内置回退链；没有内置映射时为空。
    FontFamilyList builtinFallback(const std::string& scriptTag);
    /// @brief 平台角色对应的候选字族。
    ///
    /// 结果按角色缓存：平台查询要建 DirectWrite 集合并逐个读字体面，而候选表在
    /// 进程生命周期内不变。
    /// @param[in] role 平台字体角色。
    /// @return 候选字族，最优的排在最前；平台没有候选时为空。
    FontFamilyList roleFamilies(platform::FontRole role);

    std::mutex mutex_;
    std::unordered_map<std::string, std::shared_ptr<const std::vector<std::byte>>> blobs_;
    std::unordered_map<std::string, std::shared_ptr<FontFace>> faces_;
    std::unordered_map<std::string, FontFamilyList> scriptChains_;
    FontFamilyList globalFallback_;
    FontFallbackPolicy policy_;

    /// @brief `covers()` 的结果缓存，外层键是字族载荷地址。
    ///
    /// 只按码位记答案，因此重复布局同一段文本（打字时除新字符外全同）不再
    /// 逐个码位枚举字体面。
    std::unordered_map<const void*, std::unordered_map<char32_t, bool>> coverage_;
    /// @brief 与 `coverage_` 对应的字族句柄，保证载荷地址一直有效。
    std::unordered_map<const void*, FontFamily> families_;

    std::mutex roleMutex_;                              ///< 保护角色候选缓存。
    std::unordered_map<int, FontFamilyList> roleCache_; ///< 角色到候选字族的缓存。
};

/// @brief 字体文件的字节块缓存键。
///
/// 两个字族引用同一文件时共用同一字节块。
/// @param[in] path 字体文件路径。
/// @return 缓存键。
std::string fileBlobKey(std::string_view path);

/// @brief 内存注册字体的字节块缓存键。
/// @param[in] size 内容字节数。
/// @param[in] hash 内容哈希，见 `hashBytes()`。
/// @return 缓存键。
std::string memoryBlobKey(std::size_t size, std::uint64_t hash);

/// @brief 字体内容的 64 位 FNV-1a 哈希。
/// @param[in] bytes 字体内容。
/// @return 内容哈希，用于标识内存注册的字体。
std::uint64_t hashBytes(std::span<const std::byte> bytes) noexcept;

/// @brief 字族为 `font` 选出的最佳字体面。
/// @param[in] family 目标字族。
/// @param[in] font 发起请求的字体。
/// @return 字体面；字族没有可加载的字体面时为空。
std::shared_ptr<FontFace> openFace(const FontFamily& family, const Font& font);

/// @brief 字体面中码位对应的字形索引。
/// @param[in] face 目标字体面；允许为空。
/// @param[in] codepoint 待查询的码位。
/// @return 字形索引；`face` 为空或字体面不含该字形时返回 0。
std::uint32_t glyphIndexFor(const std::shared_ptr<FontFace>& face, char32_t codepoint);

} // namespace jewel::detail
