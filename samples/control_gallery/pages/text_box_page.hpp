#pragma once

#include <jewel/ui/controls/text_box.hpp>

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
        return Element(TextBox())
            .withProperty(TextBox::PlaceholderKey, std::string("在这里输入…"))
            .withProperty(Widget::MinWidthKey, 360.0f)
            .withProperty(Widget::MaxWidthKey, 360.0f)
            .withProperty(Widget::HorizontalAlignmentKey, HorizontalAlignment::Left)
            .withBinding(TextBox::TextKey, bindTwoWay(typed));
    }

    std::vector<DemoCase> examples() {
        const std::string variant = alternateFieldVariant();
        return {
            demoCase(
                "单行输入",
                "Element(TextBox())\n"
                "    .withProperty(TextBox::PlaceholderKey, \"在这里输入…\")\n"
                "    .withBinding(TextBox::TextKey, bindTwoWay(typed))",
                Column().spacing(12.0f).children({
                    inputBox(),
                    text(bind(typed), Scale::BodyLarge),
                }),
                "单行输入框支持占位符、双向绑定和默认编辑菜单。"),
            demoCase(
                "样式变体",
                "Element(TextBox())\n"
                "    .withProperty(TextBox::VariantKey, \"" + variant + "\")\n"
                "    .withProperty(TextBox::PlaceholderKey, \"" + alternateFieldLabel() + "\")",
                Column().spacing(12.0f).children({
                    Element(TextBox())
                        .withProperty(TextBox::VariantKey, variant)
                        .withProperty(TextBox::PlaceholderKey, alternateFieldLabel())
                        .withProperty(Widget::MinWidthKey, 360.0f)
                        .withProperty(Widget::MaxWidthKey, 360.0f)
                        .withProperty(Widget::HorizontalAlignmentKey, HorizontalAlignment::Left),
                }),
                "通过 VariantKey 切换输入框的容器样式。"),
            demoCase(
                "多行输入",
                "Element(TextBox())\n"
                "    .withProperty(TextBox::PlaceholderKey, \"多行输入：回车换行\")\n"
                "    .withProperty(TextBox::AcceptsReturnKey, true)\n"
                "    .withProperty(TextBox::WrappingKey, TextWrapping::Wrap)",
                Column().spacing(12.0f).children({
                    Element(TextBox())
                        .withProperty(TextBox::PlaceholderKey,
                                      std::string("多行输入：回车换行，超出高度滚动"))
                        .withProperty(TextBox::AcceptsReturnKey, true)
                        .withProperty(TextBox::WrappingKey, TextWrapping::Wrap)
                        .withProperty(Widget::MinWidthKey, 360.0f)
                        .withProperty(Widget::MaxWidthKey, 360.0f)
                        .withProperty(Widget::MaxHeightKey, 96.0f)
                        .withProperty(Widget::HorizontalAlignmentKey, HorizontalAlignment::Left),
                }),
                "打开回车换行后，文本框随内容滚动。"),
            demoCase("禁用状态",
                     "Element(TextBox())\n"
                     "    .withProperty(TextBox::TextKey, \"只读内容\")\n"
                     "    .withProperty(Control::EnabledKey, false)",
                     Column().spacing(12.0f).children({
                         Element(TextBox())
                             .withProperty(TextBox::TextKey, std::string("只读内容"))
                             .withProperty(Widget::MinWidthKey, 360.0f)
                             .withProperty(Widget::MaxWidthKey, 360.0f)
                             .withProperty(Widget::HorizontalAlignmentKey, HorizontalAlignment::Left)
                             .withProperty(Control::EnabledKey, false),
                     }),
                     "禁用文本框不响应输入与焦点。"),
        };
    }
};

} // namespace gallery
