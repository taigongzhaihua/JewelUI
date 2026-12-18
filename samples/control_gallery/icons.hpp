#pragma once
#include <jewel/graphics/svg_document.hpp>

namespace gallery {
inline jewel::SvgDocument iconDocument() {
    const jewel::Result<jewel::SvgDocument> parsed = jewel::SvgDocument::parse(
        R"svg(<svg viewBox="0 0 24 24"><path d="M11 5h2v6h6v2h-6v6h-2v-6H5v-2h6z" fill="currentColor"/></svg>)svg");
    return parsed.hasValue() ? parsed.value() : jewel::SvgDocument{};
}
} // namespace gallery
