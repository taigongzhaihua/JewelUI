#pragma once

#include <jewel/ui/controls/icon_button.hpp>
#include <jewel/ui/controls/vector_image.hpp>

#include "../control_page.hpp"
#include "../icons.hpp"

namespace gallery {

class IconButtonPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "IconButton",
        .group = "按钮",
        .description = "对比图标按钮的动作形态、可选中形态与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/icon_button_page.hpp",
    };

    explicit IconButtonPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        const SvgDocument icon = iconDocument();
        const auto make = [&icon](const char* style, bool selected, bool toggleable, bool enabled) {
            IconButton button;
            button.variant(style);
            button.checked(selected);
            button.toggleable(toggleable);
            button.content(Element(VectorImage(icon)));
            if (!enabled) {
                button.enabled(false);
            }
            return Element(std::move(button));
        };

        std::vector<Element> actions;
        std::string actionCode;
        if (everydayDesign()) {
            actions = {make("", false, false, true), make("normal", false, false, true),
                       make("primary", false, false, true), make("danger", false, false, true)};
            actionCode = "Row().spacing(12.0f).children({\n"
                         "    IconButton(icon).variant(\"\"),\n"
                         "    IconButton(icon).variant(\"normal\"),\n"
                         "    IconButton(icon).variant(\"primary\"),\n"
                         "    IconButton(icon).variant(\"danger\"),\n"
                         "})";
        } else {
            actions = {make("standard", false, false, true), make("filled", false, false, true),
                       make("tonal", false, false, true), make("outlined", false, false, true)};
            actionCode = "Row().spacing(12.0f).children({\n"
                         "    IconButton(icon).variant(\"standard\"),\n"
                         "    IconButton(icon).variant(\"filled\"),\n"
                         "    IconButton(icon).variant(\"tonal\"),\n"
                         "    IconButton(icon).variant(\"outlined\"),\n"
                         "})";
        }
        const char* toggleStyle = everydayDesign() ? "primary" : "filled";
        const char* disabledStyle = everydayDesign() ? "primary" : "filled";
        const std::string toggleCode =
            std::string("IconButton().toggleable(true).checked(false)\n"
                        "IconButton().toggleable(true).checked(true).variant(\"") +
            toggleStyle + "\")";
        return {
            demoCase("动作按钮", std::move(actionCode),
                     Row().spacing(12.0f).children(std::move(actions)),
                     "点击只执行命令，不改变选中状态。"),
            demoCase(
                "可切换按钮", toggleCode,
                Row().spacing(12.0f).children({
                    make("", false, true, true),
                    make(toggleStyle, true, true, true),
                    make("", true, true, true),
                }),
                "toggleable(true) 让点击在选中与未选中之间切换。"),
            demoCase("禁用状态",
                     std::string("Element(IconButton().variant(\"") + disabledStyle +
                         "\")).withProperty(\n"
                         "    Control::EnabledProperty, false)",
                     Row().spacing(12.0f).children(
                         {make(disabledStyle, false, false, false)}),
                     "禁用图标按钮不响应输入。"),
        };
    }
};

} // namespace gallery
