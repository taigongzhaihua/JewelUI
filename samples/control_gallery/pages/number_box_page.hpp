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
                "    .withProperty(NumberBox::MinimumKey, 0.0)\n"
                "    .withProperty(NumberBox::MaximumKey, 10.0)\n"
                "    .withProperty(NumberBox::StepKey, 1.0)\n"
                "    .withBinding(NumberBox::ValueKey, bindTwoWay(count))",
                Row().spacing(16.0f).children({
                    Element(NumberBox())
                        .withProperty(Widget::MinWidthKey, 160.0f)
                        .withProperty(Widget::MaxWidthKey, 160.0f)
                        .withProperty(NumberBox::MinimumKey, 0.0)
                        .withProperty(NumberBox::MaximumKey, 10.0)
                        .withProperty(NumberBox::StepKey, 1.0)
                        .withBinding(NumberBox::ValueKey, bindTwoWay(count)),
                    text(bind(caption)),
                }),
                "点击箭头步进或输入后按回车提交。"),
            demoCase(
                "样式变体",
                "Element(NumberBox())\n"
                "    .withProperty(NumberBox::VariantKey, \"" + variant + "\")\n"
                "    .withProperty(NumberBox::ValueKey, 2.5)",
                Row().spacing(16.0f).children({
                    Element(NumberBox())
                        .withProperty(Widget::MinWidthKey, 160.0f)
                        .withProperty(Widget::MaxWidthKey, 160.0f)
                        .withProperty(NumberBox::VariantKey, variant)
                        .withProperty(NumberBox::ValueKey, 2.5)
                        .withProperty(NumberBox::PlaceholderKey, alternateFieldLabel()),
                }),
                "通过 VariantKey 切换输入框样式。"),
            demoCase(
                "千分位",
                "Element(NumberBox())\n"
                "    .withProperty(NumberBox::ValueKey, 1234567.5)\n"
                "    .withProperty(NumberBox::ThousandsSeparatorKey, true)",
                Row().spacing(16.0f).children({
                    Element(NumberBox())
                        .withProperty(Widget::MinWidthKey, 180.0f)
                        .withProperty(Widget::MaxWidthKey, 180.0f)
                        .withProperty(NumberBox::ValueKey, 1234567.5)
                        .withProperty(NumberBox::ThousandsSeparatorKey, true)
                        .withProperty(NumberBox::PlaceholderKey, std::string("千分位")),
                }),
                "ThousandsSeparator 开启后按千分位显示。"),
            demoCase("禁用状态",
                     "Element(NumberBox())\n"
                     "    .withProperty(NumberBox::ValueKey, 5.0)\n"
                     "    .withProperty(Control::EnabledKey, false)",
                     Row().spacing(16.0f).children({
                         Element(NumberBox())
                             .withProperty(Widget::MinWidthKey, 160.0f)
                             .withProperty(Widget::MaxWidthKey, 160.0f)
                             .withProperty(NumberBox::ValueKey, 5.0)
                             .withProperty(Control::EnabledKey, false),
                     }),
                     "禁用后不响应输入与步进。"),
        };
    }
};

} // namespace gallery
