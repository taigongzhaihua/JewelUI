#pragma once

#include <jewel/ui/controls/scroll_viewer.hpp>

#include "../control_page.hpp"

namespace gallery {

class ScrollViewerPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "ScrollViewer",
        .group = "滚动",
        .description = "演示纵向滚动、横向滚动与隐藏滚动条。",
        .sourcePath = "samples/control_gallery/pages/scroll_viewer_page.hpp",
    };

    explicit ScrollViewerPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Element row(const Brush& tint, const Brush& accent, int index, bool wide = true) {
        Border row;
        row.cornerRadius(8.0f);
        row.background(index % 2 == 0 ? tint : accent);
        if (wide) {
            row.minWidth(560.0f);
        }
        row.padding(Thickness::all(8.0f));
        row.children({text("第 " + std::to_string(index) + " 行：拖滑块 / 点滑轨 / 滚滚轮",
                           Scale::BodyMedium)});
        return Element(std::move(row));
    }

    std::vector<DemoCase> examples() {
        const Theme& palette = theme();
        const Brush accent = palette.brush(style::ColorRole::PrimaryContainer);
        const Brush tint = palette.brush(style::ColorRole::SurfaceContainerLow);
        return {
            demoCase(
                "纵向滚动",
                "ScrollViewer()\n"
                "    .content(Column().children({row1, row2, ...}))\n"
                "    .minHeight(200.0f).maxHeight(200.0f)",
                ScrollViewer()
                    .content(Column().spacing(8.0f).children({
                        row(tint, accent, 1),
                        row(tint, accent, 2),
                        row(tint, accent, 3),
                        row(tint, accent, 4),
                        row(tint, accent, 5),
                        row(tint, accent, 6),
                        row(tint, accent, 7),
                        row(tint, accent, 8),
                    }))
                    .minWidth(380.0f)
                    .maxWidth(380.0f)
                    .minHeight(200.0f)
                    .maxHeight(200.0f)
                    .horizontalAlignment(HorizontalAlignment::Left)
                    .verticalAlignment(VerticalAlignment::Top),
                "使用滚轮或拖动右侧滚动条浏览长内容。"),
            demoCase(
                "横向滚动",
                "ScrollViewer()\n"
                "    .horizontalScrollBarVisibility(ScrollBarVisibility::Auto)\n"
                "    .verticalScrollBarVisibility(ScrollBarVisibility::Disabled)\n"
                "    .content(Row().children({item1, item2, ...}))",
                ScrollViewer()
                    .horizontalScrollBarVisibility(ScrollBarVisibility::Auto)
                    .verticalScrollBarVisibility(ScrollBarVisibility::Disabled)
                    .content(Row().spacing(8.0f).children({
                        row(tint, accent, 1),
                        row(tint, accent, 2),
                        row(tint, accent, 3),
                    }))
                    .minWidth(380.0f)
                    .maxWidth(380.0f)
                    .minHeight(120.0f)
                    .maxHeight(120.0f)
                    .horizontalAlignment(HorizontalAlignment::Left)
                    .verticalAlignment(VerticalAlignment::Top),
                "内容宽于视口时出现水平滚动条。"),
            demoCase(
                "隐藏滚动条",
                "ScrollViewer()\n"
                "    .verticalScrollBarVisibility(ScrollBarVisibility::Hidden)\n"
                "    .content(longContent)",
                ScrollViewer()
                    .verticalScrollBarVisibility(ScrollBarVisibility::Hidden)
                    .content(Column().spacing(8.0f).children({
                        row(tint, accent, 1),
                        row(tint, accent, 2),
                        row(tint, accent, 3),
                        row(tint, accent, 4),
                        row(tint, accent, 5),
                    }))
                    .minWidth(380.0f)
                    .maxWidth(380.0f)
                    .minHeight(160.0f)
                    .maxHeight(160.0f)
                    .horizontalAlignment(HorizontalAlignment::Left)
                    .verticalAlignment(VerticalAlignment::Top),
                "隐藏滚动条后仍可用滚轮、方向键与拖动内容滚动。"),
        };
    }
};

} // namespace gallery
