#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/svg_document.hpp>

#include <array>
#include <string_view>

namespace jewel::style {
namespace {

SvgDocument parseIcon(std::string_view svg) {
    const Result<SvgDocument> parsed = SvgDocument::parse(svg);
    // 解析失败返回空文档：菜单行没有图标仍然可用，不该因为一条坏路径连菜单都开不出来。
    return parsed.hasValue() ? parsed.value() : SvgDocument{};
}

} // namespace

SvgDocument standardIcon(StandardIcon icon) {
    // 24×24 用户坐标、2 DIP 圆头描边，`currentColor` 留给菜单按行的文字色解析。
    // 首次用到时解析一次：右键菜单每次都要重建行，不该每行都重新解析同一段 SVG。
    static const std::array<SvgDocument, kStandardIconCount> icons = {
        parseIcon(
            R"svg(<svg viewBox="0 0 24 24"><path d="M9 4L4 9l5 5M20 20v-7a4 4 0 0 0-4-4H4" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/></svg>)svg"),
        parseIcon(
            R"svg(<svg viewBox="0 0 24 24"><path d="M15 4l5 5-5 5M4 20v-7a4 4 0 0 1 4-4h12" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/></svg>)svg"),
        parseIcon(
            R"svg(<svg viewBox="0 0 24 24"><path d="M6 3a3 3 0 1 0 0 6a3 3 0 1 0 0-6M6 15a3 3 0 1 0 0 6a3 3 0 1 0 0-6M20 4L8.12 15.88M14.47 14.48L20 20M8.12 8.12L12 12" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/></svg>)svg"),
        parseIcon(
            R"svg(<svg viewBox="0 0 24 24"><path d="M11 9h9a2 2 0 0 1 2 2v9a2 2 0 0 1-2 2h-9a2 2 0 0 1-2-2v-9a2 2 0 0 1 2-2zM5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/></svg>)svg"),
        parseIcon(
            R"svg(<svg viewBox="0 0 24 24"><path d="M16 4h2a2 2 0 0 1 2 2v14a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2h2M9 2h6a1 1 0 0 1 1 1v2a1 1 0 0 1-1 1H9a1 1 0 0 1-1-1V3a1 1 0 0 1 1-1z" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/></svg>)svg"),
        parseIcon(
            R"svg(<svg viewBox="0 0 24 24"><path d="M9 11l3 3 8-8M20 12v7a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h12" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/></svg>)svg"),
        parseIcon(
            R"svg(<svg viewBox="0 0 24 24"><path d="M6 6l12 12M18 6L6 18" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/></svg>)svg"),
        parseIcon(
            R"svg(<svg viewBox="0 0 24 24"><path d="M5 12h14" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"/></svg>)svg"),
        parseIcon(
            R"svg(<svg viewBox="0 0 24 24"><rect x="5" y="5" width="14" height="14" rx="1.5" fill="none" stroke="currentColor" stroke-width="2" stroke-linejoin="round"/></svg>)svg"),
        parseIcon(
            R"svg(<svg viewBox="0 0 24 24"><path d="M8 8V6a1 1 0 0 1 1-1h9a1 1 0 0 1 1 1v9a1 1 0 0 1-1 1h-2M6 8h9a1 1 0 0 1 1 1v9a1 1 0 0 1-1 1H6a1 1 0 0 1-1-1V9a1 1 0 0 1 1-1z" fill="none" stroke="currentColor" stroke-width="2" stroke-linejoin="round"/></svg>)svg"),
        parseIcon(
            R"svg(<svg viewBox="0 0 24 24"><path d="M11 4a7 7 0 1 0 0 14a7 7 0 1 0 0-14M16.5 16.5L21 21" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/></svg>)svg"),
        parseIcon(
            R"svg(<svg viewBox="0 0 24 24"><path d="M4 6h16M4 12h16M4 18h16" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"/></svg>)svg"),
        parseIcon(
            R"svg(<svg viewBox="0 0 24 24"><path d="M4 11L12 4l8 7M6 10v9a1 1 0 0 0 1 1h10a1 1 0 0 0 1-1v-9" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/></svg>)svg"),
        parseIcon(
            R"svg(<svg viewBox="0 0 24 24"><path d="M3 7a2 2 0 0 1 2-2h5l2 2h7a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z" fill="none" stroke="currentColor" stroke-width="2" stroke-linejoin="round"/></svg>)svg"),
        parseIcon(
            R"svg(<svg viewBox="0 0 24 24"><path d="M12 8a4 4 0 1 0 0 8a4 4 0 1 0 0-8M12 2v3M12 19v3M2 12h3M19 12h3M4.9 4.9L7 7M17 17l2.1 2.1M19.1 4.9L17 7M7 17l-2.1 2.1" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/></svg>)svg"),
    };
    const auto index = static_cast<std::size_t>(icon);
    return index < icons.size() ? icons[index] : SvgDocument{};
}

} // namespace jewel::style
