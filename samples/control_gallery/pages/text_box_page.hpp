#pragma once

#include <jewel/ui/controls/text_box.hpp>

#include "../control_page.hpp"

namespace gallery {

class TextBoxPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "TextBox",
        .group = "输入",
        .description = everydayDesign()
                           ? "尝试描边、次级和多行输入，右键可打开编辑菜单。"
                           : "尝试填充、描边和多行输入，右键可打开编辑菜单。",
        .code = "TextBox().placeholder(\"在这里输入…\")",
    };

    explicit TextBoxPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Property<std::string> typed{std::string("可编辑文本")};

    Element preview() {
        return Column().spacing(16.0f).children({
            Element(TextBox())
                .withProperty(TextBox::PlaceholderKey, std::string("在这里输入…"))
                .withProperty(Widget::MinWidthKey, 360.0f)
                .withProperty(Widget::MaxWidthKey, 360.0f)
                .withProperty(Widget::HorizontalAlignmentKey, HorizontalAlignment::Left)
                .withBinding(TextBox::TextKey, bindTwoWay(typed)),

            Element(TextBox())
                .withProperty(TextBox::VariantKey, alternateFieldVariant())
                .withProperty(TextBox::PlaceholderKey, alternateFieldLabel())
                .withProperty(Widget::MinWidthKey, 360.0f)
                .withProperty(Widget::MaxWidthKey, 360.0f)
                .withProperty(Widget::HorizontalAlignmentKey, HorizontalAlignment::Left),

            Element(TextBox())
                .withProperty(TextBox::PlaceholderKey,
                              std::string("多行输入：回车换行，超出高度滚动"))
                .withProperty(TextBox::AcceptsReturnKey, true)
                .withProperty(TextBox::WrappingKey, TextWrapping::Wrap)
                .withProperty(Widget::MinWidthKey, 360.0f)
                .withProperty(Widget::MaxWidthKey, 360.0f)
                .withProperty(Widget::MaxHeightKey, 96.0f)
                .withProperty(Widget::HorizontalAlignmentKey, HorizontalAlignment::Left),
            text(bind(typed), Scale::BodyLarge),
        });
    }
};

} // namespace gallery
