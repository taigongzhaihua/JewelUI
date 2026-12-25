#pragma once

#include <jewel/ui/controls/number_box.hpp>
#include <jewel/ui/properties.hpp>

#include <sstream>

#include "../control_page.hpp"

namespace gallery {

class NumberBoxPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "NumberBox",
        .group = "输入",
        .description = "演示范围步进、样式变体、千分位与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/number_box_page.hpp",
    };

    explicit NumberBoxPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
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
                "    | Minimum << 0.0\n"
                "    | Maximum << 10.0\n"
                "    | properties::Step << 1.0\n"
                "    | Value << bindTwoWay(count)",
                Row() | Spacing << (16.0f) | Children << Elements{
                    NumberBox()
                        | MinWidth << 160.0f
                        | MaxWidth << 160.0f
                        | Minimum << 0.0
                        | Maximum << 10.0
                        | properties::Step << 1.0
                        | Value << bindTwoWay(count),
                    text(bind(caption)),
                },
                "点击箭头步进或输入后按回车提交。"),
            demoCase(
                "样式变体",
                "NumberBox()\n"
                "    | Variant << \"" + variant + "\"\n"
                "    | Value << 2.5",
                Row() | Spacing << (16.0f) | Children << Elements{
                    NumberBox()
                        | MinWidth << 160.0f
                        | MaxWidth << 160.0f
                        | Variant << variant
                        | Value << 2.5
                        | Placeholder << alternateFieldLabel(),
                },
                "通过 Variant 切换输入框样式。"),
            demoCase(
                "千分位",
                "NumberBox()\n"
                "    | Value << 1234567.5\n"
                "    | ThousandsSeparator << true",
                Row() | Spacing << (16.0f) | Children << Elements{
                    NumberBox()
                        | MinWidth << 180.0f
                        | MaxWidth << 180.0f
                        | Value << 1234567.5
                        | ThousandsSeparator << true
                        | Placeholder << "千分位",
                },
                "ThousandsSeparator 开启后按千分位显示。"),
            demoCase("禁用状态",
                     "NumberBox()\n"
                     "    | Value << 5.0\n"
                     "    | Enabled << false",
                     Row() | Spacing << (16.0f) | Children << Elements{
                         NumberBox()
                             | MinWidth << 160.0f
                             | MaxWidth << 160.0f
                             | Value << 5.0
                             | Enabled << false,
                     },
                     "禁用后不响应输入与步进。"),
        };
    }
};

} // namespace gallery
