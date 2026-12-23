#pragma once

#include <jewel/ui/controls/divider.hpp>

#include "../control_page.hpp"

namespace gallery {

class DividerPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Divider",
        .group = "布局",
        .description = "演示通栏、缩进与竖向三种分隔线。",
        .sourcePath = "samples/control_gallery/pages/divider_page.hpp",
    };

    explicit DividerPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "通栏分隔线",
                "Divider()",
                Column().spacing(8.0f).children({
                    text("上方内容", Scale::BodyMedium),
                    Element(Divider()),
                    text("下方内容", Scale::BodyMedium),
                }),
                "贯穿父控件宽度的默认分隔线。"),
            demoCase(
                "缩进分隔线",
                "Element(Divider()).withProperty(\n"
                "    Divider::VariantProperty, \"inset\")",
                Column().spacing(8.0f).children({
                    text("上方内容", Scale::BodyMedium),
                    Element(Divider()).withProperty(Divider::VariantProperty, std::string("inset")),
                    text("下方内容", Scale::BodyMedium),
                }),
                "inset 变体在左右留出缩进。"),
            demoCase(
                "竖向分隔线",
                "Element(Divider()).withProperty(Divider::VerticalProperty, true)",
                Row().spacing(12.0f).children({
                    text("左栏", Scale::BodyMedium),
                    Element(Divider()).withProperty(Divider::VerticalProperty, true),
                    text("右栏", Scale::BodyMedium),
                }),
                "在横向布局中分隔两组内容。"),
        };
    }
};

} // namespace gallery
