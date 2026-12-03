#pragma once

/// @file
/// @brief 内置文本栈的内部入口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// FreeType 与 HarfBuzz 的类型不离开本模块：公开头文件只描述字体与文本，
// 一旦有类型泄漏，tests/header_hygiene 会让构建失败。

#include <string>
#include <string_view>

/// @brief 文本模块内部实现。
namespace jewel::detail {

/// @brief 链接库报告的版本号，供诊断与测试使用。
struct TextLibraryVersions {
    std::string freetype; ///< FreeType 版本字符串。
    std::string harfbuzz; ///< HarfBuzz 版本字符串。
};

/// @brief 链接的 FreeType 与 HarfBuzz 版本。
///
/// FreeType 在首次调用时初始化，每个进程只初始化一次。
/// @return 版本字符串；初始化失败时 FreeType 字段为空。
TextLibraryVersions textLibraryVersions();

/// @brief 共享的 FreeType 库句柄（`FT_Library`）。
///
/// 以 `void*` 返回，让没有 FreeType 头文件的调用方也能检查就绪状态；
/// 字体层负责转换成 `FT_Library`。
/// @return 库句柄；初始化失败时返回 `nullptr`，此时所有字体操作都不可用。
void* freeTypeLibraryHandle();

/// @brief 判断 FreeType 是否注册了指定模块。
///
/// 裁剪构建只注册 `jewel/ftmodule.h` 中列出的驱动与渲染器，调用方不应假定
/// 其余模块存在。
/// @param[in] name 模块名，例如 `"truetype"`。
/// @return 已注册时为 `true`；FreeType 未初始化时也返回 `false`。
bool hasFreeTypeModule(std::string_view name);

/// @brief 判断 HarfBuzz 是否包含指定整形器。
///
/// 裁剪构建只含 `"ot"`：没有 AAT、Graphite、Uniscribe、DirectWrite 或
/// CoreText 整形器。
/// @param[in] name 整形器名，例如 `"ot"`。
/// @return 包含时为 `true`。
bool hasHarfBuzzShaper(std::string_view name);

/// @brief 判断 HarfBuzz 是否以 FreeType 为后端编译。
///
/// 只有该支持存在时，hb-ft 桥才能用 `FT_Face` 驱动整形；否则 HarfBuzz
/// 静默退回内置的 OpenType 字体函数，字距与度量会与光栅化结果不一致。
/// @return 可用时为 `true`。
bool hasHarfBuzzFreeTypeSupport();

} // namespace jewel::detail
