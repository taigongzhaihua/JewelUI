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
            .withProperty(TextBox::PlaceholderProperty, std::string("在这里输入…"))
            .withProperty(Widget::MinWidthProperty, 360.0f)
            .withProperty(Widget::MaxWidthProperty, 360.0f)
            .withProperty(Widget::HorizontalAlignmentProperty, HorizontalAlignment::Left)
            .withBinding(TextBox::TextProperty, bindTwoWay(typed));
    }

    std::vector<DemoCase> examples() {
        const std::string variant = alternateFieldVariant();
        return {
            demoCase(
                "单行输入",
                "Element(TextBox())\n"
                "    .withProperty(TextBox::PlaceholderProperty, \"在这里输入…\")\n"
                "    .withBinding(TextBox::TextProperty, bindTwoWay(typed))",
                Column().spacing(12.0f).children({
                    inputBox(),
                    text(bind(typed), Scale::BodyLarge),
                }),
                "单行输入框支持占位符、双向绑定和默认编辑菜单。"),
            demoCase(
                "样式变体",
                "Element(TextBox())\n"
                "    .withProperty(TextBox::VariantProperty, \"" + variant + "\")\n"
                "    .withProperty(TextBox::PlaceholderProperty, \"" + alternateFieldLabel() + "\")",
                Column().spacing(12.0f).children({
                    Element(TextBox())
                        .withProperty(TextBox::VariantProperty, variant)
                        .withProperty(TextBox::PlaceholderProperty, alternateFieldLabel())
                        .withProperty(Widget::MinWidthProperty, 360.0f)
                        .withProperty(Widget::MaxWidthProperty, 360.0f)
                        .withProperty(Widget::HorizontalAlignmentProperty, HorizontalAlignment::Left),
                }),
                "通过 VariantProperty 切换输入框的容器样式。"),
            demoCase(
                "多行输入",
                "Element(TextBox())\n"
                "    .withProperty(TextBox::PlaceholderProperty, \"多行输入：回车换行\")\n"
                "    .withProperty(TextBox::AcceptsReturnProperty, true)\n"
                "    .withProperty(TextBox::WrappingProperty, TextWrapping::Wrap)",
                Column().spacing(12.0f).children({
                    Element(TextBox())
                        .withProperty(TextBox::PlaceholderProperty,
                                      std::string("多行输入：回车换行，超出高度滚动"))
                        .withProperty(TextBox::AcceptsReturnProperty, true)
                        .withProperty(TextBox::WrappingProperty, TextWrapping::Wrap)
                        .withProperty(Widget::MinWidthProperty, 360.0f)
                        .withProperty(Widget::MaxWidthProperty, 360.0f)
                        .withProperty(Widget::MaxHeightProperty, 96.0f)
                        .withProperty(Widget::HorizontalAlignmentProperty, HorizontalAlignment::Left),
                }),
                "打开回车换行后，文本框随内容滚动。"),
            demoCase("禁用状态",
                     "Element(TextBox())\n"
                     "    .withProperty(TextBox::TextProperty, \"只读内容\")\n"
                     "    .withProperty(Control::EnabledProperty, false)",
                     Column().spacing(12.0f).children({
                         Element(TextBox())
                             .withProperty(TextBox::TextProperty, std::string("只读内容"))
                             .withProperty(Widget::MinWidthProperty, 360.0f)
                             .withProperty(Widget::MaxWidthProperty, 360.0f)
                             .withProperty(Widget::HorizontalAlignmentProperty, HorizontalAlignment::Left)
                             .withProperty(Control::EnabledProperty, false),
                     }),
                     "禁用文本框不响应输入与焦点。"),
        };
    }
};

} // namespace gallery
