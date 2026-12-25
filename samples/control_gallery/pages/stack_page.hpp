#pragma once

#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class StackPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Stack",
        .group = "布局",
        .description = "演示同槽叠放与按对齐方式放置前景内容。",
        .sourcePath = "samples/control_gallery/pages/stack_page.hpp",
    };

    explicit StackPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "背景上叠放前景",
                "Stack() | Children << Elements{\n"
                "    Card() | MinWidth << 240.0f | MinHeight << 96.0f,\n"
                "    TextBlock(\"前景文字\"),\n"
                "}",
                Stack() | Children << Elements{
                    Card() | MinWidth << (240.0f) | MinHeight << (96.0f),
                    text("前景文字", Scale::TitleMedium),
                },
                "子元素共享同一矩形，后声明的覆盖先声明的。"),
            demoCase(
                "已对齐到右上角",
                "Stack() | Children << Elements{\n"
                "    Card() | MinWidth << 240.0f | MinHeight << 96.0f,\n"
                "    TextBlock(\"右上角标签\")\n"
                "        | properties::HorizontalAlignment << HorizontalAlignment::Right\n"
                "        | properties::VerticalAlignment << VerticalAlignment::Top,\n"
                "}",
                Stack() | Children << Elements{
                    Card() | MinWidth << (240.0f) | MinHeight << (96.0f),
                    Element(text("右上角标签", Scale::BodySmall))
                        | properties::HorizontalAlignment << HorizontalAlignment::Right
                        | properties::VerticalAlignment << VerticalAlignment::Top,
                },
                "利用对齐属性把前景放到背景的指定角落。"),
        };
    }
};

} // namespace gallery
