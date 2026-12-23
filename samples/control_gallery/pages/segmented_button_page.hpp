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
        .description = "演示基础分段选择、双向绑定与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/segmented_button_page.hpp",
    };

    explicit SegmentedButtonPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<int> selected{1};

    Computed<std::string> caption = computed([this] {
        static constexpr const char* kItems[] = {"日", "周", "月"};
        const int index = selected.get();
        return std::string("当前区间：") + (index >= 0 && index < 3 ? kItems[index] : "未选择");
    });

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "基础分段选择",
                "SegmentedButton()\n"
                "    | properties::Items << std::vector<std::string>{\"日\", \"周\", \"月\"}\n"
                "    | properties::IsSelectedIndex << 1",
                Row().spacing(12.0f).children({
                    SegmentedButton()
                        | properties::Items << std::vector<std::string>{"日", "周", "月"}
                        | properties::IsSelectedIndex << 1,
                }),
                "一组分段按钮中只保留一个选中项。"),
            demoCase(
                "绑定选中项",
                "SegmentedButton()\n"
                "    | properties::Items << std::vector<std::string>{\"日\", \"周\", \"月\"}\n"
                "    | properties::IsSelectedIndex << bindTwoWay(selected)",
                Row().spacing(12.0f).children({
                    SegmentedButton()
                        | properties::Items << std::vector<std::string>{"日", "周", "月"}
                        | properties::IsSelectedIndex << bindTwoWay(selected),
                    text(bind(caption)),
                }),
                "选中项写回模型并驱动说明文本。"),
            demoCase("禁用状态", "SegmentedButton()\n"
                                 "    | properties::Items << std::vector<std::string>{\"日\", \"周\", \"月\"}\n"
                                 "    | properties::Enabled << false",
                     Row().spacing(12.0f).children({
                         SegmentedButton()
                             | properties::Items << std::vector<std::string>{"日", "周", "月"}
                             | properties::IsSelectedIndex << 0
                             | properties::Enabled << false,
                     }),
                     "禁用后不能切换选项。"),
        };
    }
};

} // namespace gallery
