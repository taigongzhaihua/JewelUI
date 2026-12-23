#pragma once

#include <jewel/ui/controls/segmented_button.hpp>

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
                "Element(SegmentedButton())\n"
                "    .withProperty(SegmentedButton::ItemsProperty, {\"日\", \"周\", \"月\"})\n"
                "    .withProperty(SegmentedButton::IsSelectedIndexProperty, 1)",
                Row().spacing(12.0f).children({
                    Element(SegmentedButton())
                        .withProperty(SegmentedButton::ItemsProperty,
                                      std::vector<std::string>{"日", "周", "月"})
                        .withProperty(SegmentedButton::IsSelectedIndexProperty, 1),
                }),
                "一组分段按钮中只保留一个选中项。"),
            demoCase(
                "绑定选中项",
                "Element(SegmentedButton())\n"
                "    .withProperty(SegmentedButton::ItemsProperty, {\"日\", \"周\", \"月\"})\n"
                "    .withBinding(SegmentedButton::IsSelectedIndexProperty, bindTwoWay(selected))",
                Row().spacing(12.0f).children({
                    Element(SegmentedButton())
                        .withProperty(SegmentedButton::ItemsProperty,
                                      std::vector<std::string>{"日", "周", "月"})
                        .withBinding(SegmentedButton::IsSelectedIndexProperty, bindTwoWay(selected)),
                    text(bind(caption)),
                }),
                "选中项写回模型并驱动说明文本。"),
            demoCase("禁用状态", "Element(SegmentedButton())\n"
                                 "    .withProperty(SegmentedButton::ItemsProperty, {\"日\", \"周\", \"月\"})\n"
                                 "    .withProperty(Control::EnabledProperty, false)",
                     Row().spacing(12.0f).children({
                         Element(SegmentedButton())
                             .withProperty(SegmentedButton::ItemsProperty,
                                           std::vector<std::string>{"日", "周", "月"})
                             .withProperty(SegmentedButton::IsSelectedIndexProperty, 0)
                             .withProperty(Control::EnabledProperty, false),
                     }),
                     "禁用后不能切换选项。"),
        };
    }
};

} // namespace gallery
