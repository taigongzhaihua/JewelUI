#pragma once

#include <jewel/ui/controls/radio_button.hpp>

#include "../control_page.hpp"

namespace gallery {

class RadioButtonPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "RadioButton",
        .group = "选择",
        .description = "演示分组单选与禁用选项。",
        .sourcePath = "samples/control_gallery/pages/radio_button_page.hpp",
    };

    explicit RadioButtonPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<std::string> density{std::string("标准")};

    Element option(std::string label) {
        return Element(RadioButton(label).checked(density.get() == label))
            .withCommand(Command([this, label] { density.set(label); }));
    }

    Computed<std::string> caption =
        computed([this] { return std::string("密度：" + density.get()); });

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "分组单选",
                "Element(RadioButton(\"标准\").checked(density == \"标准\"))\n"
                "    .withCommand(Command([this] { density.set(\"标准\"); }))",
                Row().spacing(16.0f).children({
                    option(std::string("紧凑")),
                    option(std::string("标准")),
                    option(std::string("宽松")),
                    text(bind(caption)),
                }),
                "同一组单选按钮共享一个选择值。"),
            demoCase(
                "禁用选项",
                "Element(RadioButton(\"禁用选项\").checked(true))\n"
                "    .withProperty(Control::EnabledProperty, false)",
                Row().spacing(16.0f).children({
                    Element(RadioButton("禁用选项"))
                        .withProperty(RadioButton::IsCheckedProperty, true)
                        .withProperty(Control::EnabledProperty, false),
                    Element(RadioButton("可用选项")).withProperty(RadioButton::IsCheckedProperty, false),
                }),
                "禁用项保留选中外观但不响应输入。"),
        };
    }
};

} // namespace gallery
