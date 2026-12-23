#pragma once

#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class TextBoxPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "TextBox",
        .group = "输入",
        .description = "演示单行输入、样式变体、多行输入与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/text_box_page.hpp",
    };

    explicit TextBoxPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<std::string> typed{std::string("可编辑文本")};

    Element inputBox() {
        return TextBox()
            | properties::Placeholder << "在这里输入…"
            | properties::MinWidth << 360.0f
            | properties::MaxWidth << 360.0f
            | properties::HorizontalAlignment << HorizontalAlignment::Left
            | properties::Text << bindTwoWay(typed);
    }

    std::vector<DemoCase> examples() {
        const std::string variant = alternateFieldVariant();
        return {
            demoCase(
                "单行输入",
                "TextBox()\n"
                "    | properties::Placeholder << \"在这里输入…\"\n"
                "    | properties::Text << bindTwoWay(typed)",
                Column().spacing(12.0f).children({
                    inputBox(),
                    text(bind(typed), Scale::BodyLarge),
                }),
                "单行输入框支持占位符、双向绑定和默认编辑菜单。"),
            demoCase(
                "样式变体",
                "TextBox()\n"
                "    | properties::Variant << \"" + variant + "\"\n"
                "    | properties::Placeholder << \"" + alternateFieldLabel() + "\"",
                Column().spacing(12.0f).children({
                    TextBox()
                        | properties::Variant << variant
                        | properties::Placeholder << alternateFieldLabel()
                        | properties::MinWidth << 360.0f
                        | properties::MaxWidth << 360.0f
                        | properties::HorizontalAlignment << HorizontalAlignment::Left,
                }),
                "通过 Variant 切换输入框的容器样式。"),
            demoCase(
                "多行输入",
                "TextBox()\n"
                "    | properties::Placeholder << \"多行输入：回车换行，超出高度滚动\"\n"
                "    | properties::AcceptsReturn << true\n"
                "    | properties::Wrapping << TextWrapping::Wrap",
                Column().spacing(12.0f).children({
                    TextBox()
                        | properties::Placeholder << "多行输入：回车换行，超出高度滚动"
                        | properties::AcceptsReturn << true
                        | properties::Wrapping << TextWrapping::Wrap
                        | properties::MinWidth << 360.0f
                        | properties::MaxWidth << 360.0f
                        | properties::MaxHeight << 96.0f
                        | properties::HorizontalAlignment << HorizontalAlignment::Left,
                }),
                "打开回车换行后，文本框随内容滚动。"),
            demoCase("禁用状态",
                     "TextBox()\n"
                     "    | properties::Text << \"只读内容\"\n"
                     "    | properties::Enabled << false",
                     Column().spacing(12.0f).children({
                         TextBox()
                             | properties::Text << "只读内容"
                             | properties::MinWidth << 360.0f
                             | properties::MaxWidth << 360.0f
                             | properties::HorizontalAlignment << HorizontalAlignment::Left
                             | properties::Enabled << false,
                     }),
                     "禁用文本框不响应输入与焦点。"),
        };
    }
};

} // namespace gallery
