#pragma once

#include <jewel/ui/controls/divider.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class DividerPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Divider",
        .group = "布局",
        .description = "演示通栏、缩进与竖向三种分隔线。",
        .sourcePath = "samples/control_gallery/pages/divider_page.hpp",
    };

    explicit DividerPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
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
                Column() | Spacing << (8.0f) | Children << Elements{
                    text("上方内容", Scale::BodyMedium),
                    Element(Divider()),
                    text("下方内容", Scale::BodyMedium),
                },
                "贯穿父控件宽度的默认分隔线。"),
            demoCase(
                "缩进分隔线",
                "Divider() | Variant << \"inset\"",
                Column() | Spacing << (8.0f) | Children << Elements{
                    text("上方内容", Scale::BodyMedium),
                    Divider() | Variant << "inset",
                    text("下方内容", Scale::BodyMedium),
                },
                "inset 变体在左右留出缩进。"),
            demoCase(
                "竖向分隔线",
                "Divider() | Vertical << true",
                Row() | Spacing << (12.0f) | Children << Elements{
                    text("左栏", Scale::BodyMedium),
                    Divider() | Vertical << true,
                    text("右栏", Scale::BodyMedium),
                },
                "在横向布局中分隔两组内容。"),
        };
    }
};

} // namespace gallery
