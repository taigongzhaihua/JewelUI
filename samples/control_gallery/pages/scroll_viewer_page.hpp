#pragma once

#include <jewel/ui/controls/scroll_viewer.hpp>

#include "../control_page.hpp"

namespace gallery {

class ScrollViewerPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "ScrollViewer",
        .group = "滚动",
        .description = "演示纵向滚动、横向滚动与隐藏滚动条。",
        .sourcePath = "samples/control_gallery/pages/scroll_viewer_page.hpp",
    };

    explicit ScrollViewerPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Element row(const Brush& tint, const Brush& accent, int index, bool wide = true) {
        Element row = Border() | properties::CornerRadii << CornerRadii::uniform(8.0f)
            | Background << (index % 2 == 0 ? tint : accent)
            | Padding << Thickness::all(8.0f)
            | Children << Elements{
                  text("第 " + std::to_string(index) + " 行：拖滑块 / 点滑轨 / 滚滚轮",
                       Scale::BodyMedium)};
        if (wide) {
            row = row | MinWidth << 560.0f;
        }
        return row;
    }

    std::vector<DemoCase> examples() {
        const Theme& palette = theme();
        const Brush accent = palette.brush(style::ColorRole::PrimaryContainer);
        const Brush tint = palette.brush(style::ColorRole::SurfaceContainerLow);
        return {
            demoCase(
                "纵向滚动",
                "ScrollViewer()\n"
                "    | Content << (Column() | Children << Elements{row1, row2, ...})\n"
                "    | MinHeight << 200.0f | MaxHeight << 200.0f",
                ScrollViewer()
                    | Content << (Column() | Spacing << (8.0f) | Children << Elements{
                        row(tint, accent, 1),
                        row(tint, accent, 2),
                        row(tint, accent, 3),
                        row(tint, accent, 4),
                        row(tint, accent, 5),
                        row(tint, accent, 6),
                        row(tint, accent, 7),
                        row(tint, accent, 8),
                    })
                    | MinWidth << (380.0f)
                    | MaxWidth << (380.0f)
                    | MinHeight << (200.0f)
                    | MaxHeight << (200.0f)
                    | properties::HorizontalAlignment << (HorizontalAlignment::Left)
                    | properties::VerticalAlignment << (VerticalAlignment::Top),
                "使用滚轮或拖动右侧滚动条浏览长内容。"),
            demoCase(
                "横向滚动",
                "ScrollViewer()\n"
                "    | HorizontalScrollBarVisibility << ScrollBarVisibility::Auto\n"
                "    | VerticalScrollBarVisibility << ScrollBarVisibility::Disabled\n"
                "    | Content << (Row() | Children << Elements{item1, item2, ...})",
                ScrollViewer()
                    | HorizontalScrollBarVisibility << (ScrollBarVisibility::Auto)
                    | VerticalScrollBarVisibility << (ScrollBarVisibility::Disabled)
                    | Content << (Row() | Spacing << (8.0f) | Children << Elements{
                        row(tint, accent, 1),
                        row(tint, accent, 2),
                        row(tint, accent, 3),
                    })
                    | MinWidth << (380.0f)
                    | MaxWidth << (380.0f)
                    | MinHeight << (120.0f)
                    | MaxHeight << (120.0f)
                    | properties::HorizontalAlignment << (HorizontalAlignment::Left)
                    | properties::VerticalAlignment << (VerticalAlignment::Top),
                "内容宽于视口时出现水平滚动条。"),
            demoCase(
                "隐藏滚动条",
                "ScrollViewer()\n"
                "    | VerticalScrollBarVisibility << ScrollBarVisibility::Hidden\n"
                "    | Content << longContent",
                ScrollViewer()
                    | VerticalScrollBarVisibility << (ScrollBarVisibility::Hidden)
                    | Content << (Column() | Spacing << (8.0f) | Children << Elements{
                        row(tint, accent, 1),
                        row(tint, accent, 2),
                        row(tint, accent, 3),
                        row(tint, accent, 4),
                        row(tint, accent, 5),
                    })
                    | MinWidth << (380.0f)
                    | MaxWidth << (380.0f)
                    | MinHeight << (160.0f)
                    | MaxHeight << (160.0f)
                    | properties::HorizontalAlignment << (HorizontalAlignment::Left)
                    | properties::VerticalAlignment << (VerticalAlignment::Top),
                "隐藏滚动条后仍可用滚轮、方向键与拖动内容滚动。"),
        };
    }
};

} // namespace gallery
