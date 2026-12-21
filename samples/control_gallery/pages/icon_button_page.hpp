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
        .description = everydayDesign()
                           ? "对比动作形态与可选中形态，以及透明、常态、强调和危险外观。"
                           : "对比图标按钮的普通、选中和描边外观。",
        .code = everydayDesign()
                    ? "IconButton().variant(\"primary\").toggleable(true).checked(true)"
                    : "IconButton().checked(true).variant(\"filled\")",
    };

    explicit IconButtonPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        const SvgDocument icon = iconDocument();
        const auto iconButtonOf = [&icon](const char* style, bool selected, bool toggleable) {
            IconButton button;
            button.variant(style);
            button.checked(selected);
            button.toggleable(toggleable);
            button.content(Element(VectorImage(icon)));
            return Element(std::move(button));
        };
        if (everydayDesign()) {
            return Column().spacing(12.0f).children({
                text("动作形态：点击不改变选中状态", Scale::BodySmall),
                Row().spacing(12.0f).children({
                    iconButtonOf("", false, false),
                    iconButtonOf("normal", false, false),
                    iconButtonOf("primary", false, false),
                    iconButtonOf("danger", false, false),
                }),
                text("可选中形态：点击切换选中状态", Scale::BodySmall),
                Row().spacing(12.0f).children({
                    iconButtonOf("", false, true),
                    iconButtonOf("", true, true),
                    iconButtonOf("normal", false, true),
                    iconButtonOf("normal", true, true),
                    iconButtonOf("primary", false, true),
                    iconButtonOf("primary", true, true),
                }),
            });
        }
        return Row().spacing(12.0f).children({
            iconButtonOf("standard", false, true),
            iconButtonOf("standard", true, true),
            iconButtonOf("filled", false, true),
            iconButtonOf("filled", true, true),
            iconButtonOf("tonal", false, true),
            iconButtonOf("tonal", true, true),
            iconButtonOf("outlined", false, true),
        });
    }
};

} // namespace gallery
