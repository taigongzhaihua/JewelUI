#pragma once

/// @file
/// @brief 标准图标实现的共用解析入口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/graphics/svg_document.hpp>

#include <string_view>

namespace jewel::style::detail {

/// @brief 解析一枚标准图标的 SVG 文本。
/// @param[in] svg 完整的 SVG 文档文本。
/// @return 解析结果；解析失败时返回空文档。
SvgDocument parseStandardIcon(std::string_view svg);

} // namespace jewel::style::detail
