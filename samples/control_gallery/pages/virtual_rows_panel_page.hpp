#pragma once

#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/controls/repeat.hpp>
#include <jewel/ui/controls/virtual_rows_panel.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class VirtualRowsPanelPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "VirtualRowsPanel",
        .group = "集合",
        .description = "滚动浏览 5000 条记录，仅创建可见区域附近的行。",
        .sourcePath = "samples/control_gallery/pages/virtual_rows_panel_page.hpp",
    };

    explicit VirtualRowsPanelPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        for (int i = 0; i < 5000; ++i)
            records.add(i);
        content(exampleLayout(info, {demoCase(
            "虚拟行", "Repeat() | properties::Source << itemsSource(records, makeRow)\n"
                      "    | ItemExtent << 56.0f | Overscan << std::size_t{2}",
            preview())}));
    }

private:
    ObservableCollection<int> records;

    Element preview() {
        return Column() | Spacing << (8.0f) | Children << Elements{
            text("虚拟化列表：5000 条记录，只实例化可视范围", Scale::BodyMedium),
            Grid()
                | Columns << std::vector<GridLength>{GridLength::star()}
                | Rows << std::vector<GridLength>{GridLength::pixels(240.0f)}
                | Children << Elements{
                    ScrollViewer() | Content << (Repeat()
                        | properties::Source << itemsSource(records, [](int value, std::size_t) {
                            return ListItem("记录 " + std::to_string(value))
                                | TrailingText << "虚拟化"
                                | Key << std::to_string(value);
                        })
                        | ItemExtent << 56.0f
                        | Overscan << std::size_t{2}),
                },
        };
    }
};

} // namespace gallery
