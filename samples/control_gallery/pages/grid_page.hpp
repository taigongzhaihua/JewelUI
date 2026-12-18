#pragma once

#include <jewel/ui/controls/grid.hpp>

#include "../control_page.hpp"

namespace gallery {

class GridPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Grid",
        .group = "布局",
        .description = "按 1 : 2 分配两列的可用宽度。",
        .code = "Grid().columns({GridLength::star(), GridLength::star(2)})",
    };

    explicit GridPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return Grid()
            .columns({GridLength::star(), GridLength::star(2)})
            .columnSpacing(8.0f)
            .children({Grid::cell(Button("1 *"), 0, 0), Grid::cell(Button("2 *"), 0, 1)})
            .minWidth(420.0f);
    }
};

} // namespace gallery
