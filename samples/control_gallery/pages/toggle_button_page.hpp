#pragma once

#include <jewel/ui/controls/toggle_button.hpp>

#include "../control_page.hpp"

namespace gallery {

class ToggleButtonPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "ToggleButton",
        .group = "按钮",
        .description = "演示双向绑定切换、初始选中与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/toggle_button_page.hpp",
    };

    explicit ToggleButtonPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<bool> favorite{false};

    Computed<std::string> caption =
        computed([this] { return std::string(favorite.get() ? "已收藏" : "未收藏"); });

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "双向绑定切换",
                "Element(ToggleButton(\"收藏\"))\n"
                "    .withBinding(ToggleButton::IsCheckedProperty, bindTwoWay(favorite))",
                Row().spacing(12.0f).children({
                    Element(ToggleButton("收藏"))
                        .withBinding(ToggleButton::IsCheckedProperty, bindTwoWay(favorite)),
                    text(bind(caption)),
                }),
                "点击切换选中状态，并通过绑定写回状态属性。"),
            demoCase("初始选中", "Element(ToggleButton(\"已选\")).withProperty(\n"
                                 "    ToggleButton::IsCheckedProperty, true)",
                     Row().spacing(12.0f).children({
                         Element(ToggleButton("已选")).withProperty(ToggleButton::IsCheckedProperty, true),
                     }),
                     "由模型直接决定初始选中状态。"),
            demoCase("禁用状态", "Element(ToggleButton(\"禁用\").enabled(false))",
                     Row().spacing(12.0f).children(
                         {Element(ToggleButton("禁用").enabled(false))}),
                     "禁用后不响应点击与键盘激活。"),
        };
    }
};

} // namespace gallery
