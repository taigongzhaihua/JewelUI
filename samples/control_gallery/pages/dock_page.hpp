#pragma once

#include <jewel/ui/controls/dock.hpp>

#include "../control_page.hpp"

namespace gallery {

class DockPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Dock",
        .group = "布局",
        .description = "从边缘依次停靠，最后填满剩余区域。",
        .code = "Dock::dock(Element(Button(\"左侧\")), DockSide::Left)",
    };

    explicit DockPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return Dock()
            .children({Dock::dock(Button("左侧"), DockSide::Left),
                       Dock::dock(Button("上方"), DockSide::Top),
                       Dock::dock(Card().content(text("填充", Scale::BodyLarge)), DockSide::Fill)})
            .minWidth(420.0f)
            .minHeight(160.0f);
    }
};

} // namespace gallery
