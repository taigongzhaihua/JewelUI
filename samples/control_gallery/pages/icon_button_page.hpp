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
        .description = "对比图标按钮的普通、选中和描边外观。",
        .code = "IconButton().checked(true).variant(\"filled\")",
    };

    explicit IconButtonPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        const SvgDocument icon = iconDocument();
        const auto iconButtonOf = [&icon](const char* style, bool selected) {
            IconButton button;
            button.variant(style);
            button.checked(selected);
            button.content(Element(VectorImage(icon)));
            return Element(std::move(button));
        };
        return Row().spacing(12.0f).children({
            iconButtonOf("standard", false),
            iconButtonOf("standard", true),
            iconButtonOf("filled", false),
            iconButtonOf("filled", true),
            iconButtonOf("tonal", false),
            iconButtonOf("tonal", true),
            iconButtonOf("outlined", false),
        });
    }
};

} // namespace gallery
