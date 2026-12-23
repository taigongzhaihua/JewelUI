#pragma once

#include <jewel/ui/controls/search_box.hpp>

#include "../control_page.hpp"

namespace gallery {

class SearchBoxPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "SearchBox",
        .group = "输入",
        .description = "演示关键字输入、样式变体与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/search_box_page.hpp",
    };

    explicit SearchBoxPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<std::string> searchQuery_{std::string{}};

    std::vector<DemoCase> examples() {
        const std::string variant = alternateFieldVariant();
        SearchBox filled;
        filled.placeholder("输入关键词，回车提交").onSubmit([](const std::string& text) {
            log(LogLevel::Info, "searchbox submitted: " + text);
        });
        SearchBox alternate;
        alternate.placeholder(alternateFieldLabel()).variant(variant);
        return {
            demoCase(
                "输入与提交",
                "SearchBox().placeholder(\"输入关键词，回车提交\")\n"
                "    .onSubmit([](const std::string& text) { /* 处理搜索 */ })",
                Column().spacing(12.0f).children({
                    Element(std::move(filled))
                        .withProperty(Widget::MinWidthProperty, 360.0f)
                        .withProperty(Widget::MaxWidthProperty, 360.0f)
                        .withProperty(Widget::HorizontalAlignmentProperty, HorizontalAlignment::Left)
                        .withBinding(SearchBox::TextProperty, bindTwoWay(searchQuery_)),
                    text(bind(searchQuery_)),
                }),
                "回车提交关键词，按 Esc 清空当前输入。"),
            demoCase(
                "样式变体",
                "SearchBox().placeholder(\"" + alternateFieldLabel() + "\")\n"
                "    .variant(\"" + variant + "\")",
                Column().spacing(12.0f).children({
                    Element(std::move(alternate))
                        .withProperty(Widget::MinWidthProperty, 360.0f)
                        .withProperty(Widget::MaxWidthProperty, 360.0f)
                        .withProperty(Widget::HorizontalAlignmentProperty, HorizontalAlignment::Left),
                }),
                "通过 variant 切换搜索框的容器样式。"),
            demoCase(
                "禁用状态",
                "Element(SearchBox()).withProperty(Control::EnabledProperty, false)",
                Column().spacing(12.0f).children({
                    Element(SearchBox())
                        .withProperty(Widget::MinWidthProperty, 360.0f)
                        .withProperty(Widget::MaxWidthProperty, 360.0f)
                        .withProperty(Widget::HorizontalAlignmentProperty, HorizontalAlignment::Left)
                        .withProperty(Control::EnabledProperty, false),
                }),
                "禁用搜索框不响应输入。"),
        };
    }
};

} // namespace gallery
