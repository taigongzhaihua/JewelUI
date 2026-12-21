#include "icon_detail.hpp"

#include <jewel/core/result.hpp>

namespace jewel::style::detail {

SvgDocument parseStandardIcon(std::string_view svg) {
    const Result<SvgDocument> parsed = SvgDocument::parse(svg);
    // 图标是静态内置数据；解析失败时退回空文档，不让单枚坏图标影响控件可用性。
    return parsed.hasValue() ? parsed.value() : SvgDocument{};
}

} // namespace jewel::style::detail
