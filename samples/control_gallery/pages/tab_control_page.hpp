#pragma once

#include <jewel/ui/controls/tab_control.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class TabControlPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "TabControl",
        .group = "导航",
        .description = "演示标签页切换、绑定选中下标与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/tab_control_page.hpp",
    };

    explicit TabControlPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<int> tabIndex{0};

    Computed<std::string> caption =
        computed([this] { return std::string("当前标签：" + std::to_string(tabIndex.get())); });

    auto tabControl() {
        return TabControl()
            | properties::MinHeight << 160.0f
            | properties::Children << Elements{
                demoTab("常规", demoPage("常规设置", "这是第一个标签页的 Page 内容。")),
                demoTab("外观", demoPage("外观设置", "这是第二个标签页的 Page 内容。")),
                demoTab("关于", demoPage("关于", "这是第三个标签页的 Page 内容。")),
            };
    }

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "基础标签页",
                "TabControl() | properties::Children << Elements{\n"
                "    demoTab(\"常规\", demoPage(\"常规设置\", \"内容\")),\n"
                "    demoTab(\"外观\", demoPage(\"外观设置\", \"内容\")),\n"
                "    demoTab(\"关于\", demoPage(\"关于\", \"内容\")),\n"
                "}",
                tabControl(),
                "点击标签或按左右方向键切换当前页面。"),
            demoCase(
                "绑定选中项",
                "TabControl() | properties::Children << Elements{...}\n"
                "    | properties::SelectedIndex << bindTwoWay(tabIndex)",
                Column().spacing(12.0f).children({
                    tabControl() | properties::SelectedIndex << bindTwoWay(tabIndex),
                    text(bind(caption)),
                }),
                "选中下标写回模型，并驱动页面状态。"),
            demoCase(
                "禁用状态",
                "TabControl() | properties::Children << Elements{...}\n"
                "    | properties::Enabled << false",
                Column().spacing(12.0f).children({
                    tabControl() | properties::Enabled << false,
                }),
                "禁用后不能切换标签。"),
        };
    }
};

} // namespace gallery
