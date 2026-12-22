#pragma once

#include <jewel/ui/controls/dock.hpp>

#include "../control_page.hpp"

namespace gallery {

class DockPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Dock",
        .group = "布局",
        .description = "演示从边缘停靠与填充剩余区域。",
        .sourcePath = "samples/control_gallery/pages/dock_page.hpp",
    };

    explicit DockPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "边缘停靠与填充",
                "Dock().children({\n"
                "    Dock::dock(Button(\"左侧\"), DockSide::Left),\n"
                "    Dock::dock(Button(\"上方\"), DockSide::Top),\n"
                "    Dock::dock(Card().content(TextBlock(\"填充\")), DockSide::Fill),\n"
                "})",
                Dock()
                    .children({
                        Dock::dock(Button("左侧"), DockSide::Left),
                        Dock::dock(Button("上方"), DockSide::Top),
                        Dock::dock(Card().content(text("填充", Scale::BodyLarge)), DockSide::Fill),
                    })
                    .minWidth(420.0f)
                    .minHeight(160.0f),
                "按声明顺序取走条带，Fill 取得剩余空间。"),
            demoCase(
                "底栏布局",
                "Dock().children({\n"
                "    Dock::dock(Button(\"底栏\"), DockSide::Bottom),\n"
                "    Dock::dock(Card().content(TextBlock(\"内容\")), DockSide::Fill),\n"
                "})",
                Dock()
                    .children({
                        Dock::dock(Button("底栏"), DockSide::Bottom),
                        Dock::dock(Card().content(text("内容", Scale::BodyLarge)), DockSide::Fill),
                    })
                    .minWidth(420.0f)
                    .minHeight(160.0f),
                "底栏固定高度，内容区自动填充上方剩余区域。"),
        };
    }
};

} // namespace gallery
