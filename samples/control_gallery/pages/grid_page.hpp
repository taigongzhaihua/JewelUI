#pragma once

#include <jewel/ui/controls/grid.hpp>

#include "../control_page.hpp"

namespace gallery {

class GridPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Grid",
        .group = "布局",
        .description = "演示比例列、固定列与跨列布局。",
        .sourcePath = "samples/control_gallery/pages/grid_page.hpp",
    };

    explicit GridPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "比例列 1 : 2",
                "Grid()\n"
                "    .columns({GridLength::star(), GridLength::star(2)})\n"
                "    .columnSpacing(8.0f)\n"
                "    .children({\n"
                "        Grid::cell(Button(\"1 *\"), 0, 0),\n"
                "        Grid::cell(Button(\"2 *\"), 0, 1),\n"
                "    })",
                Grid()
                    .columns({GridLength::star(), GridLength::star(2)})
                    .columnSpacing(8.0f)
                    .children(
                        {Grid::cell(Button("1 *"), 0, 0), Grid::cell(Button("2 *"), 0, 1)})
                    .minWidth(420.0f)
                    .maxWidth(420.0f),
                "剩余宽度按 1:2 分配给两列。"),
            demoCase(
                "固定列与跨列",
                "Grid()\n"
                "    .columns({GridLength::pixels(120.0f), GridLength::star()})\n"
                "    .rows({GridLength::automatic(), GridLength::automatic()})\n"
                "    .rowSpacing(8.0f)\n"
                "    .columnSpacing(8.0f)\n"
                "    .children({\n"
                "        Grid::cell(Button(\"固定\"), 0, 0),\n"
                "        Grid::cell(Button(\"填充\"), 0, 1),\n"
                "        Grid::cell(TextBlock(\"跨两列\"), 1, 0, 1, 2),\n"
                "    })",
                Grid()
                    .columns({GridLength::pixels(120.0f), GridLength::star()})
                    .rows({GridLength::automatic(), GridLength::automatic()})
                    .columnSpacing(8.0f)
                    .rowSpacing(8.0f)
                    .children({
                        Grid::cell(Button("固定"), 0, 0),
                        Grid::cell(Button("填充"), 0, 1),
                        Grid::cell(text("跨两列", Scale::BodyMedium), 1, 0, 1, 2),
                    })
                    .minWidth(420.0f)
                    .maxWidth(420.0f),
                "第一列固定 120 DIP，第二列占用剩余宽度。"),
        };
    }
};

} // namespace gallery
