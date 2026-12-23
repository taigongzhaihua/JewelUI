#pragma once

#include <jewel/ui/controls/radio_button.hpp>
#include <jewel/ui/properties.hpp>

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
        return RadioButton(label) | properties::IsChecked << (density.get() == label)
            | properties::OnCommand << [this, label] { density.set(label); };
    }

    Computed<std::string> caption =
        computed([this] { return std::string("密度：" + density.get()); });

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "分组单选",
                "RadioButton(\"标准\") | properties::IsChecked << (density.get() == \"标准\")\n"
                "    | properties::OnCommand << [this] { density.set(\"标准\"); }",
                Row().spacing(16.0f).children({
                    option(std::string("紧凑")),
                    option(std::string("标准")),
                    option(std::string("宽松")),
                    text(bind(caption)),
                }),
                "同一组单选按钮共享一个选择值。"),
            demoCase(
                "禁用选项",
                "RadioButton(\"禁用选项\") | properties::IsChecked << true\n"
                "    | properties::Enabled << false",
                Row().spacing(16.0f).children({
                    RadioButton("禁用选项")
                        | properties::IsChecked << true
                        | properties::Enabled << false,
                    RadioButton("可用选项") | properties::IsChecked << false,
                }),
                "禁用项保留选中外观但不响应输入。"),
        };
    }
};

} // namespace gallery
