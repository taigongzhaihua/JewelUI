#pragma once

#include <jewel/ui/controls/search_box.hpp>

#include "../control_page.hpp"

namespace gallery {

class SearchBoxPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "SearchBox",
        .group = "输入",
        .description = "输入关键词，回车提交或按 Esc 清空。",
        .code = everydayDesign() ? "SearchBox().variant(\"subtle\")"
                                 : "SearchBox().variant(\"outlined\")",
    };

    explicit SearchBoxPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Property<std::string> searchQuery_{std::string{}};

    Element preview() {
        SearchBox filled;
        filled.placeholder("输入关键词，回车提交").onSubmit([](const std::string& text) {
            log(LogLevel::Info, "searchbox submitted: " + text);
        });
        SearchBox outlined;
        outlined.placeholder(alternateFieldLabel()).variant(alternateFieldVariant());
        return Element(
            Column()
                .spacing(16.0f)
                .padding(Thickness::all(24.0f))
                .children({
                    Element(TextBlock("SearchBox"))
                        .withProperty(TextBlock::TypeScaleKey, Scale::TitleLarge),
                    Element(std::move(filled))
                        .withProperty(Widget::MinWidthKey, 360.0f)
                        .withProperty(Widget::MaxWidthKey, 360.0f)
                        .withProperty(Widget::HorizontalAlignmentKey, HorizontalAlignment::Left)
                        .withBinding(SearchBox::TextKey, bindTwoWay(searchQuery_)),
                    Element(std::move(outlined))
                        .withProperty(Widget::MinWidthKey, 360.0f)
                        .withProperty(Widget::MaxWidthKey, 360.0f)
                        .withProperty(Widget::HorizontalAlignmentKey, HorizontalAlignment::Left),
                    text(bind(searchQuery_)),
                }));
    }
};

} // namespace gallery
