#pragma once

#include <jewel/ui/controls/search_box.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class SearchBoxPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "SearchBox",
        .group = "输入",
        .description = "演示关键字输入、样式变体与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/search_box_page.hpp",
    };

    explicit SearchBoxPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<std::string> searchQuery_{std::string{}};

    std::vector<DemoCase> examples() {
        const std::string variant = alternateFieldVariant();
        return {
            demoCase(
                "输入与提交",
                "SearchBox() | Placeholder << \"输入关键词，回车提交\"\n"
                "    | OnSubmit << [](const std::string& text) { /* 处理搜索 */ }",
                Column() | Spacing << 12.0f | Children << Elements{
                    SearchBox() | Placeholder << "输入关键词，回车提交"
                        | OnSubmit << [](const std::string& text) {
                              log(LogLevel::Info, "searchbox submitted: " + text);
                          }
                        | Text << bindTwoWay(searchQuery_)
                        | MinWidth << 360.0f | MaxWidth << 360.0f
                        | properties::HorizontalAlignment << HorizontalAlignment::Left,
                    text(bind(searchQuery_)),
                },
                "回车提交关键词，按 Esc 清空当前输入。"),
            demoCase(
                "样式变体",
                "SearchBox() | Placeholder << \"" + alternateFieldLabel() + "\"\n"
                "    | Variant << \"" + variant + "\"",
                Column() | Spacing << 12.0f | Children << Elements{
                    SearchBox() | Placeholder << alternateFieldLabel()
                        | Variant << variant | MinWidth << 360.0f
                        | MaxWidth << 360.0f
                        | properties::HorizontalAlignment << HorizontalAlignment::Left,
                },
                "通过 variant 切换搜索框的容器样式。"),
            demoCase(
                "禁用状态",
                "SearchBox() | Enabled << false",
                Column() | Spacing << 12.0f | Children << Elements{
                    SearchBox() | MinWidth << 360.0f
                        | MaxWidth << 360.0f
                        | properties::HorizontalAlignment << HorizontalAlignment::Left
                        | Enabled << false,
                },
                "禁用搜索框不响应输入。"),
        };
    }
};

} // namespace gallery
