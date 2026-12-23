#pragma once

#include <jewel/ui/controls/number_box.hpp>

#include <sstream>

#include "../control_page.hpp"

namespace gallery {

class NumberBoxPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "NumberBox",
        .group = "输入",
        .description = "演示范围步进、样式变体、千分位与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/number_box_page.hpp",
    };

    explicit NumberBoxPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<double> count{3.0};

    Computed<std::string> caption =
        computed([this] { return std::string("数量：" + numberText(count.get())); });

    static std::string numberText(double value) {
        std::ostringstream out;
        out << value;
        return out.str();
    }

    std::vector<DemoCase> examples() {
        const std::string variant = alternateFieldVariant();
        return {
            demoCase(
                "范围与步进",
                "Element(NumberBox())\n"
                "    .withProperty(NumberBox::MinimumProperty, 0.0)\n"
                "    .withProperty(NumberBox::MaximumProperty, 10.0)\n"
                "    .withProperty(NumberBox::StepProperty, 1.0)\n"
                "    .withBinding(NumberBox::ValueProperty, bindTwoWay(count))",
                Row().spacing(16.0f).children({
                    Element(NumberBox())
                        .withProperty(Widget::MinWidthProperty, 160.0f)
                        .withProperty(Widget::MaxWidthProperty, 160.0f)
                        .withProperty(NumberBox::MinimumProperty, 0.0)
                        .withProperty(NumberBox::MaximumProperty, 10.0)
                        .withProperty(NumberBox::StepProperty, 1.0)
                        .withBinding(NumberBox::ValueProperty, bindTwoWay(count)),
                    text(bind(caption)),
                }),
                "点击箭头步进或输入后按回车提交。"),
            demoCase(
                "样式变体",
                "Element(NumberBox())\n"
                "    .withProperty(NumberBox::VariantProperty, \"" + variant + "\")\n"
                "    .withProperty(NumberBox::ValueProperty, 2.5)",
                Row().spacing(16.0f).children({
                    Element(NumberBox())
                        .withProperty(Widget::MinWidthProperty, 160.0f)
                        .withProperty(Widget::MaxWidthProperty, 160.0f)
                        .withProperty(NumberBox::VariantProperty, variant)
                        .withProperty(NumberBox::ValueProperty, 2.5)
                        .withProperty(NumberBox::PlaceholderProperty, alternateFieldLabel()),
                }),
                "通过 VariantProperty 切换输入框样式。"),
            demoCase(
                "千分位",
                "Element(NumberBox())\n"
                "    .withProperty(NumberBox::ValueProperty, 1234567.5)\n"
                "    .withProperty(NumberBox::ThousandsSeparatorProperty, true)",
                Row().spacing(16.0f).children({
                    Element(NumberBox())
                        .withProperty(Widget::MinWidthProperty, 180.0f)
                        .withProperty(Widget::MaxWidthProperty, 180.0f)
                        .withProperty(NumberBox::ValueProperty, 1234567.5)
                        .withProperty(NumberBox::ThousandsSeparatorProperty, true)
                        .withProperty(NumberBox::PlaceholderProperty, std::string("千分位")),
                }),
                "ThousandsSeparator 开启后按千分位显示。"),
            demoCase("禁用状态",
                     "Element(NumberBox())\n"
                     "    .withProperty(NumberBox::ValueProperty, 5.0)\n"
                     "    .withProperty(Control::EnabledProperty, false)",
                     Row().spacing(16.0f).children({
                         Element(NumberBox())
                             .withProperty(Widget::MinWidthProperty, 160.0f)
                             .withProperty(Widget::MaxWidthProperty, 160.0f)
                             .withProperty(NumberBox::ValueProperty, 5.0)
                             .withProperty(Control::EnabledProperty, false),
                     }),
                     "禁用后不响应输入与步进。"),
        };
    }
};

} // namespace gallery
