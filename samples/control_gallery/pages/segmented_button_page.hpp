#pragma once

#include <jewel/ui/controls/segmented_button.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class SegmentedButtonPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "SegmentedButton",
        .group = "按钮",
        .description = "把少量互斥选项并排展示，例如日、周、月视图。独立的多选条件更适合用 Chip。",
        .sourcePath = "samples/control_gallery/pages/segmented_button_page.hpp",
    };

    explicit SegmentedButtonPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, {period(), disabled()}));
    }

private:
    Property<int> selected{1};
    Property<bool> compact{false};

    DemoCase period() {
        auto labels = bind(compact).map([](bool shortNames) {
            return shortNames ? std::vector<std::string>{"日", "周", "月"}
                              : std::vector<std::string>{"按日", "按周", "按月"};
        });
        auto code = labels.map([](const std::vector<std::string>& names) {
            return "using namespace jewel;\n"
                   "Element period = SegmentedButton()\n"
                   "    | properties::Items << std::vector<std::string>{\n"
                   "        \"" + names[0] + "\", \"" + names[1] + "\", \"" + names[2] + "\"}\n"
                   "    | properties::IsSelectedIndex << bindTwoWay(selected);";
        });
        return liveDemo("切换日历视图", std::move(code),
            Column().spacing(12.0f).children({
                Row().children({SegmentedButton() | properties::Items << labels
                    | properties::IsSelectedIndex << bindTwoWay(selected)}),
                Row().spacing(16.0f).children({
                    text(bind(selected).map([](int index) {
                        return "选中索引：" + std::to_string(index);
                    })),
                    action("回到周视图", [this] { selected.set(1); }),
                }),
            }),
            demoSwitch("使用短标签", compact),
            "页面用 Property<int> selected{1} 从周视图开始。选择月后切换标签，"
            "索引仍为 2。点击回到周视图，观察模型如何反向更新选中项。");
    }

    DemoCase disabled() {
        return demoCase("锁定当前区间",
            "using namespace jewel;\n"
            "Element locked = SegmentedButton()\n"
            "    | properties::Items << std::vector<std::string>{\"日\", \"周\", \"月\"}\n"
            "    | properties::IsSelectedIndex << 0 | properties::Enabled << false;",
            Row().children({SegmentedButton()
                | properties::Items << std::vector<std::string>{"日", "周", "月"}
                | properties::IsSelectedIndex << 0 | properties::Enabled << false}),
            "当报表只提供日视图时，保留选中项并禁止切换。索引从 0 开始。");
    }
};

} // namespace gallery
