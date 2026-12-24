#pragma once

/// @file
/// @brief 平台字体数据库查询：按角色或名称查找已安装字体
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/core/result.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

/// @brief 平台抽象层：字体数据库查询与字体文件读取
namespace jewel::platform {

/// @brief 文本层需要的平台默认字体角色
///
/// 由平台决定每个角色填哪些字体族，JewelUI 不硬编码族名；Linux 后端可以用
/// fontconfig 回答同样的问题。
enum class FontRole {
    Ui,        ///< 界面正文使用的默认字体。
    SansSerif, ///< 无衬线字体。
    Serif,     ///< 衬线字体。
    Monospace, ///< 等宽字体。
    Cursive,   ///< 手写体。
    Fantasy,   ///< 装饰字体。
    Emoji,     ///< 彩色表情符号字体。
    Math,      ///< 数学公式字体。
    Cjk,       ///< CJK 文本：简体与繁体汉字、假名与谚文。
    Arabic,    ///< 阿拉伯文。
    Symbol,    ///< 单色符号与图标字体。
};

/// @brief 字体族中的一款字面：要打开的文件与集合内的索引
struct FontFaceFile {
    std::string path;            ///< 文件路径，UTF-8 编码。
    std::uint32_t faceIndex = 0; ///< 集合（如 TTC）内的字面索引，单字面文件为 0。
};

/// @brief 系统字体的一个字面及其样式度量
struct SystemFaceInfo {
    FontFaceFile file;          ///< 字面所在文件与集合索引。
    std::uint16_t weight = 400; ///< OpenType `usWeightClass`，取值 100..900。
    std::uint16_t width = 5;    ///< OpenType `usWidthClass`，1 最窄、9 最宽。
    bool italic = false;        ///< 是否为斜体。
    bool oblique = false;       ///< 是否为倾斜体。
};

/// @brief 系统字体族及其全部字面
struct SystemFamilyInfo {
    std::string name;                  ///< 规范名称，即本地化显示名。
    std::vector<SystemFaceInfo> faces; ///< 该族包含的字面，顺序由字体数据库给出。
};

/// @brief 按名称查找已安装的字体族
///
/// 匹配忽略大小写，并同时匹配本地化别名。
/// @param[in] familyName 字体族名，UTF-8 编码。
/// @return 找到时返回该族信息；未安装时返回 `ErrorCode::NotFound`。
Result<SystemFamilyInfo> findSystemFontFamily(std::string_view familyName);

/// @brief 列出已安装的字体族名称
///
/// 供诊断与字体选择器使用，顺序未定义。
/// @return 规范族名列表；平台无法枚举时为空。
std::vector<std::string> systemFontFamilyNames();

/// @brief 按角色给出候选字体族，最合适的排在最前
///
/// 未安装的名称已被过滤，调用方可以按顺序逐个尝试。
/// @param[in] role 需要填充的字体角色。
/// @return 候选族名；平台没有对应字体时为空。
std::vector<std::string> systemFontCandidates(FontRole role);

/// @brief 由字体面共享的只读字节，可持有文件映射或独立副本。
struct FontBytes {
    std::shared_ptr<const std::byte[]> data; ///< 最后一个使用者释放时回收。
    std::size_t size = 0; ///< 字节数。
};

/// @brief 取得字体文件的只读字节。
///
/// 留在平台层是因为 Windows 上的 UTF-8 路径需要平台特定转换，文本层只接触 UTF-8。
/// @param[in] utf8Path 字体文件路径，UTF-8 编码。
/// @param[in] installed 平台字体库提供的文件允许只读映射；显式文件必须独立复制。
/// @return 文件内容；读取失败时返回平台错误。
Result<FontBytes> readFontFile(std::string_view utf8Path, bool installed);

} // namespace jewel::platform
