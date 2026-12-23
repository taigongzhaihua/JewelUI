#pragma once

#include <jewel/ui/controls/stack.hpp>

#include "../control_page.hpp"

namespace gallery {

class StackPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Stack",
        .group = "布局",
        .description = "演示同槽叠放与按对齐方式放置前景内容。",
        .sourcePath = "samples/control_gallery/pages/stack_page.hpp",
    };

    explicit StackPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "背景上叠放前景",
                "Stack().children({\n"
                "    Card().minWidth(240.0f).minHeight(96.0f),\n"
                "    TextBlock(\"前景文字\"),\n"
                "})",
                Stack().children({
                    Card().minWidth(240.0f).minHeight(96.0f),
                    text("前景文字", Scale::TitleMedium),
                }),
                "子元素共享同一矩形，后声明的覆盖先声明的。"),
            demoCase(
                "已对齐到右上角",
                "Stack().children({\n"
                "    Card().minWidth(240.0f).minHeight(96.0f),\n"
                "    Element(TextBlock(\"右上角标签\"))\n"
                "        .withProperty(Widget::HorizontalAlignmentProperty, HorizontalAlignment::Right)\n"
                "        .withProperty(Widget::VerticalAlignmentProperty, VerticalAlignment::Top),\n"
                "})",
                Stack().children({
                    Card().minWidth(240.0f).minHeight(96.0f),
                    Element(text("右上角标签", Scale::BodySmall))
                        .withProperty(Widget::HorizontalAlignmentProperty, HorizontalAlignment::Right)
                        .withProperty(Widget::VerticalAlignmentProperty, VerticalAlignment::Top),
                }),
                "利用对齐属性把前景放到背景的指定角落。"),
        };
    }
};

} // namespace gallery
