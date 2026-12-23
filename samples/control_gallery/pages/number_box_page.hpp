#pragma once

#include <jewel/ui/controls/number_box.hpp>
#include <jewel/ui/properties.hpp>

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
                "NumberBox()\n"
                "    | properties::Minimum << 0.0\n"
                "    | properties::Maximum << 10.0\n"
                "    | properties::Step << 1.0\n"
                "    | properties::Value << bindTwoWay(count)",
                Row().spacing(16.0f).children({
                    NumberBox()
                        | properties::MinWidth << 160.0f
                        | properties::MaxWidth << 160.0f
                        | properties::Minimum << 0.0
                        | properties::Maximum << 10.0
                        | properties::Step << 1.0
                        | properties::Value << bindTwoWay(count),
                    text(bind(caption)),
                }),
                "点击箭头步进或输入后按回车提交。"),
            demoCase(
                "样式变体",
                "NumberBox()\n"
                "    | properties::Variant << \"" + variant + "\"\n"
                "    | properties::Value << 2.5",
                Row().spacing(16.0f).children({
                    NumberBox()
                        | properties::MinWidth << 160.0f
                        | properties::MaxWidth << 160.0f
                        | properties::Variant << variant
                        | properties::Value << 2.5
                        | properties::Placeholder << alternateFieldLabel(),
                }),
                "通过 Variant 切换输入框样式。"),
            demoCase(
                "千分位",
                "NumberBox()\n"
                "    | properties::Value << 1234567.5\n"
                "    | properties::ThousandsSeparator << true",
                Row().spacing(16.0f).children({
                    NumberBox()
                        | properties::MinWidth << 180.0f
                        | properties::MaxWidth << 180.0f
                        | properties::Value << 1234567.5
                        | properties::ThousandsSeparator << true
                        | properties::Placeholder << "千分位",
                }),
                "ThousandsSeparator 开启后按千分位显示。"),
            demoCase("禁用状态",
                     "NumberBox()\n"
                     "    | properties::Value << 5.0\n"
                     "    | properties::Enabled << false",
                     Row().spacing(16.0f).children({
                         NumberBox()
                             | properties::MinWidth << 160.0f
                             | properties::MaxWidth << 160.0f
                             | properties::Value << 5.0
                             | properties::Enabled << false,
                     }),
                     "禁用后不响应输入与步进。"),
        };
    }
};

} // namespace gallery
