#pragma once

#include <jewel/ui/controls/scroll_viewer.hpp>

#include "../control_page.hpp"

namespace gallery {

class ScrollViewerPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "ScrollViewer",
        .group = "滚动",
        .description = "使用滚轮或拖动两条滚动条浏览内容。",
        .code = "ScrollViewer().content(Element(TextBlock(\"正文\")))",
    };

    explicit ScrollViewerPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        const Theme& palette = theme();
        const Brush accent = palette.brush(style::ColorRole::PrimaryContainer);
        const Brush tint = palette.brush(style::ColorRole::SurfaceContainerLow);
        const auto scrollRow = [&accent, &tint](int index) -> Element {
            Border row;
            row.cornerRadius(8.0f);
            row.background(index % 2 == 0 ? tint : accent);
            row.minWidth(560.0f);
            row.padding(Thickness::all(8.0f));
            row.children({text("第 " + std::to_string(index) + " 行：拖滑块 / 点滑轨 / 滚滚轮",
                               Scale::BodyMedium)});
            return Element(std::move(row));
        };
        return ScrollViewer()
            .content(Column().spacing(8.0f).children({
                scrollRow(1),
                scrollRow(2),
                scrollRow(3),
                scrollRow(4),
                scrollRow(5),
                scrollRow(6),
                scrollRow(7),
                scrollRow(8),
            }))
            .minWidth(380.0f)
            .maxWidth(380.0f)
            .minHeight(200.0f)
            .maxHeight(200.0f)
            .horizontalAlignment(HorizontalAlignment::Left)
            .verticalAlignment(VerticalAlignment::Top);
    }
};

} // namespace gallery
